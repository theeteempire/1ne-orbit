/* Native 1280x720 touch surfaces. Icons use a shared 32 px coordinate system. */
#define DS_BG COLOR_BACKGROUND
#define DS_TILE COLOR_PANEL
#define DS_HI COLOR_CARD_HOVER
#define DS_WHITE RGBA8(241,246,254,255)
#define DS_DIM COLOR_MUTED
#define DS_BLUE COLOR_ACCENT
#define DS_GOLD RGBA8(255,199,61,255)
#define DS_GREEN RGBA8(74,219,147,255)
static void ds_right(Ui* u,int x,int y,const char* s,int sz,u32 c){
    ui_text(u,x-ui_text_width(u,s,sz),y,s,sz,c);
}
static bool ds_advanced,ds_theme_picker;
static int ds_theme_focus;
static void ds_draw_themes(Ui* u){
    ui_begin(u);touch_targets_clear();ui_clear(u,DS_BG);
    ui_text(u,40,25,"<  Appearance",32,DS_WHITE);
    ui_text(u,42,73,"Select a theme to preview and apply it immediately.",18,DS_DIM);
    touch_add(24,7,310,55,TCH_SETTING_BACK,0);
    for(int i=0;i<BUTTON_THEME_COUNT;i++){
        int x=36+(i%5)*244,y=118+(i/5)*236;
        const UiThemePreset* p=&kUiThemes[theme_palette(i)];
        const ButtonTheme* b=&kButtonThemes[i];
        ui_rect_rounded(u,x,y,230,218,14,p->bg);
        ui_rect_rounded_outline(u,x,y,230,218,14,i==ds_theme_focus?3:1,i==ds_theme_focus?DS_BLUE:p->outline);
        ui_rect_rounded(u,x+12,y+12,206,132,9,p->panel);
        ui_rect_rounded(u,x+20,y+20,46,116,7,p->bg_alt);
        ui_rect_rounded(u,x+26,y+30,33,12,4,p->accent);
        for(int j=0;j<3;j++)ui_rect_rounded(u,x+26,y+52+j*22,33,6,3,p->muted);
        for(int j=0;j<4;j++){
            int cx=x+74+(j%2)*68,cy=y+24+(j/2)*56;
            ui_rect_rounded(u,cx,cy,62,50,6,p->card);
            ui_rect_rounded(u,cx+7,cy+7,24,23,5,p->accent_dim);
            ui_rect_rounded(u,cx+7,cy+35,48,8,4,b->colors[j%b->count]);
        }
        for(int j=0;j<b->count;j++)ui_rect_rounded(u,x+16+j*35,y+153,28,12,4,b->colors[j]);
        ui_text_truncated(u,x+16,y+174,b->name,18,DS_WHITE,198);
        if(i==g_settings.button_theme)ui_text(u,x+16,y+195,"Applied",13,DS_GREEN);
        touch_add(x,y,230,218,TCH_SETTING,100+i);
    }
    ui_text_truncated(u,42,604,g_status,16,DS_DIM,1180);
    ui_rect_rounded(u,36,659,1208,46,10,DS_TILE);
    ui_text(u,54,672,"B  Back     D-pad  Browse     A  Apply     Touch  Apply",17,DS_WHITE);
    touch_add(36,659,190,46,TCH_SETTING_BACK,0);
    ui_end(u);
}
static void draw_settings(Ui* u){
    if(!u)return;
    if(ds_theme_picker){ds_draw_themes(u);return;}
    const char* names[]={"Wi-Fi Transfer","Password protection","USB Auto Connect","Turbo Transfer","Appearance","Storage","Updates","Performance"};
    const char* subs[]={"Port 7777   /   Auto start","Optional pairing for LAN access","Start USB on launch","Large files   /   USB controls","Choose a theme / visual previews","SD card, cache and downloads","Catalog and application updates","Diagnostics and transfer counters"};
    int icons[]={2,8,7,3,6,1,13,4};
    const char* advanced[]={"Default install path","Download proxy","Button theme","Ignore SHA-256 mismatch","Animations","Clear catalog cache","Check for updates","Wi-Fi service"};
    const char* info[]={g_settings.default_install_path,g_settings.download_proxy[0]?g_settings.download_proxy:"Direct",button_theme_name(g_settings.button_theme),"Dangerous if enabled","Interface motion","Refresh downloaded manifests",APP_VERSION,"Start or stop port 7777"};
    bool states[]={g_settings.wifi_auto,!ds_guest,g_settings.usb_auto,g_settings.ignore_sha,g_settings.animations,false,false,g_transfer_server!=NULL};
    ui_begin(u);touch_targets_clear();ui_clear(u,DS_BG);
    ds_icon(u,42,20,6,DS_BLUE);ui_text(u,88,17,ds_advanced?"Advanced settings":"Settings",32,DS_WHITE);
    ds_right(u,1230,24,"v" APP_VERSION,18,DS_DIM);
    glass6(u,32,87,334,535,24,DS_HI,DS_TILE);
    ui_text(u,56,112,"Update center",25,DS_WHITE);
    ribbon6(u,54,177,280,g_setting_row,DS_BLUE);
    ui_text(u,56,233,"AllNROStore  " APP_VERSION,20,DS_WHITE);
    char summary[96];snprintf(summary,sizeof summary,"%d catalog entries",g_manifest.count);
    ui_text(u,56,268,summary,16,DS_DIM);
    const char* actions[]={"Check store version","Refresh catalog","View app updates"};
    for(int j=0;j<3;j++){
        int y=321+j*76;
        draw_pill(u,53,y,292,56,j?DS_HI:DS_BLUE,j?DS_TILE:DS_BLUE,actions[j],17,j?DS_WHITE:pill_text_color(DS_BLUE,DS_BLUE));
        touch_add(53,y,292,56,TCH_SETTING,j?9+j:6);
    }
    ui_text(u,56,567,catalog_sync_active()?"Sync in progress":"Stable releases",16,DS_DIM);
    for(int i=0;i<8;i++){
        int x=389,y=83+i*68;
        bool active=g_setting_row==i;
        glass6(u,x,y,857,62,14,active?COLOR_ACCENT_DIM:DS_TILE,active?DS_HI:DS_BG);
        if(active)ui_rect_rounded_outline(u,x,y,857,62,14,2,DS_BLUE);
        ds_icon(u,x+16,y+14,ds_advanced?17:icons[i],i==3?DS_GOLD:DS_BLUE);
        ui_text_truncated(u,x+66,y+8,ds_advanced?advanced[i]:names[i],19,DS_WHITE,675);
        const char* note=ds_advanced?info[i]:subs[i];
        if(!ds_advanced&&i==1&&ds_guest)note="Off / Anyone on your trusted subnet can manage files";
        ui_text_truncated(u,x+66,y+34,note,15,DS_DIM,680);
        if(ds_advanced?(i==3||i==4||i==7):i<3){
            glass6(u,x+770,y+14,64,34,17,states[i]?DS_GREEN:DS_HI,states[i]?RGBA8(17,145,98,255):DS_TILE);
            ui_circle(u,x+(states[i]?817:787),y+31,13,DS_WHITE);
        }else ui_text(u,x+803,y+14,">",24,DS_BLUE);
        touch_add(x,y,857,62,TCH_SETTING,i);
    }
    ui_text_truncated(u,42,642,g_status,15,DS_DIM,1170);
    const char* footer[]={"B   Back","ZR   Repositories",ds_advanced?"X   Connections":"X   Advanced settings","Wi-Fi controls"};
    for(int i=0;i<4;i++){
        int x=32+i*306;
        button6(u,x,669,294,43,DS_HI,DS_TILE);ui_text(u,x+20,679,footer[i],17,DS_WHITE);
        touch_add(x,669,294,43,i==0?TCH_SETTING_BACK:i==1?TCH_SETTING_REPOS:TCH_SETTING,i+6);
    }
    ui_end(u);
}
