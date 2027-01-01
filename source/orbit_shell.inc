/* Orbit Compact — approved layout coordinates and palette, 1280x720 logical canvas. */
#define ORBIT_W RGBA8(245,249,255,255)
#define ORBIT_M RGBA8(162,181,209,255)
#define ORBIT_B (g_settings.button_theme ? COLOR_ACCENT : RGBA8(104,208,255,255))
#define ORBIT_G RGBA8(89,238,188,255)
#define ORBIT_D RGBA8(11,21,40,255)
#define ORBIT_E RGBA8(161,202,255,42)
static void orbit_icon(Ui*u,int x,int y,int k,u32 c){
#define a(p,q,r,s) ui_line(u,x+p,y+q,x+r,y+s,2,c)
#define o(p,q,w,h,r) ui_rect_rounded_outline(u,x+p,y+q,w,h,r,1,c)
    switch(k){
    case 0:for(int i=0;i<4;i++)ui_rect_rounded(u,x+i%2*14,y+i/2*14,10,10,3,c);break;
    case 1:a(2,7,21,7);a(16,2,21,7);a(16,12,21,7);a(21,17,2,17);a(2,17,7,12);a(2,17,7,22);break;
    case 2:o(0,5,24,17,4);a(1,7,1,3);a(1,3,9,3);a(9,3,12,6);a(1,10,22,10);break;
    case 3:a(12,1,12,16);a(6,10,12,16);a(12,16,18,10);a(2,17,2,22);a(2,22,22,22);a(22,22,22,17);break;
    case 4:for(int i=0;i<3;i++){int h=i*8+4,m=i==1?16:7;a(1,h,m-3,h);a(m+3,h,23,h);ui_circle(u,x+m,y+h,3,c);}break;
    case 5:o(1,1,17,17,9);a(16,16,22,22);break;
    case 6:o(0,1,24,22,5);a(2,15,7,15);a(7,15,10,8);a(10,8,14,18);a(14,18,17,12);a(17,12,22,12);break;
    case 7:a(1,7,12,3);a(12,3,23,7);a(5,12,12,9);a(12,9,19,12);ui_circle(u,x+12,y+18,3,c);break;
    case 8:o(2,2,20,20,4);o(7,4,10,6,1);a(8,17,16,17);break;
    case 9:a(2,12,12,2);a(12,2,22,12);a(22,12,12,22);a(12,22,2,12);ui_circle(u,x+12,y+12,3,c);break;
    case 12:a(3,8,7,8);a(5,6,5,10);ui_circle(u,x+17,y+8,2,c);o(0,2,24,19,7);break;
    case 14:a(6,3,6,21);a(6,3,21,12);a(6,21,21,12);break;
    case 15:a(12,1,16,8);a(16,8,23,9);a(23,9,18,15);a(18,15,19,22);a(19,22,12,19);a(12,19,5,22);a(5,22,6,15);a(6,15,1,9);a(1,9,8,8);a(8,8,12,1);break;
    case 10:a(3,14,9,20);a(9,20,22,4);break;
    case 11:a(9,5,16,12);a(16,12,9,19);break;
    case 13:a(5,8,12,15);a(12,15,19,8);break;
    case 16:a(12,21,12,3);a(5,10,12,3);a(12,3,19,10);break;
    case 17:a(12,3,12,21);a(5,14,12,21);a(12,21,19,14);break;
    case 19:o(1,1,22,22,5);a(8,6,8,18);a(8,6,18,12);a(8,18,18,12);break;
    case 20:o(2,2,20,20,3);for(int i=0;i<5;i++)a(10+i%2*4,4+i*3,12+i%2*4,4+i*3);break;
    case 21:o(2,2,20,20,3);a(5,17,10,12);a(10,12,15,17);a(15,17,21,10);ui_circle(u,x+8,y+7,2,c);break;
    case 18:o(5,6,14,16,3);a(2,5,22,5);a(8,2,16,2);a(10,10,10,18);a(14,10,14,18);break;
    }
#undef a
#undef o
}
/* Use the console font for all locales and reinforce major labels by a pixel. */
static void orbit_title(Ui*u,int x,int y,const char*text,int size,u32 color){
    ui_text(u,x,y,text,size,color);
    ui_text(u,x+1,y,text,size,color);
}
static void orbit_label(Ui*u,int x,int y,const char*text,int size,u32 color,int width){
    ui_text_truncated(u,x,y,text,size,color,width-1);
    ui_text_truncated(u,x+1,y,text,size,color,width-1);
}
/* One icon grammar for action controls throughout all tabs. */
static int orbit_action_glyph(const char*s){
    if(strcasestr(s,"delete")||strcasestr(s,"remove"))return 18;
    if(strcasestr(s,"search")||strcasestr(s,"find"))return 5;
    if(strcasestr(s,"refresh")||strcasestr(s,"check now")||strcasestr(s,"sync"))return 1;
    if(strcasestr(s,"update"))return 16;
    if(strcasestr(s,"install")||strcasestr(s,"download"))return 3;
    if(strcasestr(s,"folder")||strcasestr(s,"file"))return 2;
    if(strcasestr(s,"settings")||strcasestr(s,"options")||strcasestr(s,"sort")||strcasestr(s,"filter"))return 4;
    if(strcasestr(s,"play")||strcasestr(s,"launch"))return 14;
    if(strcasestr(s,"grid")||strcasestr(s,"compact")||strcasestr(s,"apps"))return 0;
    if(strcasestr(s,"detail")||strcasestr(s,"metadata")||strcasestr(s,"log")||strcasestr(s,"version"))return 20;
    if(strcasestr(s,"cancel")||strcasestr(s,"back")||strcasestr(s,"prev"))return 11;
    if(strcasestr(s,"select")||strcasestr(s,"done"))return 10;
    if(strcasestr(s,"wi-fi"))return 7;
    if(strcasestr(s,"usb"))return 1;
    if(strcasestr(s,"theme"))return 9;
    if(strcasestr(s,"kaihen"))return 12;
    return 13;
}
static void orbit_button(Ui*u,int x,int y,int w,const char*s,bool active){
    if(active)ui_fill_gradient(u,x,y,w,42,21,g_settings.button_theme?ux_mix(COLOR_ACCENT,ORBIT_W,36):RGBA8(139,236,255,255),g_settings.button_theme?COLOR_ACCENT:RGBA8(67,182,255,255));
    else ui_fill_gradient(u,x,y,w,42,21,RGBA8(115,167,229,32),RGBA8(80,125,190,13));
    ui_rect_rounded_outline(u,x,y,w,42,21,1,active?RGBA8(182,241,255,255):ORBIT_E);
    if(active)ui_orbit_focus(u,x,y,w,42,21);
    int glyph=orbit_action_glyph(s);
    int available=w-42;int size=ui_text_width(u,s,18)>available?15:18;
    if(ui_text_width(u,s,size)>available)size=14;
    int tw=ui_text_width(u,s,size);if(tw>available)tw=available;
    int start=x+(w-tw-30)/2;
    orbit_icon(u,start,y+9,glyph,active?ORBIT_D:ORBIT_B);
    orbit_label(u,start+30,y+(42-size)/2,s,size,active?ORBIT_D:ORBIT_W,available);
}
static void orbit_hint(Ui*u,int x,const char*k,const char*label){
    ui_circle(u,x,686,11,RGBA8(195,211,233,255));
    ui_text(u,x-5,678,k,15,ORBIT_D);ui_text(u,x+19,676,label,18,ORBIT_M);
}
/* PSM is sampled sparingly on the UI thread, not in the transport workers.
 * Unknown is explicit rather than displaying a fabricated percentage. */
