/* Native NRO launcher. The Store retains orbit_library.inc unchanged. */
typedef struct { GameEntry game; char package[64]; bool update; } LauncherApp;
static LauncherApp launcher_apps[MAX_DISCOVERED_NROS];
static int launcher_count,launcher_visible[MAX_DISCOVERED_NROS],launcher_total;
static char launcher_query[128];
static bool launcher_menu,launcher_confirm,launcher_yes,launcher_plugins;
static int launcher_choice;
#include "orbit_layouts.h"
#define LAUNCHER_ART_MAX 32
typedef struct {int index,w,h;u32*pixels;} LauncherArt;
static LauncherArt launcher_art[LAUNCHER_ART_MAX];
static unsigned launcher_cache_next;
static bool launcher_ready;
static bool launcher_art_initialized;
static unsigned launcher_seen_revision;
static void launcher_clear_art(void){
    for(int i=0;i<LAUNCHER_ART_MAX;i++){free(launcher_art[i].pixels);launcher_art[i]=(LauncherArt){.index=-1};}
    launcher_cache_next=0;launcher_art_initialized=true;
}
static const HbPackage*launcher_package(const LauncherApp*a){
    if(!a->package[0])return NULL;
    for(int i=0;i<g_manifest.count;i++)if(!strcmp(g_manifest.items[i].name,a->package))return &g_manifest.items[i];
    return NULL;
}
static int launcher_cmp(const void*a,const void*b){return strcasecmp(((const LauncherApp*)a)->game.title,((const LauncherApp*)b)->game.title);}
static bool launcher_is_plugin(const LauncherApp*a){return !strncmp(a->game.path,"sdmc:/kaihen/",13);}
static void launcher_filter(void){
    launcher_total=0;
    for(int i=0;i<launcher_count;i++)
        if(launcher_is_plugin(&launcher_apps[i])==launcher_plugins&&(!launcher_query[0]||strcasestr(launcher_apps[i].game.title,launcher_query)))launcher_visible[launcher_total++]=i;
    if(g_section_selected>=launcher_total)g_section_selected=launcher_total-1;
    if(g_section_selected<0)g_section_selected=0;
}
/* A snapshot owns all worker memory. No catalog/selection or renderer state
 * is accessed by a worker. Installation changes advance a revision; stale
 * results are discarded instead of replacing a newer snapshot. */
