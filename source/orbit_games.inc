/* Orbit Games: local library and bundled engine. No background game work. */
#include "orbit_engine.inc"
static GameLibrary game_library;
static int game_page=-1;
static bool game_scan_ok,game_confirm;
static bool game_confirm_yes,game_options_open;
static int game_options_row;
static void game_key_receive(void){
 char key[33];if(transfer_server_take_cover_key(g_transfer_server,key)){memcpy(game_art_key,key,sizeof key);memset(key,0,sizeof key);}
}
static void game_key_edit(void){
 char key[33]={0};if(prompt_text("SteamGridDB API key","Paste 32 hex characters; empty clears. Session only.","",key,sizeof key)){
  if(!key[0]||game_cover_key_valid(key)){memcpy(game_art_key,key,sizeof key);set_status(key[0]?"Artwork key set for this session":"Artwork key cleared");}
  else set_status("Invalid SteamGridDB API key");
 }memset(key,0,sizeof key);
}
static u32 *game_cover[5];
static int game_w[5],game_h[5];
static void game_covers_clear(void){for(int i=0;i<5;i++){free(game_cover[i]);game_cover[i]=NULL;game_w[i]=game_h[i]=0;}game_page=-1;}
static void game_refresh(void){game_options_open=false;game_covers_clear();game_scan_ok=games_scan(&game_library,g_settings.games_folder)==0;g_section_selected=0;}
static void game_covers(int first){
 if(game_page==first)return;
 game_covers_clear();game_page=first;
 for(int i=0;i<5&&first+i<(int)game_library.count;i++){
   GameEntry *g=&game_library.entries[first+i];u32 *raw=NULL;int w=0,h=0;
   int rc=g->cover[0]?ui_load_image(g->cover,&raw,&w,&h):-1;
   if(rc&&g->art_size){size_t bytes=0;unsigned char*art=games_embedded_art(g,&bytes);if(art){rc=ui_load_image_memory(art,bytes,&raw,&w,&h);free(art);}}
   if(!rc){
     /* Preserve aspect ratio. Area-average downsampling avoids the jagged
        nearest-neighbour thumbnails; decode only the five visible covers. */
     float ratio=fminf(198.0f/w,293.0f/h);int tw=(int)(w*ratio),th=(int)(h*ratio);if(tw<1)tw=1;if(th<1)th=1;
     u32 *s=malloc((size_t)tw*th*4);
     if(s){for(int y=0;y<th;y++)for(int x=0;x<tw;x++){
        int x0=x*w/tw,x1=(x+1)*w/tw,y0=y*h/th,y1=(y+1)*h/th;
        if(x1<=x0)x1=x0+1;if(y1<=y0)y1=y0+1;
        uint64_t r=0,gc=0,b=0,a=0,n=0;
        for(int yy=y0;yy<y1;yy++)for(int xx=x0;xx<x1;xx++){u32 c=raw[yy*w+xx];r+=c&255;gc+=(c>>8)&255;b+=(c>>16)&255;a+=c>>24;n++;}
        s[y*tw+x]=RGBA8(r/n,gc/n,b/n,a/n);
     }game_cover[i]=s;game_w[i]=tw;game_h[i]=th;}free(raw);
   }
 }
}
static const char* game_type(const GameEntry*g){
 int platform=games_platform(g);
 return g->type==1?"Homebrew NRO":platform==2?"Switch 2":platform==1?"Switch 1":"Platform unknown";
}
static void game_draw(Ui*u){
 game_key_receive();
 char subtitle[80];snprintf(subtitle,sizeof subtitle,"Local library   /   %zu games%s",game_library.count,game_library.truncated?"+":"");
 orbit_shell(u,6,"Games",subtitle);
 orbit_control(u,124,91,150,"Refresh",false,TCH_SECTION_ACTION,60);
 orbit_control(u,287,91,175,"Library folder",false,TCH_SECTION_ACTION,61);
 orbit_control(u,475,91,200,"Find cover",false,TCH_SECTION_ACTION,65);
 orbit_control(u,688,91,200,"Sync missing  ZR",false,TCH_SECTION_ACTION,66);
 if(game_library.count)orbit_control(u,901,91,220,"Game options  Y",false,TCH_SECTION_ACTION,67);
 if(!game_library.count){
   orbit_panel(u,124,153,1118,388,18,false);
   orbit_title(u,160,192,game_scan_ok?"No games in this folder":"Select a readable game folder",27,ORBIT_W);
   ui_text_truncated(u,160,240,g_settings.games_folder,20,ORBIT_M,1000);
   ui_text(u,160,290,"NRO, NUP, NSP, XCI, NSZ",19,ORBIT_B);
   ui_text(u,160,330,"Place an optional JPG or PNG with the same filename beside a game.",18,ORBIT_M);
 }else{
   int first=g_section_selected/5*5;game_covers(first);
   for(int i=0;i<5&&first+i<(int)game_library.count;i++){
     GameEntry*g=&game_library.entries[first+i];int x=124+i*225;bool focus=first+i==g_section_selected;
     orbit_panel(u,x,153,214,386,16,focus);
     if(game_cover[i]){
       /* Preserve physical cover proportions, including square embedded icons. */
       int iw=game_w[i],ih=game_h[i];
       ui_image_rounded(u,x+8+(198-iw)/2,161+(293-ih)/2,iw,ih,12,game_cover[i],game_w[i],game_h[i]);
     }
     else{ui_fill_gradient(u,x+8,161,198,293,12,RGBA8(36,65,112,255),RGBA8(10,23,48,255));orbit_icon(u,x+94,290,12,ORBIT_B);}
     orbit_label(u,x+12,469,g->title,20,ORBIT_W,190);
     char game_meta[100];snprintf(game_meta,sizeof game_meta,"%s%s",game_type(g),g->role==GAME_UPDATE?" / Update only":g->role==GAME_DLC?" / DLC only":g->addon_count?" / Add-ons":"");
     ui_text_truncated(u,x+12,501,game_meta,16,ORBIT_B,190);
     touch_add(x,153,214,386,TCH_SECTION_ROW,first+i);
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
   GameEntry*g=&game_library.entries[g_section_selected];engine_options_load(g->path);
   touch_targets_clear();orbit_panel(u,537,143,705,480,20,false);
   orbit_title(u,562,160,"Game options",26,ORBIT_W);
   orbit_label(u,562,192,g->title,17,ORBIT_M,650);
   const char*names[]={"Automatic","Direct / Switch 2","Direct / Switch 1","LayeredFS","Find cover","Edit cover search title","Language","Loader memory","Graphics memory","Attach detected add-ons","Close"};
   const int glyph[]={12,14,14,9,21,5,4,4,4,2,11};
   for(int i=0;i<11;i++){int col=i>=6,y=224+(i-(col?6:0))*62,x=555+col*339;
     bool focus=i==game_options_row;orbit_panel(u,x,y,324,52,10,focus);
     orbit_icon(u,x+11,y+14,glyph[i],ORBIT_B);
     orbit_label(u,x+44,y+15,names[i],17,ORBIT_W,272);
     if(i<4&&(unsigned)i==game_engine_options.mode)orbit_icon(u,x+290,y+14,10,ORBIT_G);
     touch_add(x,y,324,52,TCH_SECTION_ACTION,70+i);
   }
   char info[112];snprintf(info,sizeof info,"Language %s  /  Loader %u MB  /  GPU %u MB",game_engine_options.language[0]?game_engine_options.language:"System",game_engine_options.loader_mb,game_engine_options.gpu_mb);
   ui_text_truncated(u,562,601,info,14,ORBIT_M,650);
 }
 if(game_confirm){touch_targets_clear();orbit_panel(u,375,235,550,220,18,true);orbit_title(u,405,262,"Start selected game?",27,ORBIT_W);ui_text(u,405,305,"Active transfers must finish first.",19,ORBIT_M);
 orbit_control(u,415,375,203,"Cancel",!game_confirm_yes,TCH_SECTION_ACTION,63);orbit_control(u,637,375,203,"Continue",game_confirm_yes,TCH_SECTION_ACTION,64);}
}
static void game_folder_edit(void){
 char b[512];if(prompt_text("Games folder","Enter an SD path, for example sdmc:/games",g_settings.games_folder,b,sizeof b)){
   struct stat st;if(strncmp(b,"sdmc:/",6)||!b[6]||!games_path_valid(b)||stat(b,&st)||!S_ISDIR(st.st_mode)){set_status("Invalid games folder");return;}
   char old[512];strcpy(old,g_settings.games_folder);strcpy(g_settings.games_folder,b);char err[128];
   if(settings_save(SETTINGS_PATH,&g_settings,err,sizeof err)){strcpy(g_settings.games_folder,old);set_status("Games folder not saved");}else game_refresh();
 }
}
static bool game_nro_valid(const char *p){unsigned char magic[4];FILE*f=fopen(p,"rb");if(!f)return false;bool ok=!fseek(f,16,SEEK_SET)&&fread(magic,1,4,f)==4&&(!memcmp(magic,"NRO0",4)||!memcmp(magic,"OUN0",4));fclose(f);return ok;}
static void game_launch(void){
 if(!game_library.count)return;
 GameEntry*g=&game_library.entries[g_section_selected];const char*p=g->path;
 if(g->role){set_status("Update or DLC is not a standalone game");return;}
 if(g->type!=1){
  if(!engine_available()){set_status("Internal engine not packaged");return;}
  if(engine_needs_recovery()||access(ORBIT_ENGINE_STATE,F_OK)==0||access(ORBIT_ENGINE_FOREIGN,F_OK)==0||access(ORBIT_ENGINE_FOREIGN2,F_OK)==0){set_status("Restore previous LayeredFS session first");return;}
  if(store_busy()){set_status("Stop active transfers before launching");return;}
  engine_options_load(p);if(!engine_handoff(&game_engine_options)){transfer_server_resume(g_transfer_server);set_status("Internal engine handoff failed");}return;
 }
 if(!game_nro_valid(p)){set_status("Invalid NRO");return;}
 if(store_busy()){set_status("Stop active transfers before launching");return;}
 char args[GAME_PATH+4];snprintf(args,sizeof args,"\"%s\"",p);
 if(R_SUCCEEDED(envSetNextLoad(p,args)))g_quit=true;
 else{transfer_server_resume(g_transfer_server);set_status("hbmenu rejected launch");}
}
static void game_find_cover(void){
 if(!game_library.count)return;
 game_key_receive();
 if(store_busy()){set_status("Wait for transfers to finish before fetching artwork");return;}
 GameEntry*g=&game_library.entries[g_section_selected];char err[128]={0},path[GAME_PATH];
 set_status("Looking up cover...");draw_shop(g_ui);
 bool box=game_cover_box_fetch(g,g_settings.games_folder,path,sizeof path,err,sizeof err)==0;
 if(box||(game_art_key[0]&&!game_cover_fetch(g,g_settings.games_folder,game_art_key,path,sizeof path,err,sizeof err))){
  snprintf(g->cover,sizeof g->cover,"%s",path);game_covers_clear();set_status(box?"Box-front art saved (LaunchBox)":"Community art saved (SteamGridDB)");
 }else set_status("Artwork: %s",err[0]?err:"Download failed");
 transfer_server_resume(g_transfer_server);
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
     snprintf(g->cover,sizeof g->cover,"%s",path);saved++;
   }
 }
 game_covers_clear();transfer_server_resume(g_transfer_server);
 set_status("Artwork sync: %u saved, %u checked",saved,tried);
}
static void game_option_apply(int i){
 if(!game_library.count)return;
 GameEntry*g=&game_library.entries[g_section_selected];engine_options_load(g->path);
 EngineRequest old=game_engine_options,*r=&game_engine_options;
 if(i<4&&i>=0){
  r->mode=i;
  if(i!=ENGINE_LAYERED){r->update[0]=0;memset(r->dlc,0,sizeof r->dlc);}
 }else if(i==4){game_options_open=false;game_find_cover();return;}
 else if(i==5){char title[256];if(prompt_text("Cover search title","Enter the game name without technical tags",g->title,title,sizeof title)&&title[0]){GameEntry copy=*g;snprintf(g->title,sizeof g->title,"%s",title);game_options_open=false;game_find_cover();if(!g->cover[0])snprintf(g->title,sizeof g->title,"%s",copy.title);}return;}
 else if(i==6){const char*lang[]={"","en-US","en-GB","nl","de","fr","es","ja"};unsigned a=0;for(unsigned k=0;k<sizeof lang/sizeof lang[0];k++)if(!strcmp(r->language,lang[k]))a=k;snprintf(r->language,sizeof r->language,"%s",lang[(a+1)%(sizeof lang/sizeof lang[0])]);}
 else if(i==7){unsigned val[]={0,128,256,512,1024,2048},a=0;for(unsigned k=0;k<6;k++)if(r->loader_mb==val[k])a=k;r->loader_mb=val[(a+1)%6];}
 else if(i==8){unsigned val[]={0,32,64,128,256,512},a=0;for(unsigned k=0;k<6;k++)if(r->gpu_mb==val[k])a=k;r->gpu_mb=val[(a+1)%6];}
 else if(i==9){
  if(r->mode!=ENGINE_LAYERED){set_status("Separate add-ons require LayeredFS in this engine; Direct requires prepared content");return;}
  if(g->type==2){set_status("Separate add-ons are not supported for NUP");return;}
  if(!g->addon_count){set_status("No matching add-on files detected");return;}
  snprintf(r->update,sizeof r->update,"%s",g->update);
  memcpy(r->dlc,g->dlc,sizeof r->dlc);
 }else {game_options_open=false;return;}
 if(!engine_request_valid(r)||!engine_options_save()){game_engine_options=old;set_status("Could not save game options");}
 else set_status("Game options saved: %s",engine_mode_label(r->mode));
}
static void game_input(const TouchRegion*r,u64 down,u64 nav,bool accept,bool exit){
 int action=r&&r->kind==TCH_SECTION_ACTION?r->index:-1;
 if(game_options_open){
   if((down&(HidNpadButton_B|HidNpadButton_Y))||exit)game_options_open=false;
   else if(action>=70&&action<=80){game_options_row=action-70;game_option_apply(game_options_row);}
   else if((down&HidNpadButton_A)||accept)game_option_apply(game_options_row);
   else if(nav&HidNpadButton_Down)game_options_row=(game_options_row+1)%11;
   else if(nav&HidNpadButton_Up)game_options_row=(game_options_row+10)%11;
   else if(nav&HidNpadButton_Right){if(game_options_row<5)game_options_row+=6;}
   else if(nav&HidNpadButton_Left){if(game_options_row>=6)game_options_row-=6;}
   draw_shop(g_ui);return;
 }
 if(game_confirm){if(nav&(HidNpadButton_Left|HidNpadButton_Right))game_confirm_yes=!game_confirm_yes;
   if((down&HidNpadButton_B)||exit||action==63)game_confirm=false;
   else if((down&HidNpadButton_A)||accept||action==64){bool yes=action==64||game_confirm_yes;game_confirm=false;if(yes)game_launch();}
   draw_shop(g_ui);return;}
 if((down&HidNpadButton_B)||exit){game_covers_clear();g_section_view=0;draw_shop(g_ui);return;}
 if(action==60||(down&HidNpadButton_X)){game_refresh();}
 else if(action==61||(down&HidNpadButton_Minus)){game_folder_edit();}
 else if(action==66||(down&HidNpadButton_ZR)){game_sync_missing();}
 else if(action==65){game_find_cover();}
 else if(game_library.count&&(action==67||(down&HidNpadButton_Y))){game_options_open=true;game_options_row=0;}
 else if(r&&r->kind==TCH_SECTION_ROW){if(r->index>=0&&r->index<(int)game_library.count)g_section_selected=r->index;}
 else if(game_library.count&&(action==62||(down&HidNpadButton_A)||accept)){if(game_library.entries[g_section_selected].role)set_status("Add-on only; choose a base game");else{game_confirm=true;game_confirm_yes=false;}}
 else if(game_library.count){int change=(nav&HidNpadButton_Right)?1:(nav&HidNpadButton_Left)?-1:(nav&HidNpadButton_Down)?5:(nav&HidNpadButton_Up)?-5:0;if(!change)return;g_section_selected+=change;if(g_section_selected<0)g_section_selected=0;if(g_section_selected>=(int)game_library.count)g_section_selected=game_library.count-1;}
 else return;
 draw_shop(g_ui);
}
