/* Orbit preferences. Rail and page controls use the same hit regions as the controller. */
 #include "orbit_layouts.h"
static bool ds_theme_picker,ds_launcher_picker,ds_inside;
static int ds_launcher_focus;
static int ds_theme_focus,ds_section;
static const char*orbit_layouts[]={"Compact","Details","Grid","Split"};
static const char*ds_titles[]={"Appearance","Connections","Storage","Updates","Advanced","Library","Games","Launcher"};
static const char*ds_labels[][5]={
    {"Display mode","Interface motion","Show app details","Grid density","File layout"},
    {"Start Wi-Fi automatically","Require pairing code","Start USB automatically","Wi-Fi transfers","USB transfers"},
    {"File manager","Default install folder","File layout","Clear catalog cache","Install queue"},
    {"Check AllNROStore","Application updates","Refresh catalog","Repositories","Download icons"},
    {"Diagnostics","Connection log","Download proxy","Ignore SHA mismatch","Local error reports"},
    {"Featured ranking","Library layout","Installed apps","Favorites","Browse all apps"},
    {"Enable Games","Library folder","Open Games","Launch engine","Artwork API key"},
    {"Launcher layout","Startup tab","Grid density","Enable Launcher","Open Launcher"}
};
static void orbit_layout(int mode){
    int old=g_settings.file_layout;
    g_settings.file_layout=mode;
    char err[128]={0};
    if(settings_save(SETTINGS_PATH,&g_settings,err,sizeof err)){
        g_settings.file_layout=old;set_status("Layout not saved: %s",err);
    }
}
static const unsigned char ds_theme_ids[]={0,12,3,1,4,6,2,5,7,8,9,10,11,13,14};
static int ds_theme_slot(int id){
    for(int i=0;i<BUTTON_THEME_COUNT;i++)if(ds_theme_ids[i]==id)return i;
    return 0;
}
static void ds_draw_themes(Ui*u){
    orbit_shell(u,4,"Settings","Appearance   /   Color theme");
    ui_orbit_enter(128,g_settings.animations);
    touch_add(124,48,380,42,TCH_SETTING_BACK,0);
    int first=ds_theme_focus/6*6;
    for(int i=first;i<first+6&&i<BUTTON_THEME_COUNT;i++){
        int j=i-first,x=124+j%3*378,y=108+j/3*270;
        int id=ds_theme_ids[i];
        const UiThemePreset*p=&kUiThemes[theme_palette(id)];
        orbit_panel(u,x,y,362,247,18,i==ds_theme_focus);
        ui_fill_gradient(u,x+16,y+16,330,160,14,p->accent,p->bg);
        ui_rect_rounded(u,x+34,y+33,293,124,11,RGBA8(6,15,32,205));
        for(int k=0;k<6;k++){
            int xx=x+48+k%3*90,yy=y+49+k/3*49;
            ui_rect_rounded(u,xx,yy,82,42,7,p->card_hover);
            ui_rect_rounded(u,xx+8,yy+11,20,20,6,p->accent);
            ui_rect(u,xx+37,yy+14,35,3,ORBIT_W);
            ui_rect(u,xx+37,yy+24,24,3,ORBIT_M);
        }
        ui_text_truncated(u,x+22,y+196,button_theme_name(id),23,ORBIT_W,288);
        if(id==g_settings.button_theme)orbit_icon(u,x+309,y+196,10,ORBIT_G);
        touch_add(x,y,362,247,TCH_SETTING,100+id);
    }
    orbit_control(u,507,663,96,"Prev",false,TCH_SETTING,90);
    orbit_control(u,616,663,96,"Next",false,TCH_SETTING,91);
}
/* These are lightweight schematic layout previews; no layout is instantiated
   or decoded in this screen. Selecting one persists only the preference. */
