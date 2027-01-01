#include "transfer_limits.h"
#include "transfer_history.h"
/* Shared connection screen. UI snapshots only; the MTP and HTTP engines
 * remain responsible for their own I/O, counters and failure recovery. */
static TransferServerStatus cm_wifi;
static WifiGraph cm_wifi_graph,cm_wifi_down,cm_wifi_up;
static double cm_chart_scale[2];
static TransferServer*cm_graph_server;
static void cm_wifi_graph_tick(void){
    if(cm_graph_server!=g_transfer_server){
        memset(&cm_wifi_graph,0,sizeof cm_wifi_graph);memset(&cm_wifi_down,0,sizeof cm_wifi_down);memset(&cm_wifi_up,0,sizeof cm_wifi_up);
        cm_graph_server=g_transfer_server;cm_chart_scale[0]=0;
    }
    if(!g_transfer_server)return;
    u64 now=armGetSystemTick(),hz=armGetSystemTickFreq();
    if(cm_wifi_graph.tick&&now-cm_wifi_graph.tick<hz)return;
    TransferServerStatus snap={0};transfer_server_get_status(g_transfer_server,&snap);
    wifi_graph_sample(&cm_wifi_graph,snap.bytes_sent+snap.bytes_recv,now,hz);
    wifi_graph_sample(&cm_wifi_down,snap.bytes_sent,now,hz);wifi_graph_sample(&cm_wifi_up,snap.bytes_recv,now,hz);
}
static TransferJobInfo cm_archive[TS_MAX_JOBS];
static int cm_archive_count;
static int cm_scroll[2][4],cm_section,cm_pending=-1,cm_wait=-1;
static bool cm_expanded,cm_confirm;
static bool cm_interrupt_wifi;
static int cm_max_scroll,cm_list_y;
static char cm_logs[96][256];
static int cm_log_count,cm_loaded_tab=-1;
static u64 cm_log_tick;
static void cm_save_wifi(void){
    if(!g_transfer_server)return;
    TransferServerStatus snap;
    transfer_server_get_status(g_transfer_server,&snap);
    int n=snap.job_count;if(n>TS_MAX_JOBS)n=TS_MAX_JOBS;
    int keep=cm_archive_count;if(keep>TS_MAX_JOBS-n)keep=TS_MAX_JOBS-n;
    memmove(cm_archive+n,cm_archive,keep*sizeof cm_archive[0]);
    memcpy(cm_archive,snap.jobs,n*sizeof cm_archive[0]);cm_archive_count=n+keep;
}
static bool cm_wifi_busy(void){
    if(!g_transfer_server)return false;
    transfer_server_get_status(g_transfer_server,&cm_wifi);
    if(cm_wifi.active_transfers>0)return true;
    for(int i=0;i<cm_wifi.job_count;i++)if(cm_wifi.jobs[i].active&&!cm_wifi.jobs[i].done&&!cm_wifi.jobs[i].failed)return true;
    return false;
}
static bool cm_busy(void){
    if(cm_wifi_busy())return true;
    if(mtp_server_running()){mtp_server_get_status(&g_mtp_status);return g_mtp_status.direction!=0||g_mtp_status.state==ST_TRANSFER;}
    return false;
}
static void cm_switch(int target){
    if(catalog_sync_active()){cm_wait=target;set_status("Connection change queued after catalog sync.");return;}
    /* Atomically prevent new Wi-Fi requests before relinquishing its SD access. */
    if(g_transfer_server&&target!=0&&!transfer_server_pause_for_store(g_transfer_server)){
        if(target==1){cm_pending=target;cm_interrupt_wifi=true;cm_confirm=true;cm_wait=-1;}
        else cm_wait=target;
        return;
    }
    if(cm_busy()){
        transfer_server_resume(g_transfer_server);
        if(target==1&&g_transfer_server){cm_pending=target;cm_interrupt_wifi=true;cm_confirm=true;cm_wait=-1;}
        else cm_wait=target;
        return;
    }
    cm_wait=-1;wifi_pending=false;wifi_boot_retry=false;startup_handled=true;
    if(target==1){
        if(!mtp_server_running())toggle_usb_mode();
        if(mtp_server_running())g_transfer_tab=1;
        else if(g_transfer_server)g_transfer_tab=0;
        else g_transfer_tab=1; /* expose the actual startup error and retry button */
    }else{
        if(mtp_server_running()){
            g_wifi_paused_for_usb=false;g_transfer_enabled=false;toggle_usb_mode();
        }
        if(target==0){
            if(!g_transfer_server)toggle_transfer_server();
            g_transfer_tab=0;
        }else if(g_transfer_server){toggle_transfer_server();}
        g_wifi_paused_for_usb=false;
    }
    transfer_server_resume(g_transfer_server);
}
static void cm_request(int target){
    if((target==0&&g_transfer_server)||(target==1&&mtp_server_running())){
        cm_wait=-1;g_transfer_tab=target;return;
    }
    if(cm_wait>=0||cm_wait==-2)cm_wait=-1;
    if(cm_busy()){cm_pending=target;cm_interrupt_wifi=target==1&&g_transfer_server;cm_confirm=true;return;}
    cm_switch(target);
}
static void cm_accept_change(void){
    if(cm_interrupt_wifi&&cm_pending==1&&g_transfer_server){
        /* The user explicitly accepted interruption. Archive incomplete jobs
         * as failed; shutdown and join every Wi-Fi worker before MTP starts.
         * Do not auto-delete partial files (paired mode can overwrite files). */
        cm_save_wifi();
        for(int i=0;i<cm_archive_count;i++){
            TransferJobInfo*j=&cm_archive[i];
            if(j->active){j->active=0;j->done=0;j->failed=1;}
        }
        transfer_server_stop(g_transfer_server);g_transfer_server=NULL;
        g_wifi_paused_for_usb=true;wifi_pending=false;wifi_boot_retry=false;
        log_event("Wi-Fi stopped by explicit USB switch; incomplete files may remain");
        cm_interrupt_wifi=false;cm_wait=-1;
        cm_switch(1);return;
    }
    cm_interrupt_wifi=false;cm_wait=cm_pending;
}
static void cm_tick(void){
    static u64 tick;
    if(cm_wait==-1||catalog_sync_active())return;
    u64 now=armGetSystemTick();if(now-tick<armNsToTicks(250000000ULL))return;tick=now;
    if(!cm_busy()){int requested=cm_wait;cm_wait=-1;cm_switch(requested);}
}
static void cm_open(int tab,bool activate){
    g_show_transfer_panel=true;g_sidebar_focus=false;g_section_view=0;
    g_scroll_settling=false;g_scroll_velocity=0;
    if(activate)cm_request(tab);
    else g_transfer_tab=mtp_server_running()?1:g_transfer_server?0:tab;
}
static void cm_button(Ui*u,int x,int y,int w,const char*label,int glyph,int action,bool selected){
    (void)glyph;
    orbit_control(u,x,y,w,label,selected,TCH_CONNECTION,action);
}
/* Read a bounded tail of the existing USB diagnostic log. No writes or
 * synthetic completed files. Transfers uses only responder file events. */
