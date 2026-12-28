static bool fm_confirm;
static bool fm_mark[FB_MAX],fm_menu,fm_grid,fm_reverse,fm_move;
static int fm_count,fm_clip_count,fm_choice;
static int fm_command(int index){
    int ids[]={1,2000+g_workspace_selected,2,27,23,22,3,5,6,28};
    return ids[index];
}
static float fm_top,fm_velocity;
static char fm_clip[FB_MAX][256],fm_source[FB_PATH];
static void fm_reset(void){
    memset(fm_mark,0,sizeof fm_mark);fm_count=0;fm_menu=false;fm_confirm=false;
    fm_top=fm_velocity=0;g_workspace_selected=0;fm_reverse=false;
}
static bool fm_split,fm_peer_valid;
static FileBrowser fm_peer;
static void fm_swap_panes(void){
    char old[FB_PATH];
    snprintf(old,sizeof old,"%s",g_files.relative);
    snprintf(g_files.relative,sizeof g_files.relative,"%s",fm_peer.relative);
    if(fb_scan(&g_files,"sdmc:/")!=0){
        snprintf(g_files.relative,sizeof g_files.relative,"%s",old);
        fb_scan(&g_files,"sdmc:/");set_status("Folder unavailable. Refresh the SD card.");
        fm_peer.relative[0]=0;
    }else snprintf(fm_peer.relative,sizeof fm_peer.relative,"%s",old);
    fm_peer_valid=false;fm_reset();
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
    const char* sub[]={"Manage pending installations","Organize SD card files","Browser access to port 7777","Native Windows USB / MTP","Link health and Windows ETW","Manage available extensions"};
    u32 colors[]={RGBA8(196,133,255,255),DS_BLUE,DS_GREEN,DS_GOLD,RGBA8(74,222,210,255),RGBA8(245,125,190,255)};
    ui_clear(u,DS_BG);
    ui_text(u,34,21,"Workspace",34,DS_WHITE);
    ui_text(u,34,66,"Manage your console",17,DS_DIM);
    button6(u,1092,20,154,52,DS_HI,DS_TILE);
    draw_pill(u,327,20,232,52,DS_HI,DS_TILE,"Check updates",17,DS_WHITE);
    touch_add(327,20,232,52,TCH_WORKSPACE_ACTION,21);
    ds_icon(u,1106,31,6,DS_BLUE);ui_text(u,1150,38,"Settings",16,DS_WHITE);
    touch_add(1092,20,154,52,TCH_WORKSPACE_ACTION,20);
    struct statvfs sd; char free_space[64]="SD unavailable", summary[128];
    if(!statvfs("sdmc:/",&sd))format_byte_size((unsigned long long)sd.f_bavail*sd.f_frsize,free_space,sizeof free_space);
    snprintf(summary,sizeof summary,"%d apps    /    %d queued    /    %s free",g_manifest.count,g_marked_count,free_space);
    ds_right(u,1050,38,summary,17,DS_DIM);
    for(int i=0;i<6;i++){
        int x=32+i%3*410,y=115+i/3*263;
        bool active=i==g_workspace_selected;
        glass6(u,x,y,395,247,22,(active||pressed6(x,y,395,247))?DS_HI:DS_TILE,DS_BG);
        ribbon6(u,x+117,y+46,252,i*4,colors[i]);
        ui_rect_rounded_outline(u,x,y,395,247,22,active?3:1,active?colors[i]:DS_HI);
        ui_rect_rounded(u,x+24,y+23,66,66,20,DS_BG);
        ds_icon(u,x+41,y+40,i,colors[i]);
        ui_text(u,x+25,y+115,names[i],27,DS_WHITE);
        ui_text_truncated(u,x+25,y+155,sub[i],16,DS_DIM,350);
        const char* status=i==2?(g_transfer_server?"Listening":g_wifi_paused_for_usb?"Paused for USB":"Offline"):
          i==3?(mtp_server_running()?(g_mtp_status.configured?"Connected":"Waiting for PC"):"Offline"):
          i==1?free_space:i==4?"USB / SD / LAN":i==0?(g_marked_count?"Ready":"Empty"):"Browse";
        ui_text(u,x+25,y+201,status,16,colors[i]);
        ui_text(u,x+346,y+192,">",25,colors[i]);
        touch_add(x,y,395,247,TCH_WORKSPACE_ACTION,10+i);
    }
    touch_add(650,16,420,65,TCH_WORKSPACE_TAB,3);
    ui_text(u,36,679,"B  Store     X  Settings     A  Open",16,DS_DIM);
    touch_add(28,671,160,49,TCH_WORKSPACE_ACTION,0);
    ui_text_truncated(u,384,679,g_status,15,DS_BLUE,850);
}
static void ds_files(Ui* u){
    fm_limit();ui_clear(u,DS_BG);
    char text[1024];
    ui_rect(u,0,0,1280,60,DS_BG);
    ui_text(u,38,12,"<   Files",29,DS_WHITE);
    ui_text(u,205,19,"SD storage",17,DS_DIM);
    touch_add(24,0,270,61,TCH_WORKSPACE_ACTION,0);
    draw_pill(u,337,6,239,48,DS_HI,DS_TILE,fm_split?"Single pane":"Split view",17,DS_WHITE);
    touch_add(337,6,239,48,TCH_WORKSPACE_ACTION,36);
    draw_pill(u,592,6,298,48,DS_HI,DS_TILE,"L3  Swap folders",17,DS_WHITE);
    touch_add(592,6,298,48,TCH_WORKSPACE_ACTION,35);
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
        int x=280+j*193;
        u32 tint=j==3?(fm_clip_count?DS_GREEN:DS_DIM):DS_BLUE;
        button6(u,x,125,185,55,DS_HI,DS_TILE);
        if(j==3&&fm_clip_count)ui_rect_rounded_outline(u,x,125,185,55,12,2,DS_GREEN);
        ds_icon(u,x+13,137,icons[j],tint);
        ui_text(u,x+52,144,labels[j],17,tint);
        touch_add(x,118,185,69,TCH_WORKSPACE_ACTION,actions[j]);
    }
    ui_rect_rounded(u,32,125,230,497,16,DS_TILE);
    ui_text(u,52,148,"Navigation",20,DS_WHITE);
    const char* quick[]={"SD Card","Switch apps","Store files","Parent folder"};
    int qi[]={9,1,1,13};
    for(int j=0;j<4;j++){
        int y=194+j*67;
        button6(u,46,y,202,54,DS_HI,DS_BG);
        ds_icon(u,56,y+11,qi[j],DS_BLUE);
        ui_text(u,96,y+18,quick[j],15,DS_WHITE);
        touch_add(46,y,202,54,TCH_WORKSPACE_ACTION,30+j);
    }
    ui_rect(u,52,471,190,1,DS_HI);
    snprintf(text,sizeof text,"%d selected",fm_count);ui_text(u,52,492,text,17,DS_BLUE);
    snprintf(text,sizeof text,"%d on clipboard",fm_clip_count);ui_text(u,52,527,text,15,DS_DIM);
    ui_rect_rounded(u,46,560,202,48,10,DS_HI);ui_text(u,60,575,"Refresh folder",16,DS_WHITE);touch_add(46,560,202,48,TCH_WORKSPACE_ACTION,34);
    int cols=fm_grid?2:1,w=fm_split?474:972/cols-8;
    ui_clip_set(u,280,190,fm_split?474:968,432);
    for(int i=((int)fm_top/72)*cols;i<(int)g_files.count;i++){
        int y=190+(i/cols)*72-(int)fm_top,x=280+i%cols*(w+8);
        if(y>=622)break;
        FbEntry* e=&g_files.entries[i];
        bool selected=fm_mark[i]||i==g_workspace_selected;
        ui_rect_rounded(u,x,y,w,66,8,selected?DS_HI:fm_grid?DS_TILE:DS_BG);if(!fm_grid)ui_rect(u,x,y+67,w,1,DS_TILE);
        if(selected)ui_rect(u,x,y+5,4,56,DS_BLUE);
        ds_icon(u,x+18,y+17,e->dir?1:16,e->dir?DS_GOLD:DS_BLUE);
        ui_text_truncated(u,x+68,y+((fm_grid||fm_split)?8:20),e->name,19,DS_WHITE,(fm_grid||fm_split)?w-215:w-345);
        char detail[64];
        if(e->dir)snprintf(detail,sizeof detail,"Folder");
        else format_byte_size((unsigned long long)e->size,detail,sizeof detail);
        ui_text_truncated(u,(fm_grid||fm_split)?x+68:x+w-265,y+((fm_grid||fm_split)?35:23),detail,15,DS_DIM,(fm_grid||fm_split)?w-215:130);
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
    if(fm_split){
        if(!fm_peer_valid){if(fb_scan(&fm_peer,"sdmc:/")!=0){fm_peer.relative[0]=0;fb_scan(&fm_peer,"sdmc:/");}fm_peer_valid=true;}
        glass6(u,770,190,476,432,16,DS_TILE,DS_BG);
        ds_icon(u,788,206,1,DS_GOLD);
        ui_text_truncated(u,834,213,fm_peer.relative[0]?fm_peer.relative:"SD Card",18,DS_WHITE,388);
        for(int i=0;i<5&&i<(int)fm_peer.count;i++){
            int y=262+i*60;FbEntry*e=&fm_peer.entries[i];
            ds_icon(u,788,y,e->dir?1:16,e->dir?DS_GOLD:DS_BLUE);
            ui_text_truncated(u,834,y+7,e->name,17,DS_WHITE,389);
        }
        snprintf(text,sizeof text,"%d items    /    Tap to switch folders",(int)fm_peer.count);
        ui_text(u,792,576,text,16,DS_BLUE);
        touch_add(770,190,476,432,TCH_WORKSPACE_ACTION,35);
    }
    if(!g_files.count)ui_text(u,fm_split?310:510,344,"This folder is empty",21,DS_DIM);
    int height=((int)g_files.count+cols-1)/cols*72;
    if(height>432){int h=432*432/height;if(h<18)h=18;
        ui_rect_rounded(u,1254,190+(int)(fm_top*(432-h)/(height-432)),5,h,2,DS_BLUE);}
    snprintf(text,sizeof text,"%d items%s    /    %d selected    /    %d on clipboard",(int)g_files.count,g_files.truncated?" (limited)":"",fm_count,fm_clip_count);
    ds_right(u,1238,640,text,16,DS_DIM);
    ui_text(u,40,640,"B  Workspace   X  Actions   ZL  Parent   Y  Select",15,DS_DIM);
    touch_add(32,628,178,42,TCH_WORKSPACE_ACTION,0);
    ui_text_truncated(u,42,683,g_status,16,DS_BLUE,1170);
    if(fm_confirm && g_workspace_selected>=0 && g_workspace_selected<(int)g_files.count){
        touch_targets_clear();
        ui_rect(u,0,0,1280,720,RGBA8(0,0,0,165));
        ui_rect_rounded(u,295,220,690,275,22,DS_TILE);
        ui_text(u,330,248,"Delete permanently?",28,DS_WHITE);
        ui_text_truncated(u,330,305,g_files.entries[g_workspace_selected].name,21,DS_BLUE,610);
        ui_text(u,330,347,"Only this file or empty folder will be removed.",16,DS_DIM);
        draw_pill(u,330,405,295,59,DS_HI,DS_HI,"B   Cancel",20,DS_WHITE);
        draw_pill(u,650,405,295,59,RGBA8(181,42,69,255),RGBA8(153,27,54,255),"A   Delete",20,DS_WHITE);
        touch_add(330,405,295,59,TCH_WORKSPACE_ACTION,28);
        touch_add(650,405,295,59,TCH_WORKSPACE_ACTION,29);
        return;
    }
    if(fm_menu){
        touch_targets_clear();touch_add(0,0,1280,720,TCH_WORKSPACE_ACTION,28);
        ui_rect_rounded(u,930,115,320,570,16,DS_BG);
        ui_rect_rounded_outline(u,930,115,320,570,16,2,DS_BLUE);
        const char* opts[]={"Open / Info","Select","Rename","Copy","Move","Paste","New folder","Duplicate as...","Delete permanently","Close"};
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
