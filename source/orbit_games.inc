/* Orbit Games: local library and bundled engine. No background game work. */
#include "orbit_engine.inc"
#include "game_metadata.h"
static GameLibrary game_library;
static bool game_scan_ok,game_confirm,game_ready;
static bool game_options_open;
static int game_options_row;
static unsigned game_revision=1,game_seen;
static bool game_picker_open;
static FileBrowser game_picker;
static int game_picker_index;
static bool game_art_open;
static int game_art_choice;
static CoverSuggestions game_suggestions;
static u32*game_suggestion_pixels[GAME_COVER_SUGGESTIONS];
static int game_suggestion_w[GAME_COVER_SUGGESTIONS],game_suggestion_h[GAME_COVER_SUGGESTIONS];
static char game_search_title[256],game_search_path[GAME_PATH],game_art_message[192],game_picker_message[128];
static void game_key_receive(void){
 char key[33];if(transfer_server_take_cover_key(g_transfer_server,key)){memcpy(game_art_key,key,sizeof key);memset(key,0,sizeof key);}
}
static void game_key_edit(void){
 char key[33]={0};if(prompt_text("SteamGridDB API key","Paste 32 hex characters; empty clears. Session only.","",key,sizeof key)){
  if(!key[0]||game_cover_key_valid(key)){memcpy(game_art_key,key,sizeof key);set_status(key[0]?"Artwork key set for this session":"Artwork key cleared");}
  else set_status("Invalid SteamGridDB API key");
 }memset(key,0,sizeof key);
}
#define GAME_CACHE_COUNT 48
#include "game_art_identity.h"
typedef struct {int index,w,h;u32*pixels;GameArtIdentity identity;} GameArt;
static GameArt game_art[GAME_CACHE_COUNT];
static bool game_art_initialized;
static unsigned game_art_next;
static int game_wanted=-1;
static void game_covers_clear(void){
 for(int i=0;i<GAME_CACHE_COUNT;i++){free(game_art[i].pixels);game_art[i]=(GameArt){.index=-1};}
 game_art_initialized=true;game_art_next=0;game_wanted=-1;
}
static struct {Thread thread;atomic_bool done;bool running,ok;unsigned revision;char folder[GAME_PATH];GameLibrary library;GameArtIdentity identities[GAME_MAX];} game_index;
static struct {Thread thread;atomic_bool done;bool running;unsigned revision;GameEntry entry;GameArt art;} game_image;
static GameArtIdentity game_cover_identity(const GameEntry*g){
 char metadata_art[128];const char*source=g->cover[0]?g->cover:g->path;
 if(!g->cover[0]&&g->type==3&&game_meta_path(metadata_art,sizeof metadata_art,g->path,".img"))source=metadata_art;
 return game_art_identity(source,g->cover[0]?0:g->art_offset,g->cover[0]?0:g->art_size);
}
static void game_scan_worker(void*unused){
 (void)unused;game_index.ok=games_scan(&game_index.library,game_index.folder)==0;
 for(size_t i=0;i<game_index.library.count;i++)game_index.identities[i]=game_cover_identity(&game_index.library.entries[i]);
 atomic_store(&game_index.done,true);
}
static void game_reconcile_art(void){
 if(!game_art_initialized)game_covers_clear();
 for(int j=0;j<GAME_CACHE_COUNT;j++){
    GameArt*a=&game_art[j];int old=a->index,new_index=-1;
    if(old>=0&&old<(int)game_library.count){
      const char*path=game_library.entries[old].path;
      for(size_t i=0;i<game_index.library.count;i++)
        if(!strcmp(path,game_index.library.entries[i].path)&&game_art_same(&a->identity,&game_index.identities[i])){new_index=(int)i;break;}
    }
    if(new_index<0){free(a->pixels);*a=(GameArt){.index=-1};}
    else a->index=new_index;
 }
 game_wanted=-1;
}
typedef struct {uint32_t magic,w,h;uint64_t size,mtime,offset,art_size;char path[GAME_PATH];} GameCoverCache;
static bool game_image_cache(GameArt*a,const GameEntry*g,bool write){
 char metadata_art[128];const char*source=g->cover[0]?g->cover:g->path;
 if(!g->cover[0]&&g->type==3&&game_meta_path(metadata_art,sizeof metadata_art,g->path,".img"))source=metadata_art;
 struct stat st;
 if(stat(source,&st)||!S_ISREG(st.st_mode))return false;
 uint64_t key=1469598103934665603ull;for(const unsigned char*c=(const unsigned char*)source;*c;c++)key=(key^*c)*1099511628211ull;
 char file[512],tmp[520];snprintf(file,sizeof file,BREWSTORE_ROOT "/game-art/%016llx.rgba",(unsigned long long)key);
 GameCoverCache h={.magic=0x47414339,.size=st.st_size,.mtime=st.st_mtime,.offset=g->cover[0]?0:g->art_offset,.art_size=g->cover[0]?0:g->art_size};
 snprintf(h.path,sizeof h.path,"%s",source);
 if(write){
  if(!a->pixels||a->w<1||a->h<1||a->w>396||a->h>586||path_mkdirs(BREWSTORE_ROOT "/game-art"))return false;
  h.w=a->w;h.h=a->h;snprintf(tmp,sizeof tmp,"%s.tmp",file);FILE*f=fopen(tmp,"wb");if(!f)return false;
  bool ok=fwrite(&h,sizeof h,1,f)==1&&fwrite(a->pixels,4,(size_t)h.w*h.h,f)==(size_t)h.w*h.h;
  if(fclose(f))ok=false;if(ok&&rename(tmp,file)==0)return true;remove(tmp);return false;
 }
 FILE*f=fopen(file,"rb");if(!f)return false;GameCoverCache old;
 bool ok=fread(&old,sizeof old,1,f)==1&&old.magic==h.magic&&old.size==h.size&&old.mtime==h.mtime&&old.offset==h.offset&&old.art_size==h.art_size&&memchr(old.path,0,sizeof old.path)&&!strcmp(old.path,h.path)&&old.w&&old.h&&old.w<=396&&old.h<=586;
 u32*pix=ok?malloc((size_t)old.w*old.h*4):NULL;
 if(pix&&fread(pix,4,(size_t)old.w*old.h,f)==(size_t)old.w*old.h&&fgetc(f)==EOF){a->pixels=pix;a->w=old.w;a->h=old.h;fclose(f);return true;}
 free(pix);fclose(f);return false;
}
static void game_image_worker(void*unused){
 (void)unused;GameEntry*g=&game_image.entry;GameArt*a=&game_image.art;
 a->identity=game_cover_identity(g);
 if(game_image_cache(a,g,false)){atomic_store(&game_image.done,true);return;}
 u32*raw=NULL;int w=0,h=0;int rc=g->cover[0]?ui_load_image(g->cover,&raw,&w,&h):-1;
 if(rc&&g->art_size){size_t bytes=0;unsigned char*art=games_embedded_art(g,&bytes);if(art){rc=ui_load_image_memory(art,bytes,&raw,&w,&h);free(art);}}
 if(!rc&&w>0&&h>0){
    /* Native covers retain a 2x resolution cache, aspect ratio, and area
       resampling. GPU/renderer downscales to the current logical card. */
    float ratio=fminf(396.0f/w,586.0f/h);if(ratio>1)ratio=1;
    int tw=(int)(w*ratio),th=(int)(h*ratio);if(tw<1)tw=1;if(th<1)th=1;
    u32*s=malloc((size_t)tw*th*4);
    if(s){for(int y=0;y<th;y++)for(int x=0;x<tw;x++){
        int x0=x*w/tw,x1=(x+1)*w/tw,y0=y*h/th,y1=(y+1)*h/th;
        if(x1<=x0)x1=x0+1;if(y1<=y0)y1=y0+1;
        uint64_t r=0,gc=0,b=0,a0=0,n=0;
        for(int yy=y0;yy<y1;yy++)for(int xx=x0;xx<x1;xx++){u32 c=raw[yy*w+xx];r+=c&255;gc+=(c>>8)&255;b+=(c>>16)&255;a0+=c>>24;n++;}
        s[y*tw+x]=RGBA8(r/n,gc/n,b/n,a0/n);
    }a->pixels=s;a->w=tw;a->h=th;}free(raw);
 }
 game_image_cache(a,g,true);
 atomic_store(&game_image.done,true);
}
static void game_refresh(void){game_options_open=false;game_revision++;game_ready=false;g_section_selected=0;}
static void game_enter(void){if(g_section_selected>=(int)game_library.count)g_section_selected=0;}
static bool game_tick(void){
 bool changed=false;
 if(game_image.running&&atomic_load(&game_image.done)){
    threadWaitForExit(&game_image.thread);threadClose(&game_image.thread);game_image.running=false;
    if(game_image.revision==game_seen&&game_seen==game_revision){
      int slot=-1;for(int j=0;j<GAME_CACHE_COUNT;j++)if(game_art[j].index<0){slot=j;break;}
      if(slot<0)slot=game_art_next++%GAME_CACHE_COUNT;
      GameArt*a=&game_art[slot];free(a->pixels);*a=game_image.art;changed=true;
    }else free(game_image.art.pixels);
    game_image.art.pixels=NULL;
 }
 if(game_index.running&&atomic_load(&game_index.done)&&!game_options_open&&!game_picker_open&&!game_art_open){
    threadWaitForExit(&game_index.thread);threadClose(&game_index.thread);game_index.running=false;
    if(game_index.revision==game_revision){
      game_reconcile_art();
      game_library=game_index.library;game_seen=game_revision;game_ready=true;game_scan_ok=game_index.ok;changed=true;
      if(g_section_view==6&&g_section_selected>=(int)game_library.count)g_section_selected=0;
    }
 }
 /* Index the game folder eagerly in the background at startup rather than
  * deferring until the Games tab is opened; the boot optimization must not
  * empty the library or its cover cache. */
 if(g_settings.games_enabled&&!game_index.running&&game_seen!=game_revision&&!mtp_server_running()){
    game_index.revision=game_revision;snprintf(game_index.folder,sizeof game_index.folder,"%s",g_settings.games_folder);
    atomic_store(&game_index.done,false);
    if(R_SUCCEEDED(threadCreate(&game_index.thread,game_scan_worker,NULL,NULL,0x40000,0x30,-2))){
      if(R_SUCCEEDED(threadStart(&game_index.thread)))game_index.running=true;else threadClose(&game_index.thread);
    }
 }
 if(g_settings.games_enabled&&!game_index.running&&!game_image.running&&game_seen==game_revision&&game_wanted>=0&&game_wanted<(int)game_library.count&&!mtp_server_running()){
    game_image.entry=game_library.entries[game_wanted];game_image.art=(GameArt){.index=game_wanted};game_image.revision=game_seen;game_wanted=-1;
    atomic_store(&game_image.done,false);
    if(R_SUCCEEDED(threadCreate(&game_image.thread,game_image_worker,NULL,NULL,0x40000,0x30,-2))){
      if(R_SUCCEEDED(threadStart(&game_image.thread)))game_image.running=true;else threadClose(&game_image.thread);
    }
 }
 return changed;
}
static void game_shutdown(void){
 if(game_index.running){threadWaitForExit(&game_index.thread);threadClose(&game_index.thread);game_index.running=false;}
 if(game_image.running){threadWaitForExit(&game_image.thread);threadClose(&game_image.thread);free(game_image.art.pixels);game_image.running=false;}
 game_covers_clear();
}
static GameArt*game_cover_get(int index){
 for(int i=0;i<GAME_CACHE_COUNT;i++)if(game_art[i].index==index)return &game_art[i];
 if(game_wanted<0&&!(game_image.running&&game_image.art.index==index))game_wanted=index;
 return NULL;
}
static void game_invalidate_art(int index){
 for(int i=0;i<GAME_CACHE_COUNT;i++)if(game_art[i].index==index){free(game_art[i].pixels);game_art[i]=(GameArt){.index=-1};}
 if(game_image.running&&game_image.art.index==index)game_image.revision=0;
}
static const char* game_type(const GameEntry*g){
 int platform=games_platform(g);
 return g->type==1?"Homebrew NRO":platform==2?"Switch 2":platform==1?"Switch 1":"Platform unknown";
}
static void game_picker_draw(Ui*u){
 touch_targets_clear();ui_rect(u,0,0,1280,720,RGBA8(0,0,0,155));orbit_panel(u,254,108,780,516,22,true);
 orbit_title(u,278,130,"Choose update file",26,ORBIT_W);
 ui_text_truncated(u,278,172,game_picker.relative[0]?game_picker.relative:"SD Card /",18,ORBIT_M,480);
 ui_text(u,815,174,"Update package",16,ORBIT_B);
 orbit_control(u,278,204,190,"Parent folder",false,TCH_SECTION_ACTION,90);
 orbit_control(u,815,204,193,"Cancel",false,TCH_SECTION_ACTION,91);
 int start=game_picker_index/7*7;
 for(int i=0;i<7&&start+i<(int)game_picker.count;i++){
   int idx=start+i,y=256+i*48;FbEntry*e=&game_picker.entries[idx];
   orbit_panel(u,278,y,730,44,10,idx==game_picker_index);
   orbit_icon(u,291,y+10,e->dir?2:3,ORBIT_B);
   orbit_label(u,329,y+11,e->name,19,ORBIT_W,660);
   touch_add(278,y,730,44,TCH_SECTION_ROW,idx);
 }
}
static void game_suggestions_clear(void){
 for(int i=0;i<GAME_COVER_SUGGESTIONS;i++){free(game_suggestion_pixels[i]);game_suggestion_pixels[i]=NULL;game_suggestion_w[i]=game_suggestion_h[i]=0;}
 game_cover_suggestions_clear(&game_suggestions);game_art_open=false;
}
static void game_suggestions_draw(Ui*u){
 touch_targets_clear();ui_rect(u,0,0,1280,720,RGBA8(0,0,0,160));orbit_panel(u,124,145,1118,490,20,true);
 orbit_title(u,150,164,"Choose cover",27,ORBIT_W);
 orbit_label(u,150,201,game_search_title,18,ORBIT_M,700);
 orbit_control(u,855,167,174,"Edit search",false,TCH_SECTION_ACTION,94);
 orbit_control(u,1045,167,171,"Cancel",false,TCH_SECTION_ACTION,95);
 for(int i=0;i<game_suggestions.count;i++){
    int x=150+i*267,y=245;orbit_panel(u,x,y,252,338,14,i==game_art_choice);
    int w=game_suggestion_w[i],h=game_suggestion_h[i];
    if(game_suggestion_pixels[i]&&w>0&&h>0){float scale=fminf(218.0f/w,267.0f/h);int iw=(int)(w*scale),ih=(int)(h*scale);if(iw<1)iw=1;if(ih<1)ih=1;ui_image_rounded(u,x+126-iw/2,y+12+(267-ih)/2,iw,ih,9,game_suggestion_pixels[i],w,h);}
    else orbit_icon(u,x+114,y+132,21,ORBIT_B);
    orbit_label(u,x+14,y+289,game_suggestions.items[i].title,18,ORBIT_W,224);
    ui_text(u,x+14,y+314,game_suggestions.items[i].url[0]?"SteamGridDB":"Box front",14,ORBIT_M);touch_add(x,y,252,338,TCH_SECTION_ACTION,96+i);
 }
 if(!game_suggestions.count)orbit_label(u,150,280,game_art_message,20,ORBIT_W,1060);
 ui_text(u,150,600,game_suggestions.count?"A Use selected artwork    X Edit search    B Cancel":"X Edit search    B Cancel",18,ORBIT_M);
}
#include "orbit_layouts.h"
static bool game_mode_allowed(const GameEntry*g,unsigned mode);
static void game_art_box(Ui*u,int index,int x,int y,int w,int h){
 GameArt*a=game_cover_get(index);
 if(a&&a->pixels&&a->w>0&&a->h>0){float scale=fminf((float)w/a->w,(float)h/a->h);int iw=(int)(a->w*scale),ih=(int)(a->h*scale);if(iw<1)iw=1;if(ih<1)ih=1;ui_image_rounded(u,x+(w-iw)/2,y+(h-ih)/2,iw,ih,9,a->pixels,a->w,a->h);}
 else {ui_fill_gradient(u,x,y,w,h,9,RGBA8(36,65,112,255),RGBA8(10,23,48,255));if(w>=25&&h>=25)orbit_icon(u,x+w/2-12,y+h/2-12,12,ORBIT_B);}
}
/* Physical 2.5D game case: projective front cover, lit side spine, top edge
 * and a live yaw/tilt driven by scroll position and focus. Uses the cached
 * cover pixels; no extra network requests. */
