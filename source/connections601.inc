#include "transfer_history.h"
/* Shared connection screen. UI snapshots only; the MTP and HTTP engines
 * remain responsible for their own I/O, counters and failure recovery. */
static TransferServerStatus cm_wifi;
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
    g_show_transfer_panel=true;g_sidebar_focus=false;g_workspace_view=0;
    g_scroll_settling=false;g_scroll_velocity=0;
    if(activate)cm_request(tab);
    else g_transfer_tab=mtp_server_running()?1:g_transfer_server?0:tab;
}
static void cm_button(Ui*u,int x,int y,int w,const char*label,int glyph,int action,bool selected){
    u32 ink=COLOR_TEXT;
    command_surface6(u,x,y,w,42,selected);
    ds_icon(u,x+10,y+5,glyph,selected?ink:COLOR_ACCENT);
    ui_text_truncated(u,x+49,y+12,label,16,ink,w-56);
    touch_add(x,y,w,42,TCH_CONNECTION,action);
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
static void cm_progress(Ui*u,int x,int y,int w,const char*name,uint64_t done,uint64_t total,double rate,const char*direction){
    char label[144],a[40],b[40];
    ui_text_truncated(u,x,y+1,name,19,COLOR_TEXT,w-375);
    format_byte_size(done,a,sizeof a);
    if(total&&total!=UINT64_MAX)format_byte_size(total,b,sizeof b);else snprintf(b,sizeof b,"unknown");
    double frac=total&&total!=UINT64_MAX?(double)done/(double)total:0;
    if(frac>1)frac=1;if(frac<0)frac=0;
    snprintf(label,sizeof label,"%s  /  %s  %s",a,b,direction);
    ui_text_truncated(u,x+w-360,y+3,label,15,COLOR_MUTED,360);
    ui_rect_rounded(u,x,y+34,w-188,9,4,COLOR_BACKGROUND);
    if(frac>0)ui_fill_gradient(u,x,y+34,(int)((w-188)*frac),9,4,COLOR_ACCENT,COLOR_ACCENT_ALT);
    if(total&&total!=UINT64_MAX){
        if(rate>65536&&done<total){uint64_t eta=(uint64_t)((total-done)/rate);snprintf(label,sizeof label,"%.0f%%  /  %llum %02llus",frac*100,(unsigned long long)(eta/60),(unsigned long long)(eta%60));}
        else snprintf(label,sizeof label,"%.0f%%",frac*100);
    }else snprintf(label,sizeof label,"Streaming");
    ui_text(u,x+w-174,y+28,label,15,COLOR_TEXT);
}
static void cm_draw(Ui*u){
    touch_targets_clear();ui_fill_gradient(u,0,0,1280,720,0,COLOR_BACKGROUND_ALT,COLOR_BACKGROUND);
    bool usb=g_transfer_tab==1;
    mtp_server_get_status(&g_mtp_status);usb_meter_sample(&g_mtp_status);
    bool online=usb?g_mtp_status.running:g_transfer_server!=NULL;
    const MtpServerStatus*m=&g_mtp_status;
    memset(&cm_wifi,0,sizeof cm_wifi);if(g_transfer_server)transfer_server_get_status(g_transfer_server,&cm_wifi);

    char line[320];
    primary_header(u,1);
    cm_button(u,32,65,194,"Wi-Fi  7777",2,1,!usb);
    cm_button(u,238,65,194,"USB / MTP",7,2,usb);
    ui_circle(u,454,87,5,online?COLOR_GREEN:COLOR_MUTED);
    if(usb)snprintf(line,sizeof line,"%s / %s",online?(m->configured?"Connected":"Waiting for PC"):"Offline",mtp_server_link_label(m->link_mps));
    else{
        uint32_t ip=0;char addr[32]="0.0.0.0";
        if(R_SUCCEEDED(nifmGetCurrentIpAddress(&ip))&&ip)snprintf(addr,sizeof addr,"%u.%u.%u.%u",ip&255,(ip>>8)&255,(ip>>16)&255,(ip>>24)&255);
        snprintf(line,sizeof line,"%s:%u  %s%s",addr,7777u,online?(ds_guest?"Open LAN":"Code "):"Offline",online&&!ds_guest?cm_wifi.pair_code:"");
    }
    ui_text_truncated(u,466,79,line,17,COLOR_TEXT,385);
    cm_button(u,860,65,211,"Settings",6,4,false);
    cm_button(u,1084,65,164,cm_wait!=-1?"Cancel wait":online?"Stop":"Start",online?21:3,3,false);
    double rate=usb?(online?g_usb_meter.bps:0):(online?cm_wifi.speed_bps:0);
    int top=117;
    if(!cm_expanded){
        glass6(u,24,top,1232,128,16,COLOR_CARD_HOVER,COLOR_PANEL);
        ui_text(u,52,top+9,"LIVE TRANSFER SPEED",15,COLOR_MUTED);
        snprintf(line,sizeof line,"%.1f",rate/1048576.0);
        ui_text(u,52,top+32,line,44,COLOR_TEXT);
        ui_text(u,52+ui_text_width(u,line,44)+12,top+53,"MiB/s",16,COLOR_ACCENT);
        double avg=0,peak=0;int samples=usb?g_usb_meter.count:cm_wifi.hist_count;
        for(int i=0;i<samples;i++){double v=usb?g_usb_meter.history[(g_usb_meter.head+USB_HISTORY_SAMPLES-samples+i)%USB_HISTORY_SAMPLES]:1000.0*((uint64_t)cm_wifi.hist_up[i]+cm_wifi.hist_down[i]);avg+=v;if(v>peak)peak=v;}
        if(samples)avg/=samples;
        snprintf(line,sizeof line,"Avg %.1f  /  Peak %.1f MiB/s",avg/1048576.0,peak/1048576.0);
        ui_text(u,52,top+85,line,14,COLOR_MUTED);
        ui_text(u,1090,top+10,online?(usb?(m->direction?"Transferring":"Ready"):(cm_wifi.active_transfers?"Transferring":"Listening")):"Stopped",15,online?COLOR_GREEN:COLOR_MUTED);
        int gx=313,gy=top+29,gw=926,gh=83,slots=usb?USB_HISTORY_SAMPLES:TS_HIST;
        ui_rect_rounded(u,gx,gy,gw,gh,8,COLOR_BACKGROUND);
        for(int i=1;i<4;i++)ui_rect(u,gx,gy+gh*i/4,gw,1,RGBA8(155,182,222,22));
        double scale=peak>(usb?1048576.0:5120000.0)?peak:(usb?1048576.0:5120000.0);
        for(int i=0;i<samples;i++){
            int slot=slots-samples+i,bx=gx+slot*gw/slots+2,bw=(slot+1)*gw/slots-slot*gw/slots-3;
            double down=usb?g_usb_meter.history[(g_usb_meter.head+USB_HISTORY_SAMPLES-samples+i)%USB_HISTORY_SAMPLES]:1000.0*cm_wifi.hist_down[i];
            double up=usb?0:1000.0*cm_wifi.hist_up[i];
            int hd=(int)(down/scale*(gh-8)),hu=(int)(up/scale*(gh-8));
            int t=slots>1?slot*100/(slots-1):0;
            u32 lo=t<50?ux_mix(RGBA8(4,187,190,255),RGBA8(0,118,231,255),t*2):ux_mix(RGBA8(0,118,231,255),RGBA8(62,61,218,255),(t-50)*2);
            u32 hi=t<50?ux_mix(RGBA8(46,251,238,255),RGBA8(43,211,255,255),t*2):ux_mix(RGBA8(43,211,255,255),RGBA8(152,160,255,255),(t-50)*2);
            if(hd>0&&bw>0){ui_fill_gradient(u,bx,gy+gh-4-hd,bw,hd,hd>4&&bw>4?2:0,hi,lo);
                if(hd>7&&bw>3)ui_rect(u,bx+1,gy+gh-4-hd+2,bw-2,1,ux_mix(hi,COLOR_TEXT,36));}
            if(hu>0&&bw>0){ui_fill_gradient(u,bx,gy+gh-4-hd-hu,bw,hu,hu>4&&bw>4?2:0,ux_mix(hi,COLOR_TEXT,26),ux_mix(lo,hi,28));
                if(hu>7&&bw>3)ui_rect(u,bx+1,gy+gh-4-hd-hu+2,bw-2,1,ux_mix(hi,COLOR_TEXT,52));}
        }
        glass6(u,24,255,1232,75,16,COLOR_CARD_HOVER,COLOR_PANEL);
        ui_text(u,52,261,"CURRENT TRANSFER",12,COLOR_MUTED);
        bool moving=false;
        if(usb&&online&&m->direction){cm_progress(u,52,278,1176,m->name,m->done,m->total,rate,m->direction==1?"To PC":m->direction==2?"To SD":"Copy");moving=true;}
        if(!usb&&online)for(int i=0;i<cm_wifi.job_count;i++){TransferJobInfo*j=&cm_wifi.jobs[i];if(j->active){cm_progress(u,52,278,1176,j->path[0]?j->path:j->name,j->bytes_done,j->bytes_total,j->bps,j->direction?"To SD":"To PC");moving=true;break;}}
        if(!moving)ui_text(u,52,289,"No file in progress",20,COLOR_TEXT);
    }
    int ly=cm_expanded?117:341;
    glass6(u,32,ly,1216,666-ly,19,COLOR_CARD_HOVER,COLOR_PANEL);
    cm_button(u,48,ly+9,184,"File history",0,10,cm_section==0);
    cm_button(u,243,ly+9,196,"Diagnostics",4,12,cm_section==2);
    cm_button(u,450,ly+9,180,"USB",7,14,cm_section==3);
    cm_button(u,642,ly+9,160,"Logs",0,11,cm_section==1);
    cm_button(u,1045,ly+9,187,cm_expanded?"Collapse":"Expand",22,13,false);
    cm_list_y=ly+62;
    int rows=(654-cm_list_y)/34;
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
        ui_text_truncated(u,50,cm_list_y,line,15,COLOR_TEXT,1000);cm_list_y+=37;rows=(654-cm_list_y)/34;
        if(!usb)cm_button(u,958,cm_list_y-39,274,"Diagnostics tools",4,15,false);
    }
    if(rows<1)rows=1;
    cm_max_scroll=count>rows?count-rows:0;
    int*pos=&cm_scroll[g_transfer_tab][cm_section];if(*pos<0)*pos=0;if(*pos>cm_max_scroll)*pos=cm_max_scroll;
    if(!count)ui_text(u,52,cm_list_y+12,logs_deferred?"Logs refresh after this transfer.":"No recorded events",17,COLOR_MUTED);
    for(int i=0;i<rows&&i+*pos<count;i++){
        int idx=i+*pos,y=cm_list_y+i*34;
        ui_rect_rounded(u,48,y,1128,31,7,i%2?COLOR_CARD:COLOR_PANEL);
        if(!usb&&cm_section==0){
            const TransferJobInfo*j=idx<cm_wifi.job_count?&cm_wifi.jobs[idx]:&cm_archive[idx-cm_wifi.job_count];
            int direction=history_wifi_direction(j->direction);
            ui_text(u,61,y+8,history_direction_label(direction),13,direction==HISTORY_TO_SD?COLOR_ACCENT:COLOR_GREEN);
            ui_text_truncated(u,225,y+6,j->path[0]?j->path:j->name,16,COLOR_TEXT,530);
            char size[48];format_byte_size(j->bytes_done,size,sizeof size);
            ui_text(u,770,y+8,size,14,COLOR_MUTED);
            if(j->active)snprintf(line,sizeof line,"%.1f MiB/s",(double)j->bps/1048576.0);
            else snprintf(line,sizeof line,"%s",j->failed?"Failed":j->done?"Completed":"Waiting");
            ui_text(u,951,y+8,line,14,j->failed?COLOR_RED:j->done?COLOR_GREEN:COLOR_TEXT);
        }else if(usb&&cm_section==0){
            const char* event=cm_logs[count-1-idx];int direction=history_usb_direction(event);
            ui_text(u,61,y+8,history_direction_label(direction),13,direction==HISTORY_TO_SD?COLOR_ACCENT:direction==HISTORY_TO_PC?COLOR_GREEN:COLOR_MUTED);
            ui_text_truncated(u,225,y+7,event,14,COLOR_TEXT,935);
        }else ui_text_truncated(u,61,y+7,cm_logs[count-1-idx],14,COLOR_TEXT,1090);
    }
    int track_y=cm_list_y+36,track_h=654-cm_list_y-72;if(track_h<10)track_h=10;
    cm_button(u,1185,cm_list_y-4,48,"",25,20,false);
    cm_button(u,1185,612,48,"",26,21,false);
    ui_rect_rounded(u,1206,track_y,7,track_h,3,COLOR_BACKGROUND);
    int thumb=cm_max_scroll?track_h*rows/(count?count:1):track_h;if(thumb<9)thumb=9;
    ui_rect_rounded(u,1206,track_y+(cm_max_scroll?(track_h-thumb)*(*pos)/cm_max_scroll:0),7,thumb,3,COLOR_ACCENT);
    touch_add(1185,track_y,49,track_h,TCH_CONNECTION,22);
    ui_text_truncated(u,32,680,cm_wait!=-1?"Switch queued: waiting for current transfers to finish.":g_status,15,COLOR_MUTED,850);
    ui_text(u,919,680,"ZL/ZR  Switch     -  Screen off",15,COLOR_MUTED);
    if(cm_confirm){
        touch_targets_clear();ui_rect(u,0,0,1280,720,RGBA8(0,0,0,150));
        glass6(u,312,236,656,250,24,COLOR_CARD_HOVER,COLOR_PANEL);
        ui_text(u,342,262,"Transfer in progress",26,COLOR_TEXT);
        if(cm_interrupt_wifi){
            ui_text(u,342,314,"Switch to USB and interrupt the Wi-Fi transfer?",18,COLOR_TEXT);
            ui_text(u,342,345,"The current transfer will stop. Incomplete files may remain.",15,COLOR_MUTED);
            cm_button(u,342,404,270,"Keep Wi-Fi  B",23,30,false);
            button6(u,628,404,310,42,RGBA8(161,49,71,255),RGBA8(109,27,48,255));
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
