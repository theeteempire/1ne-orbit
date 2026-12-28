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
static void ds_icon(Ui* u,int x,int y,int k,u32 c){
#define LN(a,b,d,e) ui_line(u,x+(a),y+(b),x+(d),y+(e),3,c)
#define BOX(a,b,w,h) ui_rect_rounded_outline(u,x+(a),y+(b),w,h,4,2,c)
    switch(k){
    case 0: for(int i=0;i<3;i++){ui_circle(u,x+4,y+6+10*i,2,c);LN(11,6+10*i,30,6+10*i);}break;
    case 1: BOX(2,8,28,21);LN(4,8,5,4);LN(5,4,13,4);LN(13,4,18,8);LN(3,14,29,14);break;
    case 2: for(int i=0;i<3;i++){int a=i*4,b=10+i*6;LN(a,b,a+5,b-3);LN(a+5,b-3,16,b-5);LN(16,b-5,27-a,b-3);LN(27-a,b-3,32-a,b);}ui_circle(u,x+16,y+27,2,c);break;
    case 3: LN(18,1,4,18);LN(4,18,15,18);LN(15,18,12,31);LN(12,31,29,12);LN(29,12,18,12);LN(18,12,18,1);break;
    case 4: BOX(1,2,30,28);LN(2,18,9,18);LN(9,18,14,10);LN(14,10,19,23);LN(19,23,24,15);LN(24,15,30,15);break;
    case 5: BOX(4,9,20,20);BOX(10,2,8,9);BOX(22,15,8,8);break;
    case 6: BOX(5,5,22,22);BOX(12,12,8,8);for(int i=0;i<4;i++){LN(1+10*i,15,4+9*i,15);LN(15,1+10*i,15,4+9*i);}break;
    case 7: LN(16,30,16,2);LN(11,8,16,2);LN(16,2,21,8);LN(16,22,6,14);LN(6,14,6,9);LN(16,17,26,10);ui_circle(u,x+16,y+28,4,c);ui_circle(u,x+6,y+9,3,c);ui_rect(u,x+23,y+6,6,6,c);break;
    case 8: LN(3,6,16,2);LN(16,2,29,6);LN(29,6,26,21);LN(26,21,16,30);LN(16,30,6,21);LN(6,21,3,6);break;
    case 9: BOX(4,3,24,26);LN(5,20,27,20);ui_circle(u,x+10,y+24,2,c);break;
    case 10: BOX(2,9,19,20);BOX(11,2,19,19);break;
    case 11: BOX(4,20,8,8);BOX(20,20,8,8);LN(10,21,27,4);LN(22,21,5,4);break;
    case 12: BOX(5,5,22,25);BOX(10,2,12,6);break;
    case 13: LN(10,3,10,28);LN(4,21,10,28);LN(10,28,16,21);LN(22,28,22,3);LN(16,10,22,3);LN(22,3,28,10);break;
    case 14: LN(16,3,16,29);LN(3,16,29,16);break;
    case 15: BOX(2,2,19,19);LN(19,19,30,30);break;
    case 16: LN(10,7,2,16);LN(2,16,10,25);LN(22,7,30,16);LN(30,16,22,25);LN(19,5,13,27);break;
    default: for(int i=0;i<4;i++)BOX((i%2)*17,(i/2)*17,12,12);
    }
#undef BOX
#undef LN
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
    ui_text(u,42,78,ds_advanced?"APPLICATION":"CONNECTIONS",15,DS_DIM);
    ui_text(u,657,78,ds_advanced?"MAINTENANCE":"PERSONALIZATION & SYSTEM",15,DS_DIM);
    for(int i=0;i<8;i++){
        int x=i<4?32:647,y=106+(i%4)*129;
        ui_rect_rounded(u,x,y,601,116,10,g_setting_row==i?DS_HI:DS_TILE);ui_rect_rounded(u,x+6,y+20,4,76,2,g_setting_row==i?DS_BLUE:DS_TILE);
        if(g_setting_row==i)ui_rect_rounded_outline(u,x,y,601,116,17,2,DS_BLUE);
        ui_rect_rounded(u,x+16,y+18,50,50,13,DS_BG);
        ds_icon(u,x+25,y+27,ds_advanced?17:icons[i],i==3?DS_GOLD:DS_BLUE);
        ui_text_truncated(u,x+83,y+22,ds_advanced?advanced[i]:names[i],22,DS_WHITE,420);
        const char* note=ds_advanced?info[i]:subs[i];
        if(!ds_advanced && i==1 && ds_guest)note="Off / Trusted local network";
        ui_text_truncated(u,x+83,y+59,note,16,DS_DIM,480);
        if(ds_advanced?(i==3||i==4||i==7):i<3){
            ui_rect_rounded(u,x+521,y+20,58,30,15,states[i]?RGBA8(36,188,111,255):RGBA8(77,94,115,255));
            ui_circle(u,states[i]?x+564:x+536,y+35,12,DS_WHITE);
        }else ui_text(u,x+552,y+20,">",25,DS_BLUE);
        touch_add(x,y,601,116,TCH_SETTING,i);
    }
    ui_text_truncated(u,42,642,g_status,15,DS_DIM,1170);
    const char* footer[]={"B   Back","ZR   Repositories",ds_advanced?"X   Connections":"X   Advanced settings","Wi-Fi controls"};
    for(int i=0;i<4;i++){
        int x=32+i*306;
        ui_rect_rounded(u,x,669,294,43,11,DS_TILE);ui_text(u,x+20,679,footer[i],17,DS_WHITE);
        touch_add(x,669,294,43,i==0?TCH_SETTING_BACK:i==1?TCH_SETTING_REPOS:TCH_SETTING,i+6);
    }
    ui_end(u);
}