typedef struct {HbPackage pkg;char expected[MAX_NRO_PATH];} LauncherPackage;
typedef struct {LauncherApp apps[MAX_DISCOVERED_NROS];int count,npackages;LauncherPackage*packages;unsigned revision;} LauncherSnapshot;
static LauncherSnapshot launcher_snapshot;
#ifndef LAUNCHER_HOST_TEST
static Thread launcher_thread;
static atomic_bool launcher_done;
static bool launcher_running;
static void launcher_scan_directory(LauncherSnapshot*s,const char*dir,int depth,bool recurse){
    if(depth>8||s->count>=MAX_DISCOVERED_NROS)return;
    DIR*d=opendir(dir);if(!d)return;
    struct dirent*e;
    while(s->count<MAX_DISCOVERED_NROS&&(e=readdir(d))){
        if(skip_scan_dir(e->d_name)||!strcasecmp(e->d_name,"orbit-engine")||!strcasecmp(e->d_name,".runtime")||e->d_name[0]=='.')continue;
        char path[MAX_NRO_PATH];
        int n=snprintf(path,sizeof path,"%s/%s",dir,e->d_name);
        if(n<0||(size_t)n>=sizeof path)continue;
        struct stat st;if(lstat(path,&st))continue;
        if(S_ISDIR(st.st_mode)&&recurse)launcher_scan_directory(s,path,depth+1,true);
        else if(S_ISREG(st.st_mode)&&ends_with_ci(path,".nro")&&!is_self_nro_path(path)){
            LauncherApp*a=&s->apps[s->count];memset(a,0,sizeof *a);
            if(games_read_nro(path,&a->game))s->count++;
        }
    }
    closedir(d);
}
#endif
static void launcher_build(LauncherSnapshot*s){
    s->count=0;
#ifdef LAUNCHER_HOST_TEST
    rebuild_nro_index();
    for(int i=0;i<g_nro_count;i++){
        if(is_self_nro_path(g_nro_paths[i]))continue;
        LauncherApp*a=&s->apps[s->count];memset(a,0,sizeof *a);
        if(games_read_nro(g_nro_paths[i],&a->game))s->count++;
    }
#else
    launcher_scan_directory(s,"sdmc:/switch",0,true);
    launcher_scan_directory(s,"sdmc:/brewstore",0,true);
    launcher_scan_directory(s,"sdmc:/iz2s",0,true);
    launcher_scan_directory(s,"sdmc:/kaihen",0,true);
    launcher_scan_directory(s,"sdmc:",0,false);
#endif
    /* Read each install receipt ONCE, not once for every installed NRO. */
    for(int j=0;s->count&&j<s->npackages;j++){
        LauncherPackage*p=&s->packages[j];char ver[64]={0},hash[65]={0},actual[MAX_NRO_PATH]={0};
        bool known=read_state(&p->pkg,ver,sizeof ver,hash,sizeof hash,actual,sizeof actual,NULL,NULL);
        for(int i=0;i<s->count;i++){
            LauncherApp*a=&s->apps[i];if(a->package[0])continue;
            if(strcasecmp(a->game.path,p->expected)&&(!known||strcasecmp(a->game.path,actual)))continue;
            snprintf(a->package,sizeof a->package,"%s",p->pkg.name);
            if(!p->pkg.local_only){
#ifdef LAUNCHER_HOST_TEST
                a->update=true;
#else
                a->update=catalog_version_update(&p->pkg,known&&ver[0]?ver:a->game.version,hash);
#endif
            }
        }
    }
    qsort(s->apps,s->count,sizeof s->apps[0],launcher_cmp);
}
#ifndef LAUNCHER_HOST_TEST
#define LAUNCHER_CACHE BREWSTORE_ROOT "/launcher-v7.bin"
static void launcher_cache_save(void){
    FILE*f=fopen(LAUNCHER_CACHE ".tmp","wb");if(!f)return;
    const unsigned header[]={0x4f524237,sizeof(LauncherApp),(unsigned)launcher_count};
    bool ok=fwrite(header,sizeof header,1,f)==1&&fwrite(launcher_apps,sizeof launcher_apps[0],launcher_count,f)==(size_t)launcher_count;
    if(fclose(f))ok=false;
    if(ok)rename(LAUNCHER_CACHE ".tmp",LAUNCHER_CACHE);else remove(LAUNCHER_CACHE ".tmp");
}
static void launcher_cache_load(void){
    FILE*f=fopen(LAUNCHER_CACHE,"rb");if(!f)return;
    unsigned h[3];bool ok=fread(h,sizeof h,1,f)==1&&h[0]==0x4f524237&&h[1]==sizeof(LauncherApp)&&h[2]<=MAX_DISCOVERED_NROS;
    if(ok)ok=fread(launcher_apps,sizeof launcher_apps[0],h[2],f)==h[2]&&fgetc(f)==EOF;
    fclose(f);if(!ok)return;
    unsigned kept=0;
    for(unsigned i=0;i<h[2];i++){
        LauncherApp*a=&launcher_apps[i];GameEntry*g=&a->game;
        if(!memchr(g->path,0,sizeof g->path)||!memchr(g->title,0,sizeof g->title)||!memchr(g->version,0,sizeof g->version)||!memchr(g->author,0,sizeof g->author)||
           !memchr(a->package,0,sizeof a->package)||!games_path_valid(g->path)||strncmp(g->path,"sdmc:/",6)||!ends_with_ci(g->path,".nro")||g->type!=1)return;
        /* Never use an unverified receipt association from disk for mutation. */
        a->package[0]=0;a->update=false;
        if(!is_self_nro_path(g->path)){if(kept!=i)launcher_apps[kept]=*a;kept++;}
    }
    launcher_count=kept;launcher_ready=true;launcher_clear_art();launcher_filter();
}
#else
static void launcher_cache_save(void){}
#endif
static bool launcher_prepare(void){
    LauncherSnapshot*s=&launcher_snapshot;s->npackages=g_manifest.count;
    s->packages=calloc((size_t)s->npackages,sizeof *s->packages);
    if(s->npackages&&!s->packages)return false;
    for(int j=0;j<s->npackages;j++){
        s->packages[j].pkg=g_manifest.items[j];
        package_install_path(&s->packages[j].pkg,s->packages[j].expected,sizeof s->packages[j].expected);
    }
    s->revision=g_launcher_revision;return true;
}
static void launcher_publish(void){
    LauncherSnapshot*s=&launcher_snapshot;
    if(!launcher_art_initialized)launcher_clear_art();
    free(s->packages);s->packages=NULL;
    if(s->revision!=g_launcher_revision)return;
    char selected[GAME_PATH]={0};
    if(g_section_view==7&&launcher_total&&g_section_selected<launcher_total)
        snprintf(selected,sizeof selected,"%s",launcher_apps[launcher_visible[g_section_selected]].game.path);
    /* Keep previously decoded icons if the same path and art geometry still
       exist at the same sorted index. Other cached slots are invalidated. */
    for(int j=0;j<LAUNCHER_ART_MAX;j++){int i=launcher_art[j].index;
        if(i<0||i>=launcher_count||i>=s->count||!s->apps[i].game.path[0]||
           strcmp(launcher_apps[i].game.path,s->apps[i].game.path)||
           strcmp(launcher_apps[i].game.version,s->apps[i].game.version)||
           launcher_apps[i].game.art_offset!=s->apps[i].game.art_offset||
           launcher_apps[i].game.art_size!=s->apps[i].game.art_size){
           free(launcher_art[j].pixels);launcher_art[j]=(LauncherArt){.index=-1};
        }}
    memcpy(launcher_apps,s->apps,(size_t)s->count*sizeof s->apps[0]);
    launcher_count=s->count;launcher_seen_revision=s->revision;launcher_ready=true;launcher_cache_save();
    int previous=g_section_selected;launcher_filter();
    if(g_section_view!=7)g_section_selected=previous;
    else if(selected[0])for(int j=0;j<launcher_total;j++)if(!strcmp(launcher_apps[launcher_visible[j]].game.path,selected)){g_section_selected=j;break;}
}
#ifndef LAUNCHER_HOST_TEST
static void launcher_worker(void*unused){(void)unused;launcher_build(&launcher_snapshot);atomic_store(&launcher_done,true);}
static bool launcher_start(void){
    if(launcher_running||!launcher_prepare())return false;
    atomic_store(&launcher_done,false);
    if(R_FAILED(threadCreate(&launcher_thread,launcher_worker,NULL,NULL,0x40000,0x30,-2))){free(launcher_snapshot.packages);launcher_snapshot.packages=NULL;return false;}
    if(R_FAILED(threadStart(&launcher_thread))){threadClose(&launcher_thread);free(launcher_snapshot.packages);launcher_snapshot.packages=NULL;return false;}
    launcher_running=true;return true;
}
static void launcher_shutdown(void){
    if(launcher_running){threadWaitForExit(&launcher_thread);threadClose(&launcher_thread);free(launcher_snapshot.packages);launcher_snapshot.packages=NULL;launcher_running=false;}
}
#endif
static void launcher_refresh(void){
    g_launcher_revision++;
#ifdef LAUNCHER_HOST_TEST
    if(launcher_prepare()){launcher_build(&launcher_snapshot);launcher_publish();}
#endif
}
static void launcher_enter(void){launcher_plugins=false;launcher_filter();}
static void launcher_drop_missing(void){
    int n=0;for(int i=0;i<launcher_count;i++){
        if(access(launcher_apps[i].game.path,F_OK)==0||errno!=ENOENT){if(n!=i)launcher_apps[n]=launcher_apps[i];n++;}
    }
    if(n!=launcher_count){launcher_count=n;launcher_clear_art();int previous=g_section_selected;launcher_filter();if(g_section_view!=7)g_section_selected=previous;launcher_cache_save();}
}
static LauncherApp*launcher_selected(void){return launcher_total?&launcher_apps[launcher_visible[g_section_selected]]:NULL;}
/* Artwork is decoded outside the paint path, at most one requested icon
 * per background task. The result is tied to the snapshot revision. */