static int orbit_battery_percent(void){
    static u64 last;static int percent=-1;static bool sampled;
    const u64 now=armGetSystemTick();
    if(!sampled||now-last>=armNsToTicks(30000000000ULL)){
        sampled=true;last=now;percent=-1;
        if(R_SUCCEEDED(psmInitialize())){
            u32 value=0;
            if(R_SUCCEEDED(psmGetBatteryChargePercentage(&value))&&value<=100)percent=(int)value;
            psmExit();
        }
    }
    return percent;
}
static void orbit_battery(Ui*u,int x,int y,bool show_label){
    const int value=orbit_battery_percent();
    u32 color=value<0?ORBIT_M:value<=15?RGBA8(255,111,113,255):ORBIT_G;
    ui_rect_rounded_outline(u,x,y,29,15,3,1,ORBIT_M);
    ui_rect_rounded(u,x+31,y+4,3,7,1,ORBIT_M);
    if(value>0){int fill=(23*value+99)/100;ui_rect_rounded(u,x+3,y+3,fill,9,2,color);}
    char label[8]="--%";
    if(value>=0)snprintf(label,sizeof label,"%d%%",value);
    if(show_label)ui_text(u,x+44,y-3,label,18,color);
}
static void orbit_shell(Ui*u,int active,const char*title,const char*sub){
    ui_orbit_tab(active);
    ui_orbit_enter(active,g_settings.animations&&!g_batch_active);
    ui_orbit_art(u,0,0,1280,720,0,0,COLOR_BACKGROUND_ALT,COLOR_BACKGROUND);
    ui_rect(u,0,0,90,720,RGBA8(6,12,25,206));ui_rect(u,89,0,1,720,ORBIT_E);
    if(g_app_icon_pixels)ui_image_rounded(u,17,20,56,56,14,g_app_icon_pixels,g_app_icon_w,g_app_icon_h);
    else orbit_icon(u,33,35,0,ORBIT_B);
    touch_add(10,12,70,72,TCH_PRIMARY,g_settings.launcher_enabled?7:0);
    const int glyphs[]={14,0,12,1,2,3,4},actions[]={7,0,6,1,2,4,3},pages[]={7,0,6,1,2,3,4};
    int j=0;
    for(int i=0;i<7;i++){
        if((actions[i]==6&&!g_settings.games_enabled)||(actions[i]==7&&!g_settings.launcher_enabled))continue;
        int y=124+j++*67;
        bool selected=pages[i]==active||(active==5&&actions[i]==3);
        if(selected){
            ui_rect_rounded(u,0,y-3,4,31,2,ORBIT_B);
            ui_fill_gradient(u,17,y-15,56,55,17,RGBA8(31,111,200,255),RGBA8(18,56,115,255));
            ui_rect_rounded_outline(u,17,y-15,56,55,17,1,RGBA8(109,211,255,139));
            ui_orbit_focus(u,17,y-15,56,55,17);
        }
        orbit_icon(u,33,y,glyphs[i],selected?ORBIT_W:ORBIT_M);
        touch_add(14,y-15,62,55,TCH_PRIMARY,actions[i]);
    }
    orbit_title(u,126,21,title,36,ORBIT_W);ui_text_truncated(u,128,63,sub,16,ORBIT_M,754);
    orbit_icon(u,912,35,5,ORBIT_M);touch_add(898,22,52,48,TCH_PRIMARY,5);
    ui_rect(u,964,30,1,32,ORBIT_E);
    orbit_icon(u,993,35,7,g_network_ready?ORBIT_W:ORBIT_M);
    orbit_battery(u,1042,39,true);
    /* Actual system time. */
    time_t now=time(NULL);struct tm tmv;char clock[16]="";
    if(localtime_r(&now,&tmv))strftime(clock,sizeof clock,"%H:%M",&tmv);
    orbit_title(u,1161,33,clock,21,ORBIT_W);
    ui_rect(u,124,656,1118,1,ORBIT_E);orbit_title(u,126,675,"AllNROStore",20,ORBIT_W);
    ui_circle(u,274,687,4,g_network_ready?ORBIT_G:ORBIT_M);
    ui_text(u,286,676,g_network_ready?"Online":"Offline",17,ORBIT_M);
    InternetDownloadStatus inet;transfer_server_internet_status(g_transfer_server,&inet);
    if(inet.state==1){
        char metric[120];double pct=inet.total?100.*inet.received/inet.total:0;
        unsigned long long eta=inet.bps&&inet.total>inet.received?(inet.total-inet.received)/inet.bps:0;
        if(inet.total&&inet.bps)snprintf(metric,sizeof metric,"%s  %.0f%%  ·  %.1f MB/s  ·  %llu s left",inet.source,pct,inet.bps/1000000.,eta);
        else if(inet.total)snprintf(metric,sizeof metric,"%s  %.0f%%  ·  Waiting for data",inet.source,pct);
        else snprintf(metric,sizeof metric,"%s  %.1f MB  ·  %.1f MB/s",inet.source,inet.received/1000000.,inet.bps/1000000.);
        ui_text_truncated(u,407,670,metric,15,ORBIT_B,397);
        ui_rect_rounded(u,407,697,397,4,2,RGBA8(39,59,86,255));
        if(inet.total&&pct>0)ui_rect_rounded(u,407,697,(int)fmin(397.,397.*pct/100.),4,2,ORBIT_B);
    }else if(armGetSystemTick()>=orbit_status_until){ui_text(u,407,677,"Y  Layout  ·  Hold Y  Choose",15,ORBIT_M);}
    touch_add(407,662,330,51,TCH_LAYOUT,99);
    touch_add(824,662,136,51,TCH_PRIMARY,11);
    touch_add(973,662,108,51,TCH_PRIMARY,12);
    touch_add(1090,662,145,51,TCH_PRIMARY,13);
    bool log_page=!strcmp(title,"Activity log");
    orbit_hint(u,851,"X",log_page?"Up":active==6?"Refresh":"Options");
    orbit_hint(u,994,"B","Back");
    orbit_hint(u,1110,"A",log_page?"Down":active==6?"Play":active==7?"Launch":"Select");
}
static void orbit_panel(Ui*u,int x,int y,int w,int h,int radius,bool focus){
    if(g_settings.button_theme)ui_fill_gradient(u,x,y,w,h,radius,focus?ux_mix(COLOR_CARD_HOVER,COLOR_ACCENT,25):COLOR_CARD_HOVER,focus?COLOR_ACCENT_DIM:COLOR_PANEL);
    else ui_fill_gradient(u,x,y,w,h,radius,focus?RGBA8(22,59,100,255):RGBA8(22,39,65,255),focus?RGBA8(11,37,75,255):RGBA8(12,24,44,255));
    ui_rect_rounded_outline(u,x,y,w,h,radius,focus?2:1,focus?ORBIT_B:ORBIT_E);
    if(focus)ui_orbit_focus(u,x,y,w,h,radius);
}