static void ds_draw_launcher_layouts(Ui*u){
    orbit_shell(u,4,"Settings","Launcher   /   Layout");
    ui_orbit_enter(129,g_settings.animations);
    touch_add(124,48,380,42,TCH_SETTING_BACK,0);
    int first=ds_launcher_focus/4*4;
    for(int i=first;i<first+4&&i<LAUNCHER_LAYOUT_COUNT;i++){
        int j=i-first,x=124+(j%2)*566,y=104+(j/2)*267;
        orbit_panel(u,x,y,552,245,18,i==ds_launcher_focus);
        ui_fill_gradient(u,x+15,y+15,522,176,14,RGBA8(25,60,106,255),RGBA8(11,24,46,255));
        ui_rect_rounded(u,x+26,y+25,500,148,10,RGBA8(9,18,35,255));
        ui_rect_rounded(u,x+34,y+33,31,132,7,RGBA8(21,37,62,255));
        for(int k=0;k<4;k++)ui_rect_rounded(u,x+43,y+45+k*28,13,13,4,k?ORBIT_M:ORBIT_B);
        if(i==0||i==5){for(int k=0;k<12;k++){
            int xx=x+82+k%6*70,yy=y+38+k/6*62;
            ui_rect_rounded(u,xx,yy,63,56,7,RGBA8(30,52,81,255));
            ui_rect_rounded(u,xx+16,yy+4,31,31,8,ORBIT_B);
            ui_rect(u,xx+7,yy+43,47,3,ORBIT_M);
        }}else if(i==3||i==4||i==6){
            for(int k=0;k<5;k++){int yy=y+40+k*24;ui_rect_rounded(u,x+82,yy,230,21,5,k?RGBA8(30,52,81,255):RGBA8(35,100,154,255));ui_rect_rounded(u,x+89,yy+3,15,15,4,ORBIT_B);ui_rect(u,x+114,yy+9,110,3,ORBIT_M);}
            ui_rect_rounded(u,x+362,y+44,100,100,17,ORBIT_B);
        }else{for(int k=0;k<5;k++){int d=abs(k-2),w=i==2?76-d*14:76,h=i==2?112-d*21:100,xx=x+292+(k-2)*83-w/2,yy=y+99-h/2;
            ui_rect_rounded(u,xx,yy,w,h,10,d?RGBA8(43,75,111,255):ORBIT_B);ui_rect_rounded(u,xx+8,yy+8,w-16,h-25,8,RGBA8(19,43,78,255));}
        }
        orbit_title(u,x+22,y+202,orbit_launcher_layouts[i].name,23,ORBIT_W);
        if(i==g_settings.launcher_layout)orbit_icon(u,x+505,y+202,10,ORBIT_G);
        touch_add(x,y,552,245,TCH_SETTING,150+i);
    }
}
static void draw_settings(Ui*u){
    if(layout_picker_open){draw_layout_picker(u);return;}
    if(!u)return;
    game_key_receive();
    ui_begin(u);touch_targets_clear();
    if(ds_theme_picker){ds_draw_themes(u);ui_end(u);return;}
    if(ds_launcher_picker){ds_draw_launcher_layouts(u);ui_end(u);return;}
    orbit_shell(u,4,"Settings","Appearance and device preferences");
    orbit_panel(u,124,104,354,531,18,false);
    const int icons[]={9,1,2,3,4,0,12,14};
    for(int i=0;i<8;i++){
        int y=119+i*63;
        if(i==ds_section)ui_rect_rounded(u,140,y,322,61,13,RGBA8(22,67,118,255));
        orbit_icon(u,164,y+18,icons[i],i==ds_section?ORBIT_B:ORBIT_M);
        orbit_title(u,210,y+18,ds_titles[i],21,ORBIT_W);
        touch_add(140,y,322,61,TCH_SETTING,20+i);
    }
    ui_orbit_art(u,503,104,739,157,20,1,COLOR_ACCENT_DIM,COLOR_PANEL);
    orbit_label(u,529,137,ds_section?ds_titles[ds_section]:button_theme_name(g_settings.button_theme),32,ORBIT_W,415);
    if(ds_section<6)orbit_control(u,530,194,ds_section==4?210:163,ds_section==4?"Open reports":"Change theme",ds_inside&&!g_setting_row,TCH_SETTING,30);
    char density[48];
    snprintf(density,sizeof density,"3 × %d",rows6());
    for(int i=0;i<5;i++){
        int y=274+72*i;
        const char*value=NULL;
        int toggle=-1;
        if(!ds_section){
            if(i==0)value=g_list_view?"List":"Automatic";
            if(i==1)toggle=g_settings.animations;
            if(i==2)toggle=gallery_details;
            if(i==3)value=density;
            if(i==4)value=orbit_layouts[g_settings.file_layout];
        }else if(ds_section==1&&i<3)toggle=i==0?g_settings.wifi_auto:i==1?g_settings.wifi_password:g_settings.usb_auto;
        else if(ds_section==2&&i==2)value=orbit_layouts[g_settings.file_layout];
        else if(ds_section==3&&!i)value=APP_VERSION;
        else if(ds_section==4&&i==3)toggle=g_settings.ignore_sha;
        else if(ds_section==4&&i==4)toggle=g_settings.local_reports;
        else if(ds_section==6){if(i==0)toggle=g_settings.games_enabled;else if(i==1)value=g_settings.games_folder;else if(i==3)value=engine_available()?"Internal / Beta":"NRO only";else if(i==4)value=game_art_key[0]?"Configured":"Not set";}
        else if(ds_section==7){const char*tabs[]={"Launcher","Store","Games"};if(i==0)value=orbit_launcher_layouts[g_settings.launcher_layout].name;else if(i==1)value=tabs[g_settings.launcher_startup];else if(i==2){snprintf(density,sizeof density,"%d columns",g_settings.launcher_columns);value=density;}else if(i==3)toggle=g_settings.launcher_enabled;}
        else if(ds_section==5&&i==0){const char*rank[]={"Activity","Stars","Downloads"};value=rank[g_settings.featured_rank];}
        else if(ds_section==5&&i==1){value=orbit_library_layouts[g_settings.library_layout];}
        orbit_panel(u,503,y,739,65,18,ds_inside&&g_setting_row==i+1);
        orbit_title(u,531,y+20,ds_labels[ds_section][i],21,ORBIT_W);
        if(toggle>=0){
            ui_rect_rounded(u,1147,y+17,63,32,16,toggle?ORBIT_B:RGBA8(53,71,99,255));
            ui_circle(u,toggle?1193:1163,y+33,12,ORBIT_W);
        }else{
            if(value)ui_text_truncated(u,ds_section==7?978:1063,y+21,value,18,ORBIT_B,ds_section==7?205:120);
            orbit_icon(u,1187,y+21,11,ORBIT_M);
        }
        touch_add(503,y,739,65,TCH_SETTING,31+i);
    }
    ui_end(u);
}