static void game_case(Ui*u,int id,int x,int y,int w,int h,int depth,bool focus,float yaw,float tilt){
    if(w<20||h<30)return;
    GameArt*a=game_cover_get(id);
    float face[4][2],top[4][2],side[4][2],fd[4],td[4],sd[4];
    float sx=(float)x,sy=(float)y,fw=(float)w,fh=(float)h,dp=(float)depth;
    float yaw_x=yaw*fw*0.55f,tilt_y=tilt*fh*0.10f;
    /* Front face corners: TL,TR,BR,BL (top edge recedes slightly for tilt). */
    face[0][0]=sx+yaw_x*0.35f;face[0][1]=sy+dp*0.30f+tilt_y;
    face[1][0]=sx+fw+yaw_x;    face[1][1]=sy+dp*0.12f-tilt_y;
    face[2][0]=sx+fw+yaw_x;    face[2][1]=sy+fh-dp*0.12f-tilt_y;
    face[3][0]=sx+yaw_x*0.35f;face[3][1]=sy+fh-dp*0.30f+tilt_y;
    for(int i=0;i<4;i++)fd[i]=1.0f+((i==1||i==2)?yaw*0.35f:0.0f)+((i<2)?tilt*0.25f:0.0f);
    /* Top face: front TL/TR to rear TL/TR shifted up-left. */
    top[0][0]=face[0][0];top[0][1]=face[0][1];
    top[1][0]=face[1][0];top[1][1]=face[1][1];
    top[2][0]=face[1][0]-dp*0.55f;top[2][1]=face[1][1]-dp*0.85f;
    top[3][0]=face[0][0]-dp*0.55f;top[3][1]=face[0][1]-dp*0.85f;
    for(int i=0;i<4;i++)td[i]=1.0f+(i<2?0.0f:0.35f);
    /* Right side face/spine: front TR/BR to rear TR/BR. */
    side[0][0]=face[1][0];side[0][1]=face[1][1];
    side[1][0]=face[1][0]+dp*0.95f;side[1][1]=face[1][1]-dp*0.42f;
    side[2][0]=face[2][0]+dp*0.95f;side[2][1]=face[2][1]+dp*0.28f;
    side[3][0]=face[2][0];side[3][1]=face[2][1];
    for(int i=0;i<4;i++)sd[i]=1.0f+(i==1||i==2?0.45f:0.0f);
    ui_shadow(u,x,y,w+depth,h,10,5,focus?58:42);
    if(a&&a->pixels&&a->w>0&&a->h>0){
        /* Crop the cover to the box aspect ratio and map it onto the front
         * face with projective interpolation and bilinear filtering. */
        float box_aspect=(float)w/(float)h;
        float img_aspect=(float)a->w/(float)a->h;
        float u0=0,u1=1,v0=0,v1=1;
        if(img_aspect>box_aspect){float keep=box_aspect/img_aspect;u0=(1-keep)*0.5f;u1=u0+keep;}
        else{float keep=img_aspect/box_aspect;v0=(1-keep)*0.5f;v1=v0+keep;}
        ui_image_quad(u,face,fd,a->pixels,a->w,a->h,u0,v0,u1,v1,focus?1.0f:0.78f);
        /* Spine and top reuse the same cover edges, shaded as physical sides. */
        ui_image_quad(u,side,sd,a->pixels,a->w,a->h,u1-0.015f,v0,u1,v1,0.36f);
        ui_image_quad(u,top,td,a->pixels,a->w,a->h,u0,v0,u1,v0+0.015f,0.62f);
    }else{
        ui_fill_gradient(u,x,y,w,h,9,RGBA8(36,65,112,255),RGBA8(10,23,48,255));
        ui_fill_gradient(u,x+w-2,y+5,depth+2,h-5,4,RGBA8(90,134,193,255),RGBA8(14,32,63,255));
        ui_fill_gradient(u,x+4,y-4,w-2,8,2,RGBA8(139,211,243,255),RGBA8(36,64,98,255));
        if(w>=25&&h>=25)orbit_icon(u,x+w/2-12,y+h/2-12,12,ORBIT_B);
    }
    /* Crisp specular front rim; draws over the texture without covering art. */
    int rim=focus?2:1;
    u32 rimc=focus?ORBIT_B:RGBA8(133,181,220,150);
    for(int i=0;i<3;i++){
        float t0=(float)i/3.0f,t1=(float)(i+1)/3.0f;
        int fx0=(int)(face[0][0]+(face[1][0]-face[0][0])*t0),fx1=(int)(face[0][0]+(face[1][0]-face[0][0])*t1);
        int fy0=(int)(face[0][1]+(face[1][1]-face[0][1])*t0),fy1=(int)(face[0][1]+(face[1][1]-face[0][1])*t1);
        ui_line(u,fx0,fy0,fx1,fy1,rim,rimc);
        int by0=(int)(face[3][1]+(face[2][1]-face[3][1])*t0),by1=(int)(face[3][1]+(face[2][1]-face[3][1])*t1);
        ui_line(u,fx0,by0,fx1,by1,rim,rimc);
    }
    ui_line(u,(int)face[0][0],(int)face[0][1],(int)side[1][0],(int)side[1][1],rim,rimc);
}
static void game_case_flow(Ui*u,int mode){
    int total=(int)game_library.count;const int pitch=208,viewport=1118;
    os_config(&browse,6,mode,(total-1)*pitch+viewport,viewport,browse.page==6&&browse.layout==mode?browse.selected:-1,pitch);
    if(!browse.dragging&&browse.selected!=g_section_selected){browse.selected=g_section_selected;browse.target=g_section_selected*pitch;browse.opacity=1;}
    float center=browse.pos/pitch;
    /* Cards follow the scroll with continuous perspective yaw/tilt motion. */
    ui_clip_set(u,124,153,1118,386);
    for(int pass=0;pass<2;pass++)for(int id=(int)center-3;id<=(int)center+4;id++){
        if(id<0||id>=total)continue;
        float d=id-center;float a=fabsf(d);bool focus=id==g_section_selected;
        if((pass==1)!=focus||a>3.5f)continue;
        int h=mode==5?(int)(324-43*fminf(a,3)):270;
        int w=mode==5?(int)(220-24*fminf(a,3)):178;
        int x=683+(int)(d*pitch)-w/2,y=153+(350-h)/2;
        float yaw=os_clamp(-d*0.115f,-0.34f,0.34f);
        float tilt=os_clamp(d*0.055f,-0.18f,0.18f);
        game_case(u,id,x,y,w,h,mode==5?21:15,focus,yaw,tilt);
        if(mode==6)orbit_label(u,x,y+h+8,game_library.entries[id].title,16,ORBIT_W,w);
        browse_row(x,y,w+15,h,id,124,153,1242,539);
    }
    ui_clip_clear(u);browse_scrollbar(u,true,124,544,1118);
}
static void game_other_layout(Ui*u,int layout){
 if(layout==5||layout==6){game_case_flow(u,layout);return;}
 const OrbitLayout*d=&orbit_game_layouts[layout];int cols=d->cols,pitch=d->pitch,total=(int)game_library.count;
 os_config(&browse,6,layout,((total+cols-1)/cols)*pitch,386,g_section_selected/cols,pitch);
 int first=(int)browse.pos/pitch*cols,shift=(int)browse.pos%pitch;
 if(layout==3){orbit_panel(u,124,153,305,386,16,false);game_art_box(u,g_section_selected,142,163,269,362);}
 int start=layout==3?444:124,w=(1242-start)/cols;
 ui_clip_set(u,start,153,1242-start,386);
 for(int j=0;j<cols*(386/pitch+2)&&first+j<total;j++){
   int id=first+j,x=start+j%cols*w,y=153+j/cols*pitch-shift;GameEntry*g=&game_library.entries[id];
   orbit_panel(u,x,y,w-9,pitch-5,10,id==g_section_selected);
   if(layout==7){game_case(u,id,x+24,y+7,w-58,pitch-45,13,id==g_section_selected,id==g_section_selected?0.08f:0.0f,0.0f);orbit_label(u,x+12,y+pitch-31,g->title,16,ORBIT_W,w-27);}
   else if(layout==2){game_art_box(u,id,x+12,y+7,w-33,pitch-43);orbit_label(u,x+12,y+pitch-31,g->title,16,ORBIT_W,w-27);}
   else if(layout==3){orbit_label(u,x+18,y+11,g->title,20,ORBIT_W,w-40);ui_text_truncated(u,x+18,y+36,game_type(g),15,ORBIT_B,w-40);}
   else{int side=pitch-14;game_art_box(u,id,x+9,y+5,side,side);orbit_label(u,x+side+23,y+9,g->title,19,ORBIT_W,w-side-40);ui_text_truncated(u,x+side+23,y+34,game_type(g),15,ORBIT_B,w-side-40);}
   browse_row(x,y,w-9,pitch-5,id,start,153,1242,539);
 }
 ui_clip_clear(u);browse_scrollbar(u,false,1237,153,386);
}
static void game_draw(Ui*u){
 game_key_receive();game_wanted=-1;
 if(!game_art_initialized)game_covers_clear();
 /* Prioritize the focused game's cover so async decode fills real artwork
  * instead of leaving placeholder boxes. */
 if(game_library.count&&g_section_selected<(int)game_library.count)game_cover_get(g_section_selected);
 char subtitle[80];snprintf(subtitle,sizeof subtitle,"Local library   /   %zu games%s",game_library.count,game_library.truncated?"+":"");
 orbit_shell(u,6,"Games",subtitle);
 orbit_control(u,124,91,150,"Refresh",false,TCH_SECTION_ACTION,60);
 orbit_control(u,287,91,175,"Library folder",false,TCH_SECTION_ACTION,61);
 orbit_control(u,475,91,200,"Find cover",false,TCH_SECTION_ACTION,65);
 orbit_control(u,688,91,200,"Local metadata",false,TCH_SECTION_ACTION,68);
 if(game_library.count)orbit_control(u,901,91,220,"Game options  X",false,TCH_SECTION_ACTION,67);
 if(!game_library.count){
   orbit_panel(u,124,153,1118,388,18,false);
   orbit_title(u,160,192,!game_ready?"Indexing game library...":game_scan_ok?"No games in this folder":"Select a readable game folder",27,ORBIT_W);
   ui_text_truncated(u,160,240,g_settings.games_folder,20,ORBIT_M,1000);
   ui_text(u,160,290,"NRO, NUP, NSP, XCI, NSZ",19,ORBIT_B);
   ui_text(u,160,330,"Place an optional JPG or PNG with the same filename beside a game.",18,ORBIT_M);
 }else{
   if(g_settings.games_view)game_other_layout(u,g_settings.games_view);else{
   os_config(&browse,6,0,(int)game_library.count*225,1118,g_section_selected,225);
   int first=(int)browse.pos/225,shift=(int)browse.pos%225;
   ui_clip_set(u,124,153,1118,386);
   for(int i=0;i<6&&first+i<(int)game_library.count;i++){
     GameEntry*g=&game_library.entries[first+i];int x=124+i*225-shift;bool focus=first+i==g_section_selected;
     orbit_panel(u,x,153,214,386,16,focus);
     GameArt*art=game_cover_get(first+i);
     if(art&&art->pixels){
       /* Preserve physical cover proportions, including square embedded icons. */
       float scale=fminf(198.0f/art->w,293.0f/art->h);int iw=(int)(art->w*scale),ih=(int)(art->h*scale);if(iw<1)iw=1;if(ih<1)ih=1;
       ui_image_rounded(u,x+8+(198-iw)/2,161+(293-ih)/2,iw,ih,12,art->pixels,art->w,art->h);
     }
     else{ui_fill_gradient(u,x+8,161,198,293,12,RGBA8(36,65,112,255),RGBA8(10,23,48,255));orbit_icon(u,x+94,290,12,ORBIT_B);}
     orbit_label(u,x+12,469,g->title,20,ORBIT_W,190);
     char game_meta[100];snprintf(game_meta,sizeof game_meta,"%s%s",game_type(g),g->role==GAME_UPDATE?" / Update only":g->role==GAME_DLC?" / DLC only":g->addon_count?" / Add-ons":"");
     ui_text_truncated(u,x+12,501,game_meta,16,ORBIT_B,190);
     browse_row(x,153,214,386,first+i,124,153,1242,539);
   }
   ui_clip_clear(u);browse_scrollbar(u,true,124,544,1118);
   }
   GameEntry*g=&game_library.entries[g_section_selected];
   orbit_panel(u,124,553,1118,85,16,false);
   orbit_label(u,148,570,g->title,24,ORBIT_W,710);
   engine_options_load(g->path);
   ui_text(u,148,606,g->type==1?"Local homebrew":engine_available()?engine_mode_label(game_engine_options.mode):"Engine not packaged",17,ORBIT_M);
   if(!g->role)orbit_control(u,1010,574,206,"Play",true,TCH_SECTION_ACTION,62);
   else ui_text(u,1000,591,"Add-on only",18,ORBIT_M);
   if(g->addon_count){char info[80];snprintf(info,sizeof info,"%u add-on file%s",g->addon_count,g->addon_count==1?"":"s");ui_text_truncated(u,718,606,info,15,ORBIT_B,240);}
 }
 if(game_options_open&&game_library.count){
   ui_orbit_enter(130,g_settings.animations);
   GameEntry*g=&game_library.entries[g_section_selected];engine_options_load(g->path);
   touch_targets_clear();orbit_panel(u,537,143,705,480,20,false);
   orbit_title(u,562,160,"Game options",26,ORBIT_W);
   orbit_label(u,562,192,g->title,17,ORBIT_M,650);
   const char*names[]={"Automatic","Direct / Switch 2","Direct / Switch 1","LayeredFS","Find cover","Choose update file","Clear attached update","Language","Loader memory","Graphics memory","Attach detected add-ons","Sync missing covers","Scan local metadata","Close"};
   const int glyph[]={12,14,14,9,21,2,18,4,4,4,2,3,1,11};
   for(int i=0;i<14;i++){int col=i>=7,y=224+(i-(col?7:0))*51,x=555+col*339;
     bool focus=i==game_options_row;orbit_panel(u,x,y,324,46,10,focus);
     bool enabled=i>=4||game_mode_allowed(g,(unsigned)i);
     orbit_icon(u,x+11,y+14,glyph[i],enabled?ORBIT_B:ORBIT_M);
     orbit_label(u,x+44,y+15,names[i],17,enabled?ORBIT_W:ORBIT_M,272);
     if(i<4&&(unsigned)i==game_engine_options.mode)orbit_icon(u,x+290,y+14,10,ORBIT_G);
     touch_add(x,y,324,46,TCH_SECTION_ACTION,70+i);
   }
   char info[112];snprintf(info,sizeof info,"Language %s  /  Loader %u MB  /  GPU %u MB",game_engine_options.language[0]?game_engine_options.language:"System",game_engine_options.loader_mb,game_engine_options.gpu_mb);
   ui_text_truncated(u,562,586,game_engine_options.update[0]?game_engine_options.update:info,14,ORBIT_M,650);
 }
 if(game_picker_open){ui_orbit_enter(131,g_settings.animations);game_picker_draw(u);ui_text_truncated(u,278,598,game_picker_message,15,ORBIT_B,730);}
 if(game_art_open){ui_orbit_enter(132,g_settings.animations);game_suggestions_draw(u);}

}
static void game_folder_edit(void){
 char b[512];if(prompt_text("Games folder","Enter an SD path, for example sdmc:/games",g_settings.games_folder,b,sizeof b)){
   struct stat st;if(strncmp(b,"sdmc:/",6)||!b[6]||!games_path_valid(b)||stat(b,&st)||!S_ISDIR(st.st_mode)){set_status("Invalid games folder");return;}
   char old[512];strcpy(old,g_settings.games_folder);strcpy(g_settings.games_folder,b);char err[128];
   if(settings_save(SETTINGS_PATH,&g_settings,err,sizeof err)){strcpy(g_settings.games_folder,old);set_status("Games folder not saved");}else{game_library.count=0;game_covers_clear();game_refresh();}
 }
}
static bool game_nro_valid(const char *p){unsigned char magic[4];FILE*f=fopen(p,"rb");if(!f)return false;bool ok=!fseek(f,16,SEEK_SET)&&fread(magic,1,4,f)==4&&(!memcmp(magic,"NRO0",4)||!memcmp(magic,"OUN0",4));fclose(f);return ok;}
static void game_launch_stage(int stage,const char*message){
 /* Use the exact same progress panel/bar geometry as install, update and
  * download progress so "Preparing" never looks like a different screen. */
 if(!g_ui||!game_library.count)return;
 GameEntry*g=&game_library.entries[g_section_selected];
 ui_begin(g_ui);touch_targets_clear();orbit_shell(g_ui,6,"Games","Preparing game");
 orbit_panel(g_ui,124,104,1118,201,18,false);
 GameArt*art=game_cover_get(g_section_selected);
 if(art&&art->pixels&&art->w>0&&art->h>0){
   float scale=fminf(58.f/art->w,58.f/art->h);int iw=(int)(art->w*scale),ih=(int)(art->h*scale);
   if(iw>0&&ih>0)ui_image_rounded(g_ui,154+(58-iw)/2,134+(58-ih)/2,iw,ih,12,art->pixels,art->w,art->h);
 }else{
   ui_fill_gradient(g_ui,154,134,58,58,15,RGBA8(55,224,241,255),RGBA8(10,23,48,255));
   orbit_icon(g_ui,171,151,12,ORBIT_W);
 }
 orbit_label(g_ui,233,135,g->title,26,ORBIT_W,782);
 const char*steps[]={"Validating","Preparing","Handoff","Launch"};
 char detail[160];
 if(stage>=1&&stage<=4)snprintf(detail,sizeof detail,"%s  ·  %s",steps[stage-1],message?message:"");
 else snprintf(detail,sizeof detail,"%s",message?message:"Preparing game");
 ui_text_truncated(g_ui,155,174,detail,18,ORBIT_M,940);
 orbit_bar(g_ui,155,224,1050,(double)(stage>=1?stage:1)/4.0);
 char pct[16];snprintf(pct,sizeof pct,"%d%%",(stage>=1?stage:1)*25);
 orbit_title(g_ui,1146,251,pct,23,ORBIT_B);
 ui_end(g_ui);
}
static bool game_mode_allowed(const GameEntry*g,unsigned mode){
 if(mode==ENGINE_AUTO)return true;
 if(g->type==1||g->role)return false;
 if(mode==ENGINE_DIRECT2)return g->type==2&&games_platform(g)!=1;
 if(mode==ENGINE_DIRECT1)return g->type==3&&!ends_with_ci(g->path,".nsz")&&games_platform(g)!=2;
 return mode==ENGINE_LAYERED;
}
static void game_launch(void){
 if(!game_library.count)return;
 if(game_seen!=game_revision){set_status("Wait for the game index to refresh");return;}
 GameEntry*g=&game_library.entries[g_section_selected];const char*p=g->path;
 if(g->role){set_status("Update or DLC is not a standalone game");return;}
 if(g->type!=1){
  if(!engine_available()){set_status("Internal engine not packaged");return;}
  if(engine_needs_recovery()||access(ORBIT_ENGINE_STATE,F_OK)==0||access(ORBIT_ENGINE_FOREIGN,F_OK)==0||access(ORBIT_ENGINE_FOREIGN2,F_OK)==0){set_status("Restore previous LayeredFS session first");return;}
  if(store_busy()){set_status("Stop active transfers before launching");return;}
  engine_options_load(p);
  EngineRequest request=game_engine_options;
  if(!game_mode_allowed(g,request.mode)){request.mode=ENGINE_AUTO;set_status("Unsupported saved mode; using Automatic");}
  if(request.mode==ENGINE_DIRECT1||request.mode==ENGINE_DIRECT2||request.mode==ENGINE_AUTO){request.update[0]=0;memset(request.dlc,0,sizeof request.dlc);request.donor=0;request.gpu_mb=0;}
  if(!engine_handoff_staged(&request,game_launch_stage)){transfer_server_resume(g_transfer_server);set_status("Internal engine handoff failed");local_report(REPORT_ENGINE_HANDOFF,-1);}return;
 }
 if(!game_nro_valid(p)){set_status("Invalid NRO");return;}
 if(store_busy()){set_status("Stop active transfers before launching");return;}
 char args[GAME_PATH+4];snprintf(args,sizeof args,"\"%s\"",p);
 if(R_SUCCEEDED(envSetNextLoad(p,args)))g_quit=true;
 else{transfer_server_resume(g_transfer_server);set_status("hbmenu rejected launch");local_report(REPORT_NRO_HANDOFF,-1);}
}
static void game_find_cover(void){
 if(!game_library.count||game_seen!=game_revision){set_status("Wait for game library indexing");return;}
 game_key_receive();
 GameEntry*g=&game_library.entries[g_section_selected];
 if(g->type==1){set_status("Homebrew uses its original embedded icon");return;}
 if(strcmp(game_search_path,g->path)){int role;uint64_t id;games_clean_title(g->title,game_search_title,sizeof game_search_title,&role,&id);snprintf(game_search_path,sizeof game_search_path,"%s",g->path);}
 char query[256];
 if(!prompt_text("Find cover","Edit the game title to search online",game_search_title,query,sizeof query)||!query[0])return;
 snprintf(game_search_title,sizeof game_search_title,"%s",query);
 if(store_busy()){set_status("Wait for transfers to finish before fetching artwork");return;}
 GameEntry copy=*g;snprintf(copy.title,sizeof copy.title,"%s",query);
 char err[128]={0},path[GAME_PATH];
 game_suggestions_clear();set_status("Looking up cover...");draw_shop(g_ui);
 if(game_art_key[0])game_cover_suggest(&copy,g_settings.games_folder,game_art_key,&game_suggestions,err,sizeof err);
 if(game_suggestions.count<GAME_COVER_SUGGESTIONS){
  copy.cover[0]=0;
  if(!game_cover_box_preview(&copy,g_settings.games_folder,path,sizeof path,err,sizeof err)){
    CoverSuggestion*item=&game_suggestions.items[game_suggestions.count++];
    snprintf(item->title,sizeof item->title,"%s",copy.title);
    snprintf(item->preview,sizeof item->preview,"%s",path);
  }
 }
 for(int i=0;i<game_suggestions.count;i++)ui_load_image(game_suggestions.items[i].preview,&game_suggestion_pixels[i],&game_suggestion_w[i],&game_suggestion_h[i]);
 snprintf(game_art_message,sizeof game_art_message,"%s",game_art_key[0]?"No matching artwork. Edit the search to use a shorter title.":"No exact box cover. Edit search or add SteamGridDB key in Settings.");
 game_art_choice=0;game_art_open=true;game_options_open=false;
 set_status(game_suggestions.count?"Select a cover. Only the chosen image will be saved.":"No artwork found.");
 transfer_server_resume(g_transfer_server);
}
static void game_suggestions_input(const TouchRegion*r,u64 down,u64 nav,bool accept,bool exit){
 int action=r&&r->kind==TCH_SECTION_ACTION?r->index:-1;
 if(exit||(down&HidNpadButton_B)||action==95){game_suggestions_clear();return;}
 if(action==94||(down&HidNpadButton_X)){game_suggestions_clear();game_find_cover();return;}
 if(!game_suggestions.count)return;
 if(nav&HidNpadButton_Right)game_art_choice=(game_art_choice+1)%game_suggestions.count;
 else if(nav&HidNpadButton_Left)game_art_choice=(game_art_choice+game_suggestions.count-1)%game_suggestions.count;
 else if(accept||(down&HidNpadButton_A)||(action>=96&&action<96+game_suggestions.count)){
  if(action>=96)game_art_choice=action-96;
  if(store_busy()){set_status("Wait for transfers to finish");return;}
  GameEntry*g=&game_library.entries[g_section_selected];char path[GAME_PATH],err[128]={0};
  if(game_cover_choose(g,g_settings.games_folder,&game_suggestions.items[game_art_choice],path,sizeof path,err,sizeof err))
    set_status("Artwork: %s",err[0]?err:"Cannot save cover");
  else{snprintf(g->cover,sizeof g->cover,"%s",path);game_invalidate_art(g_section_selected);game_suggestions_clear();set_status("Selected artwork saved to SD cache");}
  transfer_server_resume(g_transfer_server);
 }
}
static void game_sync_missing(void){
 game_key_receive();
 if(store_busy()){set_status("Wait for transfers to finish before fetching artwork");return;}
 unsigned tried=0,saved=0;
 /* Bounded, explicitly initiated sync, prioritizing Switch 2. Local physical
  * covers are never replaced. Embedded icons are fallbacks, not box art. */
 for(int pass=0;pass<2&&tried<6;pass++)for(size_t i=0;i<game_library.count&&tried<6;i++){
   GameEntry*g=&game_library.entries[i];
   if(g->type==1||g->cover[0]||(games_platform(g)==2)!=(pass==0))continue;
   char err[128]={0},path[GAME_PATH];
   tried++;set_status("Artwork sync %u / 6",tried);draw_shop(g_ui);
   if(!game_cover_box_fetch(g,g_settings.games_folder,path,sizeof path,err,sizeof err)||(game_art_key[0]&&!game_cover_fetch(g,g_settings.games_folder,game_art_key,path,sizeof path,err,sizeof err))){
     snprintf(g->cover,sizeof g->cover,"%s",path);game_invalidate_art(i);saved++;
   }
 }
 transfer_server_resume(g_transfer_server);
 set_status("Artwork sync: %u saved, %u checked",saved,tried);
}
static void game_scan_local(void){
 if(!engine_available()){set_status("Local inspector not packaged");return;}
 if(engine_needs_recovery()||access(ORBIT_ENGINE_STATE,F_OK)==0||access(ORBIT_ENGINE_FOREIGN,F_OK)==0||access(ORBIT_ENGINE_FOREIGN2,F_OK)==0){set_status("Restore previous LayeredFS session first");return;}
 if(store_busy()){set_status("Finish transfers before local inspection");return;}
 EngineRequest r={0};r.mode=ENGINE_INSPECT;snprintf(r.game,sizeof r.game,"%s",g_settings.games_folder);
 if(!engine_handoff(&r)){transfer_server_resume(g_transfer_server);set_status("Local inspector could not start");}
}
static void game_picker_start(const GameEntry*g){
 memset(&game_picker,0,sizeof game_picker);game_picker_index=0;
 const char*initial=game_engine_options.update[0]?game_engine_options.update:g->path;
 const char*end=strrchr(initial,'/');
 if(end&&end>initial+5&&(size_t)(end-(initial+6))<sizeof game_picker.relative&&end>=initial+6)
   snprintf(game_picker.relative,sizeof game_picker.relative,"%.*s",(int)(end-(initial+6)),initial+6);
 if(fb_scan(&game_picker,"sdmc:/")){game_picker.relative[0]=0;if(fb_scan(&game_picker,"sdmc:/")){set_status("Cannot open SD card");return;}}
 game_picker_open=true;game_options_open=false;game_picker_message[0]=0;
}
static void game_picker_input(const TouchRegion*r,u64 down,u64 nav,bool accept,bool exit){
 int action=r&&r->kind==TCH_SECTION_ACTION?r->index:-1;
 if(action==91||exit||(down&HidNpadButton_B)){game_picker_open=false;return;}
 if(action==90||(down&HidNpadButton_X)){fb_parent(&game_picker,"sdmc:/");game_picker_index=0;return;}
 bool use=(down&HidNpadButton_A)||accept;
 if(r&&r->kind==TCH_SECTION_ROW&&r->index>=0&&r->index<(int)game_picker.count){game_picker_index=r->index;use=true;}
 else if(nav&HidNpadButton_Down)game_picker_index++;
 else if(nav&HidNpadButton_Up)game_picker_index--;
 if(game_picker_index<0)game_picker_index=0;if(game_picker_index>=(int)game_picker.count)game_picker_index=game_picker.count?(int)game_picker.count-1:0;
 if(!use||!game_picker.count)return;
 FbEntry*e=&game_picker.entries[game_picker_index];
 char path[FB_PATH];if(!fb_entry_path(&game_picker,"sdmc:/",game_picker_index,path,sizeof path))return;
 bool package=ends_with_ci(path,".nsp")||ends_with_ci(path,".xci")||ends_with_ci(path,".nsz");
 if(e->dir&&!package){if(!fb_enter(&game_picker,"sdmc:/",game_picker_index))game_picker_index=0;return;}
 if(!package||strlen(path)>=sizeof game_engine_options.update||!strcmp(path,game_engine_options.game)){snprintf(game_picker_message,sizeof game_picker_message,"Select a separate NSP, XCI or NSZ update");return;}
 if(game_library.entries[g_section_selected].type!=3||game_library.entries[g_section_selected].role){
    snprintf(game_picker_message,sizeof game_picker_message,"Separate update requires an NSP/XCI/NSZ base; NUP is not supported.");return;
 }
 EngineRequest old=game_engine_options;
 game_engine_options.mode=ENGINE_LAYERED;
 snprintf(game_engine_options.update,sizeof game_engine_options.update,"%s",path);
 if(!engine_request_valid(&game_engine_options)||!engine_options_save()){game_engine_options=old;snprintf(game_picker_message,sizeof game_picker_message,"Update path not saved");return;}
 game_picker_open=false;game_options_open=false;set_status("Update path saved. Verified against base at launch (LayeredFS).");
}
static void game_option_apply(int i){
 if(!game_library.count)return;
 GameEntry*g=&game_library.entries[g_section_selected];engine_options_load(g->path);
 EngineRequest old=game_engine_options,*r=&game_engine_options;
 if(i<4&&i>=0){
  if(!game_mode_allowed(g,(unsigned)i)){set_status("Mode unsupported for this game format. Choose Automatic or a compatible mode.");return;}
  r->mode=i;
 }else if(i==4){game_options_open=false;game_find_cover();return;}
 else if(i==5){game_picker_start(g);return;}
 else if(i==6){r->update[0]=0;}
 else if(i==7){const char*lang[]={"","en-US","en-GB","nl","de","fr","es","ja"};unsigned a=0;for(unsigned k=0;k<sizeof lang/sizeof lang[0];k++)if(!strcmp(r->language,lang[k]))a=k;snprintf(r->language,sizeof r->language,"%s",lang[(a+1)%(sizeof lang/sizeof lang[0])]);}
 else if(i==8){unsigned val[]={0,128,256,512,1024,2048},a=0;for(unsigned k=0;k<6;k++)if(r->loader_mb==val[k])a=k;r->loader_mb=val[(a+1)%6];}
 else if(i==9){unsigned val[]={0,32,64,128,256,512},a=0;for(unsigned k=0;k<6;k++)if(r->gpu_mb==val[k])a=k;r->gpu_mb=val[(a+1)%6];}
 else if(i==10){
  if(r->mode!=ENGINE_LAYERED){set_status("Separate add-ons require LayeredFS in this engine; Direct requires prepared content");return;}
  if(g->type==2){set_status("Separate add-ons are not supported for NUP");return;}
  if(!g->addon_count){set_status("No matching add-on files detected");return;}
  snprintf(r->update,sizeof r->update,"%s",g->update);
  memcpy(r->dlc,g->dlc,sizeof r->dlc);
 }else if(i==11){game_options_open=false;game_sync_missing();return;}
 else if(i==12){game_options_open=false;game_scan_local();return;}
 else {game_options_open=false;return;}
 if(!engine_request_valid(r)||!engine_options_save()){game_engine_options=old;set_status("Could not save game options");}
 else set_status("Game options saved: %s",engine_mode_label(r->mode));
}
static void game_input(const TouchRegion*r,u64 down,u64 nav,bool accept,bool exit){
 int action=r&&r->kind==TCH_SECTION_ACTION?r->index:-1;
 if(game_art_open){game_suggestions_input(r,down,nav,accept,exit);draw_shop(g_ui);return;}
 if(game_picker_open){game_picker_input(r,down,nav,accept,exit);draw_shop(g_ui);return;}
 if(game_options_open){
   if((down&(HidNpadButton_B|HidNpadButton_X))||exit)game_options_open=false;
   else if(action>=70&&action<=83){game_options_row=action-70;game_option_apply(game_options_row);}
   else if((down&HidNpadButton_A)||accept)game_option_apply(game_options_row);
   else if(nav&HidNpadButton_Down)game_options_row=(game_options_row+1)%14;
   else if(nav&HidNpadButton_Up)game_options_row=(game_options_row+13)%14;
   else if(nav&HidNpadButton_Right){if(game_options_row<7)game_options_row+=7;}
   else if(nav&HidNpadButton_Left){if(game_options_row>=7)game_options_row-=7;}
   draw_shop(g_ui);return;
 }
 if((down&HidNpadButton_B)||exit){g_section_view=0;draw_shop(g_ui);return;}
 if(action==60){game_refresh();}
 else if(action==61||(down&HidNpadButton_Minus)){game_folder_edit();}
 else if(action==66||(down&HidNpadButton_ZR)){game_sync_missing();}
 else if(action==65){game_find_cover();}
 else if(action==68){game_scan_local();}
 else if(down&HidNpadButton_Y){ui_orbit_layout_changed();int old=g_settings.games_view;g_settings.games_view=(old+1)%GAME_LAYOUT_COUNT;char err[128];if(settings_save(SETTINGS_PATH,&g_settings,err,sizeof err))g_settings.games_view=old;set_status("Layout: %s",orbit_game_layouts[g_settings.games_view].name);}
 else if(game_library.count&&(action==67||(down&HidNpadButton_X))){game_options_open=true;game_options_row=0;}
 else if(r&&r->kind==TCH_SECTION_ROW){if(r->index>=0&&r->index<(int)game_library.count)g_section_selected=r->index;}
 else if(game_library.count&&(action==62||(down&HidNpadButton_A)||accept)){if(game_library.entries[g_section_selected].role)set_status("Add-on only; choose a base game");else game_launch();}
 else if(game_library.count){int step=g_settings.games_view?orbit_game_layouts[g_settings.games_view].cols:5;int change=(nav&HidNpadButton_Right)?1:(nav&HidNpadButton_Left)?-1:(nav&HidNpadButton_Down)?step:(nav&HidNpadButton_Up)?-step:0;if(!change)return;g_section_selected+=change;if(g_section_selected<0)g_section_selected=0;if(g_section_selected>=(int)game_library.count)g_section_selected=game_library.count-1;}
 else return;
 draw_shop(g_ui);
}
