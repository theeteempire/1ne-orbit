/* Orbit Games: local library and bundled engine. No background game work. */
#include "orbit_engine.inc"
static GameLibrary game_library;
static int game_page=-1;
static bool game_scan_ok,game_confirm;
static bool game_confirm_yes;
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
static void game_refresh(void){game_covers_clear();game_scan_ok=games_scan(&game_library,g_settings.games_folder)==0;g_section_selected=0;}
static void game_covers(int first){
 if(game_page==first)return;
 game_covers_clear();game_page=first;
 for(int i=0;i<5&&first+i<(int)game_library.count;i++){
   GameEntry *g=&game_library.entries[first+i];u32 *raw=NULL;int w=0,h=0;
   int rc=g->cover[0]?ui_load_image(g->cover,&raw,&w,&h):-1;
   if(rc&&g->art_size){size_t bytes=0;unsigned char*art=games_embedded_art(g,&bytes);if(art){rc=ui_load_image_memory(art,bytes,&raw,&w,&h);free(art);}}
   if(!rc){
     float ratio=fminf(1.0f,fminf(200.0f/w,270.0f/h));int tw=(int)(w*ratio),th=(int)(h*ratio);if(tw<1)tw=1;if(th<1)th=1;u32 *s=malloc((size_t)tw*th*4);
     if(s){for(int y=0;y<th;y++)for(int x=0;x<tw;x++)s[y*tw+x]=raw[(y*h/th)*w+x*w/tw];game_cover[i]=s;game_w[i]=tw;game_h[i]=th;}free(raw);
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
 orbit_control(u,475,91,200,"Find cover  Y",false,TCH_SECTION_ACTION,65);
 orbit_control(u,688,91,200,"Sync missing  ZR",false,TCH_SECTION_ACTION,66);
 if(game_library.count)orbit_control(u,901,91,220,"Game options  R",false,TCH_SECTION_ACTION,67);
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
       float scale=fminf(198.0f/game_w[i],293.0f/game_h[i]);
       int iw=(int)(game_w[i]*scale),ih=(int)(game_h[i]*scale);
       ui_image_rounded(u,x+8+(198-iw)/2,161+(293-ih)/2,iw,ih,12,game_cover[i],game_w[i],game_h[i]);
     }
     else{ui_fill_gradient(u,x+8,161,198,293,12,RGBA8(36,65,112,255),RGBA8(10,23,48,255));orbit_icon(u,x+94,290,12,ORBIT_B);}
     orbit_label(u,x+12,469,g->title,20,ORBIT_W,190);
     ui_text_truncated(u,x+12,501,game_type(g),16,ORBIT_B,190);
     touch_add(x,153,214,386,TCH_SECTION_ROW,first+i);
   }
   GameEntry*g=&game_library.entries[g_section_selected];
   orbit_panel(u,124,553,1118,85,16,false);
   orbit_label(u,148,570,g->title,24,ORBIT_W,710);
   engine_options_load(g->path);
   ui_text(u,148,606,g->type==1?"Local homebrew":engine_available()?engine_mode_label(game_engine_options.mode):"Engine not packaged",17,ORBIT_M);
   orbit_control(u,1010,574,206,"Play",true,TCH_SECTION_ACTION,62);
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
static void game_input(const TouchRegion*r,u64 down,u64 nav,bool accept,bool exit){
 int action=r&&r->kind==TCH_SECTION_ACTION?r->index:-1;
 if(game_confirm){if(nav&(HidNpadButton_Left|HidNpadButton_Right))game_confirm_yes=!game_confirm_yes;
   if((down&HidNpadButton_B)||exit||action==63)game_confirm=false;
   else if((down&HidNpadButton_A)||accept||action==64){bool yes=action==64||game_confirm_yes;game_confirm=false;if(yes)game_launch();}
   draw_shop(g_ui);return;}
 if((down&HidNpadButton_B)||exit){game_covers_clear();g_section_view=0;draw_shop(g_ui);return;}
 if(action==60||(down&HidNpadButton_X)){game_refresh();}
 else if(action==61||(down&HidNpadButton_Minus)){game_folder_edit();}
 else if(action==66||(down&HidNpadButton_ZR)){game_sync_missing();}
 else if(action==65||(down&HidNpadButton_Y)){game_find_cover();}
 else if(game_library.count&&(action==67||(down&HidNpadButton_R))){engine_options_edit(game_library.entries[g_section_selected].path);}
 else if(r&&r->kind==TCH_SECTION_ROW){if(r->index>=0&&r->index<(int)game_library.count)g_section_selected=r->index;}
 else if(game_library.count&&(action==62||(down&HidNpadButton_A)||accept)){game_confirm=true;game_confirm_yes=false;}
 else if(game_library.count){int change=(nav&HidNpadButton_Right)?1:(nav&HidNpadButton_Left)?-1:(nav&HidNpadButton_Down)?5:(nav&HidNpadButton_Up)?-5:0;if(!change)return;g_section_selected+=change;if(g_section_selected<0)g_section_selected=0;if(g_section_selected>=(int)game_library.count)g_section_selected=game_library.count-1;}
 else return;
 draw_shop(g_ui);
}