static void cm_load_logs(bool usb,int section){
    u64 tick=armGetSystemTick();
    int key=(usb?3:0)+section;
    if(cm_loaded_tab==key&&tick-cm_log_tick<armNsToTicks(2000000000ULL))return;
    cm_loaded_tab=key;cm_log_tick=tick;cm_log_count=0;
    FILE*f=fopen(usb?"sdmc:/allnrostore/usb.log":ERROR_LOG_PATH,"rb");
    if(!f)return;
    if(!fseek(f,0,SEEK_END)){long n=ftell(f);if(n>24576){fseek(f,n-24576,SEEK_SET);while(fgetc(f)!='\n'&&!feof(f)){} }else rewind(f);}
    char line[768];
    while(fgets(line,sizeof line,f)){
        line[strcspn(line,"\r\n")]=0;
        if(usb&&section==0&&!strstr(line,"<- PC")&&!strstr(line,"-> PC")&&!strstr(line,"USB -> ")&&!strstr(line,"USB <- ")&&!strstr(line,"!!"))continue;
        if(!usb&&!strstr(line,"Wi-Fi")&&!strstr(line,"7777")&&!strstr(line,"Transfer"))continue;
        if(cm_log_count==96){memmove(cm_logs,cm_logs+1,95*sizeof cm_logs[0]);cm_log_count--;}
        snprintf(cm_logs[cm_log_count++],sizeof cm_logs[0],"%.255s",line);
    }
    fclose(f);
}
static double cm_sample(bool usb,int i,int count){
    if(usb)return g_usb_meter.history[(g_usb_meter.head+USB_HISTORY_SAMPLES-count+i)%USB_HISTORY_SAMPLES];
    return wifi_graph_at(&cm_wifi_graph,i);
}