static int launcher_wanted=-1;
#ifndef LAUNCHER_HOST_TEST
static struct {Thread thread;atomic_bool done;bool running;unsigned revision;GameEntry game;LauncherArt art;} launcher_image;
/* Persist decoded icons, keyed by the original file path and validated
 * against source file metadata. Atomic replacement prevents torn cache files. */
typedef struct {uint32_t magic,w,h;uint64_t size,mtime,offset,art_size;char path[GAME_PATH];} LauncherIconHeader;
static bool launcher_icon_cache(LauncherArt*a,const GameEntry*g,bool write){
    struct stat st;if(stat(g->path,&st)||!S_ISREG(st.st_mode))return false;
    uint64_t key=1469598103934665603ull;for(const unsigned char*c=(const unsigned char*)g->path;*c;c++)key=(key^*c)*1099511628211ull;
    char file[512],tmp[520];snprintf(file,sizeof file,BREWSTORE_ROOT "/launcher-icons/%016llx.rgba",(unsigned long long)key);
    LauncherIconHeader h={0};h.magic=0x4c494338;h.size=st.st_size;h.mtime=st.st_mtime;h.offset=g->art_offset;h.art_size=g->art_size;snprintf(h.path,sizeof h.path,"%s",g->path);
    if(write){
        if(!a->pixels||a->w<1||a->h<1||a->w>256||a->h>256)return false;
        if(path_mkdirs(BREWSTORE_ROOT "/launcher-icons")!=0)return false;
        h.w=a->w;h.h=a->h;snprintf(tmp,sizeof tmp,"%s.tmp",file);FILE*f=fopen(tmp,"wb");if(!f)return false;
        bool ok=fwrite(&h,sizeof h,1,f)==1&&fwrite(a->pixels,4,(size_t)h.w*h.h,f)==(size_t)h.w*h.h;
        if(fclose(f))ok=false;if(ok&&rename(tmp,file)==0)return true;remove(tmp);return false;
    }
    FILE*f=fopen(file,"rb");if(!f)return false;LauncherIconHeader old;
    bool ok=fread(&old,sizeof old,1,f)==1&&old.magic==h.magic&&old.size==h.size&&old.mtime==h.mtime&&old.offset==h.offset&&old.art_size==h.art_size&&memchr(old.path,0,sizeof old.path)&&!strcmp(old.path,h.path)&&old.w&&old.h&&old.w<=256&&old.h<=256;
    u32*pix=ok?malloc((size_t)old.w*old.h*4):NULL;
    if(pix&&fread(pix,4,(size_t)old.w*old.h,f)==(size_t)old.w*old.h&&fgetc(f)==EOF){a->pixels=pix;a->w=old.w;a->h=old.h;fclose(f);return true;}
    free(pix);fclose(f);return false;
}
static void launcher_image_worker(void*unused){
    (void)unused;
    if(!launcher_icon_cache(&launcher_image.art,&launcher_image.game,false)){
        size_t len=0;unsigned char*bytes=games_embedded_art(&launcher_image.game,&len);
        if(bytes){ui_load_image_memory(bytes,len,&launcher_image.art.pixels,&launcher_image.art.w,&launcher_image.art.h);free(bytes);}
        launcher_icon_cache(&launcher_image.art,&launcher_image.game,true);
    }
    atomic_store(&launcher_image.done,true);
}
static bool launcher_tick(void){
    bool changed=false;
    if(launcher_image.running&&atomic_load(&launcher_image.done)){
        threadWaitForExit(&launcher_image.thread);threadClose(&launcher_image.thread);launcher_image.running=false;
        int i=launcher_image.art.index;
        if(i>=0&&i<launcher_count&&!strcmp(launcher_image.game.path,launcher_apps[i].game.path)&&!strcmp(launcher_image.game.version,launcher_apps[i].game.version)&&launcher_image.game.art_size==launcher_apps[i].game.art_size&&launcher_image.game.art_offset==launcher_apps[i].game.art_offset){
            LauncherArt*dest=&launcher_art[launcher_cache_next++%LAUNCHER_ART_MAX];free(dest->pixels);*dest=launcher_image.art;changed=true;
        }else free(launcher_image.art.pixels);
        launcher_image.art.pixels=NULL;
    }
    if(launcher_running&&atomic_load(&launcher_done)&&!launcher_confirm&&!launcher_menu){
        threadWaitForExit(&launcher_thread);threadClose(&launcher_thread);launcher_running=false;
        launcher_publish();changed=true;
    }
    /* Index installed NROs eagerly right after startup so programs and update
     * badges are ready before the user opens the launcher, without blocking UI. */
    if(g_settings.launcher_enabled&&!launcher_running&&!mtp_server_running()&&(!launcher_ready||launcher_seen_revision!=g_launcher_revision))launcher_start();
    if(g_settings.launcher_enabled&&!launcher_image.running&&launcher_wanted>=0&&launcher_wanted<launcher_count&&!mtp_server_running()){
        launcher_image.art=(LauncherArt){.index=launcher_wanted};
        launcher_image.game=launcher_apps[launcher_wanted].game;
        launcher_image.revision=launcher_seen_revision;launcher_wanted=-1;
        atomic_store(&launcher_image.done,false);
        if(R_SUCCEEDED(threadCreate(&launcher_image.thread,launcher_image_worker,NULL,NULL,0x40000,0x30,-2))){
            if(R_SUCCEEDED(threadStart(&launcher_image.thread)))launcher_image.running=true;
            else threadClose(&launcher_image.thread);
        }
    }
    return changed;
}
static void launcher_image_shutdown(void){if(launcher_image.running){threadWaitForExit(&launcher_image.thread);threadClose(&launcher_image.thread);free(launcher_image.art.pixels);launcher_image.running=false;}}
#endif
static void launcher_icon(Ui*u,int index,int x,int y,int side){
    LauncherArt*art=NULL;
    for(int i=0;i<LAUNCHER_ART_MAX;i++)if(launcher_art[i].index==index){art=&launcher_art[i];break;}
    if(!art&&launcher_wanted<0
#ifndef LAUNCHER_HOST_TEST
       &&!(launcher_image.running&&launcher_image.art.index==index)
#endif
    )launcher_wanted=index;
    if(art&&art->pixels){ui_image_rounded(u,x,y,side,side,13,art->pixels,art->w,art->h);return;}
    const HbPackage*pkg=launcher_package(&launcher_apps[index]);
    const CachedIcon*ci=pkg?icon_for(pkg):NULL;
    if(ci&&ci->pixels){ui_image_rounded(u,x,y,side,side,13,ci->pixels,ci->width,ci->height);return;}
    /* Original catalog or embedded icon is decoded outside paint. */
    ui_fill_gradient(u,x,y,side,side,13,RGBA8(42,101,166,255),RGBA8(13,37,75,255));
    orbit_icon(u,x+side/2-12,y+side/2-12,0,ORBIT_W);
}
static void launcher_button(Ui*u,int x,int y,int w,const char*label,int glyph,bool active,int action){
    orbit_control(u,x,y,w,label,active,TCH_SECTION_ACTION,action);
    (void)glyph; /* Shared orbit_control supplies the semantic icon. */
}
static void launcher_card(Ui*u,int pos,int x,int y,int w,int h,int side){
    int index=launcher_visible[pos];LauncherApp*a=&launcher_apps[index];bool selected=pos==g_section_selected;
    orbit_panel(u,x,y,w,h,16,selected);
    launcher_icon(u,index,x+(w-side)/2,y+12,side);
    if(a->update){ui_fill_gradient(u,x+w-39,y+8,31,31,10,RGBA8(91,220,246,255),RGBA8(38,137,223,255));orbit_icon(u,x+w-35,y+11,16,ORBIT_D);}
    orbit_label(u,x+12,y+side+20,a->game.title,19,ORBIT_W,w-24);
    ui_text_truncated(u,x+12,y+side+46,a->game.version[0]?a->game.version:"Homebrew",14,ORBIT_M,w-24);
#ifndef LAUNCHER_HOST_TEST
    browse_row(x,y,w,h,pos,124,149,1242,573);
#else
    touch_add(x,y,w,h,TCH_SECTION_ROW,pos);
#endif
}
static void launcher_draw(Ui*u){
    char label[144];snprintf(label,sizeof label,"Installed applications   /   %d%s",launcher_total,launcher_count>=MAX_DISCOVERED_NROS?"+":"");
    orbit_shell(u,7,launcher_plugins?"KaiHEN plugins":"Launcher",label);
    launcher_wanted=-1;
    launcher_button(u,124,94,190,"Search",5,false,105);
    launcher_button(u,326,94,190,"Refresh",1,false,104);
    launcher_button(u,545,94,210,"Settings",4,false,106);
    launcher_button(u,767,94,230,launcher_plugins?"Apps  ZR":"KaiHEN  ZR",14,false,107);
    ui_text(u,1050,107,orbit_launcher_layouts[g_settings.launcher_layout].name,16,ORBIT_M);
    LauncherApp*a=launcher_selected();
    if(!a){orbit_panel(u,124,159,1118,424,18,false);orbit_title(u,154,187,launcher_ready?(launcher_plugins?"No launchable KaiHEN NRO plugins":"No installed applications"):"Loading installed applications...",27,ORBIT_W);ui_text(u,154,229,launcher_ready?"Install homebrew from Store, then open Launcher.":"The library is indexing in the background.",19,ORBIT_M);}
    else if(g_settings.launcher_layout==0){
        int cols=g_settings.launcher_columns,pitch=1118/cols,w=pitch-10;
        int side=w-28;if(side>135)side=135;
#ifndef LAUNCHER_HOST_TEST
        os_config(&browse,7,0,((launcher_total+cols-1)/cols)*211,422,g_section_selected/cols,211);
        int row=(int)browse.pos/211,first=row*cols,shift=(int)browse.pos%211;
        ui_clip_set(u,124,149,1118,424);
        for(int j=0;j<cols*3&&first+j<launcher_total;j++)launcher_card(u,first+j,124+j%cols*pitch,149+j/cols*211-shift,w,201,side);
        ui_clip_clear(u);browse_scrollbar(u,false,1237,149,422);
#else
        int first=g_section_selected/(cols*2)*(cols*2);
        for(int j=0;j<cols*2&&first+j<launcher_total;j++)launcher_card(u,first+j,124+j%cols*pitch,149+j/cols*211,w,201,side);
#endif
    }else if(g_settings.launcher_layout==1||g_settings.launcher_layout==2){
        bool flow=g_settings.launcher_layout==2;
        int center=g_section_selected,shift=0;
#ifndef LAUNCHER_HOST_TEST
        os_config(&browse,7,g_settings.launcher_layout,launcher_total*218,218,g_section_selected,218);
        center=(int)(browse.pos+109)/218;shift=(int)browse.pos-center*218;
        ui_clip_set(u,124,149,1118,424);
#endif
        for(int d=-2;d<=2;d++){
            int pos=center+d;if(pos<0||pos>=launcher_total||!d)continue;
            int w=flow?(abs(d)==1?192:150):192,h=flow?(abs(d)==1?276:236):276;
            int x=683+d*218-w/2-shift,y=flow?192+abs(d)*25:211;
            launcher_card(u,pos,x,y,w,h,flow?w-28:164);
        }
        launcher_card(u,center,548-shift,166,270,342,236);
#ifndef LAUNCHER_HOST_TEST
        ui_clip_clear(u);browse_scrollbar(u,true,124,579,1118);
#endif
        if(flow){ui_fill_gradient(u,558,512,250,42,12,RGBA8(59,121,174,90),RGBA8(9,17,35,0));}
        snprintf(label,sizeof label,"%d / %d",g_section_selected+1,launcher_total);ui_text(u,635,554,label,18,ORBIT_M);
    }else if(g_settings.launcher_layout==4){
        int pitch=52,first=g_section_selected/8*8,shift=0;
#ifndef LAUNCHER_HOST_TEST
        os_config(&browse,7,4,launcher_total*pitch,416,g_section_selected,pitch);
        first=(int)browse.pos/pitch;shift=(int)browse.pos%pitch;ui_clip_set(u,124,149,1118,424);
#endif
        for(int j=0;j<9&&first+j<launcher_total;j++){
            int pos=first+j,index=launcher_visible[pos],y=149+j*pitch-shift;LauncherApp*b=&launcher_apps[index];
            orbit_panel(u,124,y,1110,49,10,pos==g_section_selected);
            launcher_icon(u,index,136,y+4,40);orbit_label(u,190,y+12,b->game.title,19,ORBIT_W,520);
            ui_text_truncated(u,750,y+15,b->game.version[0]?b->game.version:"Homebrew",15,ORBIT_M,210);
            if(b->update)orbit_icon(u,1119,y+13,16,ORBIT_B);
#ifndef LAUNCHER_HOST_TEST
            browse_row(124,y,1110,49,pos,124,149,1242,573);
#else
            touch_add(124,y,1110,49,TCH_SECTION_ROW,pos);
#endif
        }
#ifndef LAUNCHER_HOST_TEST
        ui_clip_clear(u);browse_scrollbar(u,false,1237,149,416);
#endif
    }else if(g_settings.launcher_layout==5){
        int cols=4,pitch=211,first=g_section_selected/cols/2*cols*2,shift=0;
#ifndef LAUNCHER_HOST_TEST
        os_config(&browse,7,5,((launcher_total+cols-1)/cols)*pitch,422,g_section_selected/cols,pitch);
        first=(int)browse.pos/pitch*cols;shift=(int)browse.pos%pitch;ui_clip_set(u,124,149,1118,424);
#endif
        int slots=cols*3;
#ifdef LAUNCHER_HOST_TEST
        slots=cols*2;
#endif
        for(int j=0;j<slots&&first+j<launcher_total;j++)launcher_card(u,first+j,124+j%cols*279,149+j/cols*pitch-shift,267,201,138);
#ifndef LAUNCHER_HOST_TEST
        ui_clip_clear(u);browse_scrollbar(u,false,1237,149,422);
#endif
    }else{
        int first=g_section_selected/7*7,shift=0,rows=7;
#ifndef LAUNCHER_HOST_TEST
        os_config(&browse,7,g_settings.launcher_layout,launcher_total*58,406,g_section_selected,58);
        first=(int)browse.pos/58;shift=(int)browse.pos%58;rows=8;
#endif
        orbit_panel(u,124,149,661,425,18,false);orbit_panel(u,801,149,441,425,18,false);
        #ifndef LAUNCHER_HOST_TEST
        ui_clip_set(u,136,157,637,406);
#endif
        for(int j=0;j<rows&&first+j<launcher_total;j++){
            int pos=first+j,index=launcher_visible[pos],y=157+j*58-shift;LauncherApp*b=&launcher_apps[index];
            if(pos==g_section_selected)orbit_panel(u,136,y,637,54,10,true);
            launcher_icon(u,index,146,y+6,42);orbit_label(u,203,y+9,b->game.title,19,ORBIT_W,430);
            if(b->update)ui_text(u,661,y+15,"Update",15,ORBIT_B);
#ifndef LAUNCHER_HOST_TEST
            browse_row(136,y,637,54,pos,136,157,773,563);
#else
            touch_add(136,y,637,54,TCH_SECTION_ROW,pos);
#endif
        }
#ifndef LAUNCHER_HOST_TEST
        ui_clip_clear(u);browse_scrollbar(u,false,777,157,406);
#endif
        launcher_icon(u,launcher_visible[g_section_selected],g_settings.launcher_layout==6?959:914,166,g_settings.launcher_layout==6?122:212);
        if(g_settings.launcher_layout==6)ui_text_truncated(u,825,310,a->game.path,15,ORBIT_M,393);
        orbit_label(u,825,397,a->game.title,25,ORBIT_W,393);
        ui_text_truncated(u,825,435,a->game.author,18,ORBIT_M,393);
        ui_text_truncated(u,825,468,a->game.version,18,ORBIT_B,393);
    }
    launcher_button(u,124,600,168,"Launch",14,a!=NULL,110);
    launcher_button(u,305,600,168,"Options",4,false,111);
    if(a&&a->update)launcher_button(u,488,600,163,"Update",16,false,112);
    
    if(launcher_menu||launcher_confirm){
#ifndef LAUNCHER_HOST_TEST
        ui_orbit_enter(launcher_confirm?124:123,g_settings.animations);
#endif
        touch_targets_clear();ui_rect(u,0,0,1280,720,RGBA8(0,0,0,150));orbit_panel(u,390,168,540,374,24,true);
        orbit_title(u,422,190,launcher_confirm?"Delete application?":"Launcher options",26,ORBIT_W);
        if(launcher_confirm&&a){
            orbit_label(u,422,245,a->game.title,22,ORBIT_W,474);
            if(launcher_package(a)){
                ui_text(u,422,288,"Remove this app using Store uninstall.",18,ORBIT_M);
                ui_text(u,422,318,"Its registered package files will be removed.",17,ORBIT_M);
            }else{
                ui_text(u,422,288,"Remove this exact installed NRO.",18,ORBIT_M);
                ui_text(u,422,318,"Other files stay unchanged.",17,ORBIT_M);
            }
            orbit_control(u,422,408,215,"Cancel",!launcher_yes,TCH_SECTION_ACTION,114);
            orbit_danger(u,659,408,215,"Delete",launcher_yes,TCH_SECTION_ACTION,115);
        }else{
            const char*options[]={"Search installed apps","Refresh installed apps","Update selected app","Delete selected app"};
            int glyph[]={5,1,16,18};
            for(int i=0;i<4;i++){int y=241+i*53;orbit_panel(u,412,y,496,46,10,i==launcher_choice);orbit_icon(u,428,y+10,glyph[i],i==3?RGBA8(250,102,112,255):ORBIT_B);orbit_label(u,468,y+11,options[i],19,i==3?RGBA8(250,102,112,255):ORBIT_W,420);touch_add(412,y,496,46,TCH_SECTION_ACTION,120+i);}
        }
    }
}
static void launcher_search(void){
    char query[128];if(prompt_text("Find installed app","Search by application name",launcher_query,query,sizeof query)){snprintf(launcher_query,sizeof launcher_query,"%s",query);g_section_selected=0;launcher_filter();}
    draw_shop(g_ui);
}
static void launcher_set_layout(int value){
    int old=g_settings.launcher_layout;g_settings.launcher_layout=value;
    char err[128];if(settings_save(SETTINGS_PATH,&g_settings,err,sizeof err)){g_settings.launcher_layout=old;set_status("Cannot save launcher layout.");}
}
static bool launcher_protected(const LauncherApp*a){
    if(!a)return true;
    const HbPackage*p=launcher_package(a);
    return is_protected_path(a->game.path)||is_self_nro_path(a->game.path)||(p&&(p->local_only||p->protected_entry));
}
static void launcher_delete(void){
    LauncherApp*a=launcher_selected();if(!a||launcher_protected(a)){set_status("This application is protected.");return;}
    /* Wait for the authoritative snapshot before uninstalling a cached item. */
#ifndef LAUNCHER_HOST_TEST
    if(launcher_seen_revision!=g_launcher_revision){set_status("Library verifying; retry shortly.");return;}
#endif
    char path[GAME_PATH];snprintf(path,sizeof path,"%s",a->game.path);
    GameEntry check;
    if(!games_read_nro(path,&check))set_status("App no longer available.");
    else {
        const HbPackage*p=launcher_package(a);
        if(p){
            char target[MAX_NRO_PATH],ver[64],hash[65],registered[MAX_NRO_PATH];
            bool known=read_state(p,ver,sizeof ver,hash,sizeof hash,registered,sizeof registered,NULL,NULL);
            if(!package_delete_target(p,target,sizeof target)||strcasecmp(target,path)||(known&&registered[0]&&access(registered,F_OK)==0&&strcasecmp(registered,path)))
                set_status("Uninstall path does not match the selected NRO. No files removed.");
            else {remove_package(p);launcher_drop_missing();launcher_refresh();}
        }else{
            if(store_busy()){set_status("Finish transfers before deleting.");return;}
#ifndef LAUNCHER_HOST_TEST
            draw_uninstall_progress(g_ui,a->game.title,0,1,path);
#endif
            if(unlink(path)&&errno!=ENOENT)set_status("Cannot delete application: %s",strerror(errno));
            else{invalidate_visible();launcher_drop_missing();launcher_refresh();set_status("Application removed.");}
            transfer_server_resume(g_transfer_server);
        }
    }
}
static void launcher_action(int action){
    LauncherApp*a=launcher_selected();
    if(action==105)launcher_search();
    else if(action==104){launcher_refresh();set_status("Refreshing installed applications in background.");}
    else if(action==110&&a){
        if(is_self_nro_path(a->game.path)){g_section_view=0;return;}
        if(!envHasNextLoad()){set_status("This launch environment does not support starting another NRO.");return;}
        /* Instant handoff: validate the NRO magic only (no ASET/NACP metadata
         * read) and skip launch effects/animation entirely, as requested. */
        unsigned char magic[4]={0};
        bool valid=false;
        FILE*f=fopen(a->game.path,"rb");
        if(f){valid=!fseek(f,16,SEEK_SET)&&fread(magic,1,4,f)==4&&(!memcmp(magic,"NRO0",4)||!memcmp(magic,"OUN0",4));fclose(f);}
        if(!valid){set_status("App no longer available.");launcher_refresh();return;}
        if(store_busy()){set_status("Finish active transfers before launching.");return;}
        char args[GAME_PATH+4];snprintf(args,sizeof args,"\"%s\"",a->game.path);
        if(R_SUCCEEDED(envSetNextLoad(a->game.path,args)))g_quit=true;
        else{transfer_server_resume(g_transfer_server);set_status("Application launch rejected.");
#ifndef LAUNCHER_HOST_TEST
            local_report(REPORT_NRO_HANDOFF,-1);
#endif
        }
    }else if(action==111){launcher_menu=true;launcher_choice=0;}
    else if(action==112&&a){const HbPackage*p=launcher_package(a);if(p&&a->update){install_package(p,g_pad,NULL);launcher_refresh();}else set_status("No verified Store update for this application.");}
    else if(action==113&&a){if(launcher_protected(a))set_status("This application is protected.");else{launcher_confirm=true;launcher_yes=false;}}
}
static void launcher_input(const TouchRegion*r,u64 down,u64 nav,bool accept,bool exit){
    int action=r&&r->kind==TCH_SECTION_ACTION?r->index:-1;
    bool a=accept||(down&HidNpadButton_A),b=exit||(down&HidNpadButton_B);
    if(launcher_confirm){
        if(nav&(HidNpadButton_Left|HidNpadButton_Right))launcher_yes=!launcher_yes;
        if(action==115||(a&&launcher_yes)){launcher_confirm=false;launcher_delete();}
        else if(action==114||a||b)launcher_confirm=false;
    }else if(launcher_menu){
        if(b||down&(HidNpadButton_X|HidNpadButton_Y))launcher_menu=false;
        else if(nav&HidNpadButton_Down)launcher_choice=(launcher_choice+1)%4;
        else if(nav&HidNpadButton_Up)launcher_choice=(launcher_choice+3)%4;
        else if(a||(action>=120&&action<=123)){
            int choice=action>=120?action-120:launcher_choice;launcher_menu=false;
            if(choice==0){launcher_search();return;}
            if(choice==1)launcher_action(104);
            else if(choice==2)launcher_action(112);
            else if(choice==3)launcher_action(113);
        }
    }else if(b){if(launcher_plugins){launcher_plugins=false;g_section_selected=0;launcher_filter();}else g_section_view=0;draw_shop(g_ui);return;}
    else if(action>=100&&action<=113)launcher_action(action);
    else if(r&&r->kind==TCH_SECTION_ROW){if(r->index>=0&&r->index<launcher_total)g_section_selected=r->index;}
    else if(down&HidNpadButton_X)launcher_action(111);
    else if(down&HidNpadButton_Y){ui_orbit_layout_changed();launcher_set_layout((g_settings.launcher_layout+1)%LAUNCHER_LAYOUT_COUNT);set_status("Layout: %s",orbit_launcher_layouts[g_settings.launcher_layout].name);}
    else if(a)launcher_action(110);
    else if(launcher_total){
        int step=g_settings.launcher_layout==0?g_settings.launcher_columns:g_settings.launcher_layout==5?4:1;
        if(nav&HidNpadButton_Left)g_section_selected--;
        else if(nav&HidNpadButton_Right)g_section_selected++;
        else if(nav&HidNpadButton_Up)g_section_selected-=step;
        else if(nav&HidNpadButton_Down)g_section_selected+=step;
        else return;
        if(g_section_selected<0)g_section_selected=0;
        if(g_section_selected>=launcher_total)g_section_selected=launcher_total-1;
    }else return;
    draw_shop(g_ui);
}
