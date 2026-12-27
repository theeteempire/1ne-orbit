static bool fm_mark[FB_MAX],fm_menu,fm_grid,fm_reverse,fm_move;
static int fm_count,fm_clip_count,fm_choice;
static int fm_command(int index){
    int ids[]={1,2000+g_workspace_selected,2,27,23,22,3,5,6,28};
    return ids[index];
}
static float fm_top,fm_velocity;
static char fm_clip[FB_MAX][256],fm_source[FB_PATH];
static void fm_reset(void){
    memset(fm_mark,0,sizeof fm_mark);fm_count=0;fm_menu=false;
    fm_top=fm_velocity=0;g_workspace_selected=0;fm_reverse=false;
}
static void fm_limit(void){
    int cols=fm_grid?2:1,rows=((int)g_files.count+cols-1)/cols;
    int max=rows*72-432;
    if(fm_top>max)fm_top=max;
    if(fm_top<0)fm_top=0;
    if(g_workspace_selected>=(int)g_files.count)g_workspace_selected=(int)g_files.count-1;
    if(g_workspace_selected<0)g_workspace_selected=0;
}
static void fm_focus(void){
    fm_limit();
    int y=g_workspace_selected/(fm_grid?2:1)*72;
    if(y<fm_top)fm_top=y;
    if(y+72>fm_top+432)fm_top=y+72-432;
    fm_velocity=0;
}
static void ds_home(Ui* u){
    const char* names[]={"Install Queue","File Manager","Wi-Fi Transfer","Turbo Transfer","Diagnostics","kaiHEN Plugins"};
    const char* sub[]={"Manage downloads","Browse & manage SD","Wireless file sharing","High-speed USB","Performance & logs","Manage extensions"};
    u32 colors[]={RGBA8(196,133,255,255),DS_BLUE,DS_GREEN,DS_GOLD,RGBA8(74,222,210,255),RGBA8(245,125,190,255)};
    ui_clear(u,DS_BG);ds_icon(u,42,23,17,DS_BLUE);ui_text(u,88,16,"Workspace",34,DS_WHITE);
    ds_icon(u,1198,22,6,DS_WHITE);touch_add(1160,5,96,60,TCH_WORKSPACE_ACTION,20);
    bool usb=mtp_server_running(), wifi=g_transfer_server!=NULL;
    u32 usb_color=usb?(g_mtp_status.configured?DS_GREEN:DS_GOLD):DS_DIM;
    u32 wifi_color=wifi?DS_GREEN:g_wifi_paused_for_usb?DS_GOLD:DS_DIM;
    ui_rect_rounded(u,36,68,335,43,12,DS_TILE);
    ds_icon(u,48,74,7,usb_color);
    ui_text(u,94,80,!usb?"USB disconnected":g_mtp_status.configured?"USB connected":"USB waiting for PC",17,usb_color);
    ui_rect_rounded(u,383,68,335,43,12,DS_TILE);
    ds_icon(u,395,74,2,wifi_color);
    ui_text(u,440,80,wifi?"Wi-Fi  /  Port 7777":g_wifi_paused_for_usb?"Wi-Fi paused for USB":"Wi-Fi disabled",17,wifi_color);
    if(usb && g_mtp_status.link_mps) {
        char link[96];snprintf(link,sizeof link,"%s",mtp_server_link_label(g_mtp_status.link_mps));
        ui_text_truncated(u,742,80,link,17,DS_DIM,430);
    }
    for(int i=0;i<6;i++){
        int x=36+(i%2)*610,y=122+i/2*163;
        ui_rect_rounded(u,x,y,598,151,18,i==g_workspace_selected?DS_HI:DS_TILE);
        if(i==g_workspace_selected)ui_rect_rounded_outline(u,x,y,598,151,18,2,colors[i]);
        ui_rect_rounded(u,x+22,y+25,64,64,15,DS_BG);
        ds_icon(u,x+38,y+41,i,colors[i]);
        ui_text(u,x+106,y+37,names[i],27,DS_WHITE);
        ui_text(u,x+106,y+82,sub[i],18,DS_DIM);
        ui_text(u,x+545,y+59,">",24,colors[i]);
        touch_add(x,y,598,151,TCH_WORKSPACE_ACTION,10+i);
    }
    ui_rect_rounded(u,36,614,1208,58,14,DS_TILE);
    ds_icon(u,55,626,9,DS_BLUE);ui_text(u,100,630,"SD Card",20,DS_WHITE);
    ds_right(u,1212,632,"Storage details    >",17,DS_DIM);touch_add(36,614,1208,58,TCH_WORKSPACE_TAB,3);
    ui_text(u,45,683,"B   Store         X   Settings         A   Open",16,DS_DIM);
    touch_add(30,674,140,46,TCH_WORKSPACE_ACTION,0);
    ds_right(u,1236,683,"AllNROStore   /   " APP_VERSION,16,DS_DIM);
}
static void ds_files(Ui* u){
    fm_limit();ui_clear(u,DS_BG);
    char text[1024];
    ui_rect(u,0,0,1280,60,RGBA8(15,35,57,255));
    ui_text(u,38,12,"<   Files",29,DS_WHITE);
    ui_text(u,220,19,"SD storage",17,DS_DIM);
    touch_add(24,0,360,61,TCH_WORKSPACE_ACTION,0);
    ds_icon(u,1020,16,15,DS_BLUE);touch_add(1000,0,72,60,TCH_WORKSPACE_ACTION,24);
    ds_icon(u,1090,16,17,DS_BLUE);touch_add(1071,0,72,60,TCH_WORKSPACE_ACTION,25);
    ui_text(u,1155,17,"Select all",16,DS_DIM);touch_add(1142,0,124,60,TCH_WORKSPACE_ACTION,26);
    ui_rect_rounded(u,32,63,1216,54,12,DS_TILE);
    snprintf(text,sizeof text,"SD Card   /   %s",g_files.relative[0]?g_files.relative:"Root");
    ui_text(u,54,78,"<   Parent",17,DS_BLUE);ui_text_truncated(u,227,78,text,17,DS_WHITE,985);
    touch_add(32,63,1216,54,TCH_WORKSPACE_ACTION,4);
    const char* labels[]={"New folder","Copy","Move","Paste",fm_reverse?"Sort Z-A":"Sort A-Z"};
    int icons[]={14,10,11,12,13},actions[]={3,27,23,22,21};
    for(int j=0;j<5;j++){
        int x=32+j*244;
        u32 tint=j==3?(fm_clip_count?DS_GREEN:DS_DIM):DS_BLUE;
        ui_rect_rounded(u,x,125,236,55,8,RGBA8(24,49,76,255));
        if(j==3&&fm_clip_count)ui_rect_rounded_outline(u,x,125,236,55,12,2,DS_GREEN);
        ds_icon(u,x+16,137,icons[j],tint);
        ui_text(u,x+60,144,labels[j],17,tint);
        touch_add(x,118,236,69,TCH_WORKSPACE_ACTION,actions[j]);
    }
    int cols=fm_grid?2:1,w=1224/cols-8;
    ui_clip_set(u,32,190,1216,432);
    for(int i=((int)fm_top/72)*cols;i<(int)g_files.count;i++){
        int y=190+(i/cols)*72-(int)fm_top,x=32+i%cols*(w+8);
        if(y>=622)break;
        FbEntry* e=&g_files.entries[i];
        bool selected=fm_mark[i]||i==g_workspace_selected;
        ui_rect_rounded(u,x,y,w,66,5,selected?RGBA8(25,65,112,255):((i%2)?RGBA8(20,32,49,255):RGBA8(16,26,41,255)));
        if(selected)ui_rect(u,x,y+5,4,56,DS_BLUE);
        ds_icon(u,x+18,y+17,e->dir?1:16,e->dir?DS_GOLD:DS_BLUE);
        ui_text_truncated(u,x+68,y+(fm_grid?8:20),e->name,19,DS_WHITE,fm_grid?w-215:w-402);
        char detail[64];
        if(e->dir)snprintf(detail,sizeof detail,"Folder");
        else format_byte_size((unsigned long long)e->size,detail,sizeof detail);
        ui_text_truncated(u,fm_grid?x+68:x+w-320,y+(fm_grid?35:23),detail,15,DS_DIM,fm_grid?w-215:170);
        ui_rect_rounded(u,x+w-55,y+12,44,42,8,RGBA8(30,53,79,255));
        for(int j=0;j<3;j++)ui_circle(u,x+w-32,y+24+j*9,2,DS_WHITE);
        ui_rect_rounded_outline(u,x+w-102,y+20,26,26,6,2,fm_mark[i]?DS_GREEN:DS_DIM);
        if(fm_mark[i])ui_circle(u,x+w-89,y+33,7,DS_GREEN);
        int top=y<190?190:y,bot=y+66>622?622:y+66;
        if(bot<=top)continue;
        touch_add(x,top,w-125,bot-top,TCH_WORKSPACE_ROW,i);
        touch_add(x+w-125,top,64,bot-top,TCH_WORKSPACE_ACTION,2000+i);
        touch_add(x+w-61,top,61,bot-top,TCH_WORKSPACE_ACTION,4000+i);
    }
    ui_clip_clear(u);
    if(!g_files.count)ui_text(u,510,344,"This folder is empty",21,DS_DIM);
    int height=((int)g_files.count+cols-1)/cols*72;
    if(height>432){int h=432*432/height;if(h<18)h=18;
        ui_rect_rounded(u,1254,190+(int)(fm_top*(432-h)/(height-432)),5,h,2,DS_BLUE);}
    snprintf(text,sizeof text,"%d items%s    /    %d selected    /    %d on clipboard",(int)g_files.count,g_files.truncated?" (limited)":"",fm_count,fm_clip_count);
    ds_right(u,1238,640,text,16,DS_DIM);
    ui_text(u,40,640,"B   Workspace      X   Actions      ZL   Parent      Y   Select",16,DS_DIM);
    touch_add(32,628,178,42,TCH_WORKSPACE_ACTION,0);
    ui_text_truncated(u,42,683,g_status,16,DS_BLUE,1170);
    if(fm_menu){
        touch_targets_clear();touch_add(0,0,1280,720,TCH_WORKSPACE_ACTION,28);
        ui_rect_rounded(u,930,115,320,570,16,DS_BG);
        ui_rect_rounded_outline(u,930,115,320,570,16,2,DS_BLUE);
        const char* opts[]={"Open / Info","Select","Rename","Copy","Move","Paste","New folder","Duplicate as...","Move to trash","Close"};
        const int menu_icons[]={1,17,16,10,11,12,14,10,8,6};
        for(int j=0;j<10;j++){
            if(j==fm_choice)ui_rect_rounded(u,938,121+j*56,304,54,10,DS_HI);
            u32 tint=j==8?RGBA8(255,144,135,255):DS_BLUE;
            ds_icon(u,952,132+56*j,menu_icons[j],tint);
            ui_text(u,1000,136+56*j,opts[j],19,j==8?tint:DS_WHITE);
            touch_add(934,120+j*56,310,55,TCH_WORKSPACE_ACTION,fm_command(j));
        }
    }
}