static void cm_overview(Ui*u,bool usb,bool online,const MtpServerStatus*m){
    char label[144],a[40],b[40];
    double rate=online?(usb?g_usb_meter.bps:cm_wifi.speed_bps):0;
    int samples=usb?g_usb_meter.count:(int)cm_wifi_graph.count;
    if(!usb)rate=online&&samples?wifi_graph_at(&cm_wifi_graph,samples-1):0;
    double peak=0;
    for(int i=0;i<samples;i++){double v=cm_sample(usb,i,samples);if(v>peak)peak=v;}
    cm_chart_scale[usb]=transfer_chart_scale(cm_chart_scale[usb],peak,usb);
    orbit_panel(u,124,168,1118,213,18,false);
    orbit_title(u,152,193,"TRANSFER SPEED",16,ORBIT_B);
    snprintf(label,sizeof label,"%.1f",rate/1000000.);
    orbit_title(u,150,225,label,58,ORBIT_W);
    int sx=160+ui_text_width(u,label,58);
    ui_text(u,sx>329?sx:329,253,"MB/s",21,ORBIT_M);
    snprintf(label,sizeof label,"Peak   %.1f MB/s",peak/1000000.);
    ui_text(u,154,322,label,18,ORBIT_M);
    ui_text(u,154,348,"Download",14,RGBA8(74,234,244,255));ui_text(u,255,348,"Upload",14,RGBA8(113,131,255,255));
    if(!samples||peak==0)ui_text(u,604,280,"The graph moves while files are transferring",17,ORBIT_M);
    for(int j=0;j<4;j++)ui_rect(u,451,207+j*44,757,1,ORBIT_E);
    if(usb){
    int slots=USB_HISTORY_SAMPLES,pitch=756/slots,bar=pitch>3?pitch-3:1;
    for(int i=0;i<samples&&i<slots;i++){
        int slot=slots-samples+i;
        int h=transfer_chart_scaled(cm_sample(true,i,samples),cm_chart_scale[1],154);
        int dir=g_usb_meter.history_direction[(g_usb_meter.head+USB_HISTORY_SAMPLES-samples+i)%USB_HISTORY_SAMPLES];
        if(h>0)ui_fill_gradient(u,453+slot*pitch,340-h,bar,h,bar/2,dir==1?RGBA8(106,249,255,255):RGBA8(176,143,255,255),dir==1?RGBA8(14,127,201,255):RGBA8(49,62,206,255));
    }
    }else{
    /* One immutable column per measured sample, right aligned. A fixed range
     * per transport means an older column never changes height when a new
     * peak arrives. Only its x position moves left on the next sample. */
    int slots=WIFI_GRAPH_SLOTS;
    int pitch=756/slots,bar=pitch-3;
    for(int i=0;i<samples&&i<slots;i++){
        int slot=slots-samples+i;
        double v=cm_sample(usb,i,samples);
        int h=transfer_chart_scaled(v,cm_chart_scale[0],154);
        double down=wifi_graph_at(&cm_wifi_down,i);int dh=v>0?(int)(h*down/v):0;if(dh<0)dh=0;if(dh>h)dh=h;
        if(dh)ui_fill_gradient(u,453+slot*pitch,340-dh,bar,dh,bar/2,RGBA8(106,249,255,255),RGBA8(14,127,201,255));
        if(h>dh)ui_fill_gradient(u,453+slot*pitch,340-h,bar,h-dh,bar/2,RGBA8(176,143,255,255),RGBA8(49,62,206,255));
    }
    }
    const char*name=NULL,*direction="";
    uint64_t done=0,total=0;
    if(online&&usb&&m->direction){
        name=m->name;done=m->done;total=m->total;
        direction=m->direction==1?"SD Card to PC":m->direction==2?"PC to SD Card":"Copy";
    }else if(online&&!usb){
        for(int i=0;i<cm_wifi.job_count;i++){
            const TransferJobInfo*j=&cm_wifi.jobs[i];if(!j->active)continue;
            name=j->path[0]?j->path:j->name;done=j->bytes_done;total=j->bytes_total;rate=j->bps;
            direction=j->direction?"Local network to SD Card":"SD Card to local network";break;
        }
    }
    orbit_title(u,125,408,"Current transfer",26,ORBIT_W);
    snprintf(label,sizeof label,"%s    /    %s",usb?"USB MTP":"Wi-Fi",name?direction:"Idle");
    ui_text(u,833,413,label,17,ORBIT_M);
    orbit_panel(u,124,454,1118,133,18,false);
    orbit_icon(u,153,484,2,ORBIT_B);
    orbit_label(u,200,480,name?name:"No active transfer",22,ORBIT_W,868);
    bool known=total&&total!=UINT64_MAX;
    double pct=known?(done>=total?1.:(double)done/total):0;
    if(known)snprintf(label,sizeof label,"%.0f%%",pct*100.);
    else snprintf(label,sizeof label,"%s",name?"Streaming":"");
    ui_text(u,1118,478,label,known?26:18,ORBIT_B);
    orbit_bar(u,154,526,1055,pct);
    format_byte_size(done,a,sizeof a);
    if(known)format_byte_size(total,b,sizeof b);
    snprintf(label,sizeof label,"%s%s%s",a,known?" of ":"",known?b:"");
    ui_text(u,154,550,name?label:"Select Transfers to view file history",17,ORBIT_M);
    if(known&&done<total&&rate>0){
        uint64_t eta=(uint64_t)((total-done)/rate);
        snprintf(label,sizeof label,"%llum %02llus left",(unsigned long long)(eta/60),(unsigned long long)(eta%60));
        ui_text(u,1000,550,label,17,ORBIT_M);
    }
    touch_add(124,454,1118,133,TCH_CONNECTION,10);
    const char*titles[]={"Transfers","Activity log","Diagnostics"};
    const int xs[]={129,277,447};
    for(int i=0;i<3;i++){
        ui_text(u,xs[i],610,titles[i],19,i?ORBIT_M:ORBIT_B);
        touch_add(xs[i]-6,599,144,50,TCH_CONNECTION,10+i);
    }
    ui_rect_rounded(u,129,639,78,3,1,ORBIT_B);
    cm_list_y=720;cm_max_scroll=0;
}

