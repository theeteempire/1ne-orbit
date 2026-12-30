/* Orbit preferences. Rail and page controls use the same hit regions as the controller. */
static bool ds_theme_picker,ds_inside;
static int ds_theme_focus,ds_section;
static const char*orbit_layouts[]={"Compact","Details","Grid","Split"};
static const char*ds_titles[]={"Appearance","Connections","Storage","Updates","Advanced","Library","Games","Launcher"};
static const char*ds_labels[][5]={
    {"Display mode","Interface motion","Show app details","Grid density","File layout"},
    {"Start Wi-Fi automatically","Require pairing code","Start USB automatically","Wi-Fi transfers","USB transfers"},
    {"File manager","Default install folder","File layout","Clear catalog cache","Install queue"},
    {"Check AllNROStore","Application updates","Refresh catalog","Repositories","Download icons"},
    {"Diagnostics","Connection log","Download proxy","Ignore SHA mismatch","Repositories"},
    {"Featured ranking","List density","Installed apps","Favorites","Browse all apps"},
    {"Enable Games","Library folder","Open Games","Launch engine","Artwork API key"},
    {"Launcher layout","Startup tab","Grid density","Refresh installed apps","Open Launcher"}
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
static void draw_settings(Ui*u){
    if(!u)return;
    game_key_receive();
    ui_begin(u);touch_targets_clear();
    if(ds_theme_picker){ds_draw_themes(u);ui_end(u);return;}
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
    if(ds_section<6)orbit_control(u,530,194,163,"Change theme",ds_inside&&!g_setting_row,TCH_SETTING,30);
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
        else if(ds_section==6){if(i==0)toggle=g_settings.games_enabled;else if(i==1)value=g_settings.games_folder;else if(i==3)value=engine_available()?"Internal / Beta":"NRO only";else if(i==4)value=game_art_key[0]?"Configured":"Not set";}
        else if(ds_section==7){const char*names[]={"Orbit Compact","Orbit Shelf","Orbit Flow","Orbit Focus"};const char*tabs[]={"Launcher","Store","Games"};if(i==0)value=names[g_settings.launcher_layout];else if(i==1)value=tabs[g_settings.launcher_startup];else if(i==2){snprintf(density,sizeof density,"%d columns",g_settings.launcher_columns);value=density;}}
        else if(ds_section==5&&i==0){const char*rank[]={"Activity","Stars","Downloads"};value=rank[g_settings.featured_rank];}
        else if(ds_section==5&&i==1){snprintf(density,sizeof density,"%d rows",LIST_VISIBLE_COUNT);value=density;}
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