static void orbit_refresh_indicator(Ui*u,const OrbitScroll*s,int y){
    const char*label=os_refresh_label(s);if(!label)return;
    int dy=(int)fminf(s->pull_vis*.65f,48.f);
    orbit_panel(u,480,y+dy,320,40,12,false);
    orbit_icon(u,494,y+dy+8,1,ORBIT_B);
    orbit_label(u,530,y+dy+11,label,17,ORBIT_B,255);
}
static void orbit_bar(Ui*u,int x,int y,int w,double fraction){
    ui_rect_rounded(u,x,y,w,8,4,RGBA8(39,59,86,255));
    int n=fraction>=1?w:fraction>0?(int)(w*fraction):0;
    if(n)ui_fill_gradient(u,x,y,n,8,n<8?n/2:4,RGBA8(103,238,255,255),RGBA8(40,160,255,255));
}
static void orbit_danger(Ui*u,int x,int y,int w,const char*label,bool active,TouchKind kind,int action){
    ui_fill_gradient(u,x,y,w,42,21,active?RGBA8(251,119,135,255):RGBA8(161,60,78,255),active?RGBA8(211,54,78,255):RGBA8(102,34,52,255));
    ui_rect_rounded_outline(u,x,y,w,42,21,1,RGBA8(255,131,146,255));
    int tw=ui_text_width(u,label,18);int start=x+(w-tw-30)/2;orbit_icon(u,start,y+9,18,ORBIT_W);orbit_label(u,start+30,y+11,label,18,ORBIT_W,w-42);touch_add(x,y,w,42,kind,action);
}
static void orbit_control(Ui*u,int x,int y,int w,const char*label,bool active,TouchKind kind,int action){
    orbit_button(u,x,y,w,label,active);
    touch_add(x,y,w,42,kind,action);
}
static void orbit_storage(Ui*u,bool gauge){
    struct statvfs fs;
    char text[96]="Storage unavailable";
    bool ok=!statvfs("sdmc:/",&fs)&&fs.f_blocks;
    if(ok){
        const double gb=(double)fs.f_frsize/1000000000.;
        snprintf(text,sizeof text,gauge?"%.1f GB free of %.1f GB":"%.1f GB available",fs.f_bavail*gb,fs.f_blocks*gb);
    }
    if(gauge){
        ui_text_truncated(u,957,99,text,17,ORBIT_M,279);
        orbit_bar(u,957,125,280,ok?1.-(double)fs.f_bavail/fs.f_blocks:0);
    }else{
        ui_text(u,224,331,text,17,ORBIT_M);
        ui_text(u,1000,314,ok?"Mounted":"Unavailable",18,ORBIT_B);
    }
}