static void cm_draw(Ui*u){
    touch_targets_clear();
    const bool usb=g_transfer_tab==1;
    mtp_server_get_status(&g_mtp_status);usb_meter_sample(&g_mtp_status);
    const MtpServerStatus*m=&g_mtp_status;
    const bool online=usb?m->running:g_transfer_server!=NULL;
    memset(&cm_wifi,0,sizeof cm_wifi);
    if(g_transfer_server)transfer_server_get_status(g_transfer_server,&cm_wifi);
    char line[320];
    if(usb)snprintf(line,sizeof line,"USB MTP   /   %s",mtp_server_link_label(m->link_mps));
    else if(online){
        uint32_t ip=0;char addr[32]="";
        if(R_SUCCEEDED(nifmGetCurrentIpAddress(&ip))&&ip)
            snprintf(addr,sizeof addr,"   /   %u.%u.%u.%u:7777",ip&255,(ip>>8)&255,(ip>>16)&255,(ip>>24)&255);
        snprintf(line,sizeof line,"Wi-Fi   /   Local network%s%s%s",addr,ds_guest?"":"   /   Code ",ds_guest?"":cm_wifi.pair_code);
    }else strcpy(line,"Wi-Fi   /   Local network");
    orbit_shell(u,1,"Connections",line);
    cm_button(u,124,104,121,"Wi-Fi",2,1,!usb);
    cm_button(u,257,104,121,"USB",7,2,usb);
    const char*state=cm_wait!=-1?"Waiting":online?(usb&&!m->configured?"Ready":"Connected"):"Offline";
    ui_circle(u,1008,125,5,online?ORBIT_G:ORBIT_M);
    ui_text(u,1023,115,state,18,online?ORBIT_G:ORBIT_M);
    cm_button(u,1129,104,113,cm_wait!=-1?"Cancel":online?"Stop":"Start",0,3,false);
    if(!cm_expanded)cm_overview(u,usb,online,m);
    else{
    orbit_panel(u,124,168,1118,480,18,false);
    const char*tab[]={"File history","Activity log","Diagnostics","USB log"};
    for(int i=0;i<4;i++)cm_button(u,143+i*196,182,183,tab[i],0,i==3?14:10+i,cm_section==i);
    cm_button(u,1022,182,180,"Transfers",0,13,false);
    cm_list_y=241;
    int rows=(596-cm_list_y)/34;
    /* Keep the last snapshot on screen during an active MTP file. The
     * UI must not compete with the responder for SD reads. */
    bool logs_deferred=m->running&&(m->direction||m->state==ST_TRANSFER);
    if(usb||cm_section!=0){
        int key=((usb||cm_section==3)?3:0)+cm_section;
        if(!logs_deferred)cm_load_logs(usb||cm_section==3,cm_section);
        else if(cm_loaded_tab!=key){cm_log_count=0;cm_loaded_tab=-1;}
    }
    int count=(!usb&&cm_section==0)?cm_wifi.job_count+cm_archive_count:cm_log_count;
    if(cm_section==2){
        if(usb)snprintf(line,sizeof line,"USB %s / state %d / %u files to PC / %u files to SD",mtp_server_link_label(m->link_mps),m->state,m->files_to_pc,m->files_to_switch);
        else snprintf(line,sizeof line,"Port 7777 / %d active / %llu bytes received / %llu sent",cm_wifi.active_transfers,(unsigned long long)cm_wifi.bytes_recv,(unsigned long long)cm_wifi.bytes_sent);
        ui_text_truncated(u,150,cm_list_y,line,15,ORBIT_W,770);cm_list_y+=37;rows=(596-cm_list_y)/34;
        if(!usb)cm_button(u,958,cm_list_y-39,274,"Diagnostics tools",4,15,false);
    }
    if(rows<1)rows=1;
    cm_max_scroll=count>rows?count-rows:0;
    int*pos=&cm_scroll[g_transfer_tab][cm_section];if(*pos<0)*pos=0;if(*pos>cm_max_scroll)*pos=cm_max_scroll;
    if(!count)ui_text(u,150,cm_list_y+12,logs_deferred?"Logs refresh after this transfer.":"No recorded events",17,COLOR_MUTED);
    for(int i=0;i<rows&&i+*pos<count;i++){
        int idx=i+*pos,y=cm_list_y+i*34;
        ui_rect_rounded(u,143,y,1082,31,7,i%2?ORBIT_D:RGBA8(141,183,240,12));
        if(!usb&&cm_section==0){
            const TransferJobInfo*j=idx<cm_wifi.job_count?&cm_wifi.jobs[idx]:&cm_archive[idx-cm_wifi.job_count];
            int direction=history_wifi_direction(j->direction);
            ui_text(u,155,y+8,history_direction_label(direction),13,direction==HISTORY_TO_SD?COLOR_ACCENT:COLOR_GREEN);
            ui_text_truncated(u,312,y+6,j->path[0]?j->path:j->name,16,ORBIT_W,447);
            char size[48];format_byte_size(j->bytes_done,size,sizeof size);
            ui_text(u,770,y+8,size,14,COLOR_MUTED);
            if(j->active)snprintf(line,sizeof line,"%.1f MiB/s",(double)j->bps/1048576.0);
            else snprintf(line,sizeof line,"%s",j->failed?"Failed":j->done?"Completed":"Waiting");
            ui_text(u,951,y+8,line,14,j->failed?COLOR_RED:j->done?COLOR_GREEN:COLOR_TEXT);
        }else if(usb&&cm_section==0){
            const char* event=cm_logs[count-1-idx];int direction=history_usb_direction(event);
            ui_text(u,155,y+8,history_direction_label(direction),13,direction==HISTORY_TO_SD?COLOR_ACCENT:direction==HISTORY_TO_PC?COLOR_GREEN:COLOR_MUTED);
            ui_text_truncated(u,312,y+7,event,14,ORBIT_W,894);
        }else ui_text_truncated(u,155,y+7,cm_logs[count-1-idx],14,ORBIT_W,1050);
    }
    if(cm_max_scroll){
        cm_button(u,1062,594,68,"Up",0,20,false);
        cm_button(u,1139,594,87,"Down",0,21,false);
        snprintf(line,sizeof line,"%d - %d  /  %d",1+*pos,rows+*pos,count);
        ui_text(u,151,603,line,16,ORBIT_M);
    }
    }
    if(cm_wait!=-1)ui_text(u,422,116,"Waiting for active transfers to finish",16,ORBIT_M);
    if(cm_confirm){
        ui_orbit_enter(127,g_settings.animations);
        touch_targets_clear();ui_rect(u,0,0,1280,720,RGBA8(0,0,0,150));
        orbit_panel(u,312,236,656,250,24,false);
        ui_text(u,342,262,"Transfer in progress",26,COLOR_TEXT);
        if(cm_interrupt_wifi){
            ui_text(u,342,314,"Switch to USB and interrupt the Wi-Fi transfer?",18,COLOR_TEXT);
            ui_text(u,342,345,"The current transfer will stop. Incomplete files may remain.",15,COLOR_MUTED);
            cm_button(u,342,404,270,"Keep Wi-Fi  B",23,30,false);
            ui_fill_gradient(u,628,404,310,42,21,RGBA8(161,49,71,255),RGBA8(109,27,48,255));
            ui_text(u,665,416,"Stop & switch  A",17,COLOR_TEXT);
            touch_add(628,404,310,42,TCH_CONNECTION,31);
        }else{
            ui_text(u,342,318,"Change connection after the active transfer finishes?",18,COLOR_TEXT);
            ui_text(u,342,350,"The current file will not be interrupted.",16,COLOR_MUTED);
            cm_button(u,342,404,270,"Keep connection",23,30,false);
            cm_button(u,628,404,310,"Confirm change",21,31,true);
        }
    }
}
