/* Real queue entries, in the same order used by the installer. */
static HbPackage* queue_package(const char*name);
static int available_update_count(void);
static HbPackage* orbit_download_at(bool marked,int index){
    if(index<0)return NULL;
    if(marked&&orbit_batch)return index<orbit_batch->count?queue_package(orbit_batch->names[index]):NULL;
    if(marked)return index<g_marked_count?queue_package(g_marked[index]):NULL;
    for(int i=0;i<g_manifest.count;i++){
        HbPackage*p=&g_manifest.items[i];
        if(!p->local_only&&!p->protected_entry&&package_has_update(p)&&!index--)return p;
    }
    return NULL;
}
static void orbit_tile(Ui*u,int x,int y,const HbPackage*p,int index){
    const CachedIcon*ic=p?icon_for(p):NULL;
    if(ic)ui_image_rounded(u,x,y,58,58,15,ic->pixels,ic->width,ic->height);
    else{
        const u32 colors[]={RGBA8(55,224,241,255),RGBA8(174,132,255,255),RGBA8(255,154,89,255)};
        u32 top=colors[index%3];
        ui_fill_gradient(u,x,y,58,58,15,top,ux_mix(top,ORBIT_D,59));
        orbit_icon(u,x+17,y+17,index?index%2?0:8:1,ORBIT_W);
    }
}
static void orbit_downloads(Ui*u,bool marked,bool running,const char*title,const char*step,const char*metric,int percent,bool cancel){
    int count=running?(g_batch_active?g_batch_total:1):marked?g_marked_count:available_update_count();
    int current=running&&g_batch_active?g_batch_index-1:0;
    int next=count>current?count-current-1:0;
    char s[120];
    snprintf(s,sizeof s,"%s   /   %d item%s",marked?"Install queue":"Application updates",count,count==1?"":"s");
    orbit_shell(u,3,"Downloads",s);
    if(running)touch_targets_clear(); /* A blocking installer accepts Cancel only. */
    orbit_panel(u,124,104,1118,201,18,false);
    HbPackage*first=running&&!g_batch_active?NULL:orbit_download_at(marked,current);
    orbit_tile(u,154,134,first,0);
    const char*name=title?title:first?first->title:marked?(count?g_marked[0]:"Queue is empty"):"No pending updates";
    orbit_label(u,233,135,name,26,ORBIT_W,782);
    const char*state=step?step:g_update_all_pending?"Checking for updates":count?marked?"Ready to install":"Ready to update":marked?"Queue apps from Options":"Check the catalog for updates";
    ui_text_truncated(u,234,172,state,18,ORBIT_M,782);
    if(!running){
        orbit_control(u,1042,139,166,marked?"Install queue":count?"Update all":"Check now",true,TCH_SECTION_ACTION,marked?1:count?52:51);
        touch_add(138,116,866,91,TCH_SECTION_ACTION,marked?1:53);
    }else if(cancel)orbit_control(u,1042,139,166,"Cancel",false,TCH_PROGRESS_CANCEL,0);
    orbit_bar(u,155,224,1050,percent/100.);
    char catalog_status[128];
    char synced[32]="";if(g_catalog_last_sync){struct tm*tm=localtime(&g_catalog_last_sync);if(tm)strftime(synced,sizeof synced," / synced %H:%M",tm);}
    snprintf(catalog_status,sizeof catalog_status,"Catalog v%s / %s / %d pending%s",g_catalog_version,g_catalog_date,available_update_count(),g_bootstrap_used?" (bundled)":synced);
    ui_text_truncated(u,155,254,metric&&metric[0]?metric:running?"In progress":marked?"Queue ready":catalog_status,18,ORBIT_M,940);
    if(percent>=0){snprintf(s,sizeof s,"%d%%",percent);orbit_title(u,1146,251,s,23,ORBIT_B);}
    orbit_title(u,125,343,"Up next",26,ORBIT_W);
    snprintf(s,sizeof s,"%d app%s queued",next,next==1?"":"s");
    ui_text(u,1030,350,s,17,ORBIT_M);
    orbit_panel(u,124,398,1118,192,18,false);
    if(!next)ui_text(u,154,480,"No other downloads",19,ORBIT_M);
    int offset=running?0:g_section_selected>1?g_section_selected-2:0;
    for(int j=0;j<2&&j+offset<next;j++){
        int id=current+1+j+offset,y=414+81*j;
        HbPackage*p=orbit_download_at(marked,id);
        if(!running&&id==g_section_selected)orbit_panel(u,134,y,1098,77,13,true);
        orbit_tile(u,145,y+9,p,j+1);
        orbit_label(u,224,y+13,p?p->title:marked&&id<g_marked_count?g_marked[id]:"Unavailable",21,ORBIT_W,727);
        ui_text_truncated(u,224,y+43,p?package_category_name(p):"Not in catalog",17,ORBIT_M,727);
        ui_text(u,1000,y+26,"Queued",18,ORBIT_B);
        ui_rect(u,147,y+76,1068,1,ORBIT_E);
        if(!running)touch_add(134,y,1098,77,TCH_SECTION_ROW,id);
    }
    if(!running&&marked){
        orbit_control(u,124,604,150,"Updates",false,TCH_SECTION_TAB,5);
        if(count)orbit_control(u,285,604,168,"Remove item",false,TCH_SECTION_ACTION,2);
    }else if(!running&&g_marked_count){
        snprintf(s,sizeof s,"Install queue (%d)",g_marked_count);
        orbit_control(u,124,604,216,s,false,TCH_SECTION_TAB,1);
    }
    if(!running&&!marked&&count)orbit_control(u,1042,604,166,"Check now",false,TCH_SECTION_ACTION,51);
}
static void orbit_diagnostics(Ui*u){
    char catalog[80],timing[80]="Not measured";
    MtpServerStatus m={0};mtp_server_get_status(&m);
    snprintf(catalog,sizeof catalog,"%d applications",g_manifest.count);
    float avg,p95,max;if(ui_frame_stats(u,&avg,&p95,&max))snprintf(timing,sizeof timing,"%.1f avg / %.1f p95 / %.1f max ms",avg,p95,max);
    orbit_shell(u,5,"Diagnostics","Device and connection status");
    orbit_panel(u,124,110,1118,516,18,false);
    const int icons[]={7,1,2,3,6};
    const char*names[]={"Wi-Fi","USB MTP","SD Card","Catalog","Display"};
    const char*notes[]={"Local network",m.direction?"Active transfer":"No active transfer","",catalog,"Last frame draw time"};
    const char*state[]={g_network_ready?"Connected":"Offline",m.direction?"Transferring":m.configured?"Connected":"Idle","",catalog_sync_active()?"Refreshing":g_manifest.count?"Loaded":"Empty",timing};
    for(int i=0;i<5;i++){
        int y=126+i*81;
        orbit_icon(u,163,y+26,icons[i],ORBIT_B);
        orbit_title(u,224,y+13,names[i],21,ORBIT_W);
        if(i==2)orbit_storage(u,false);
        else{ui_text(u,224,y+43,notes[i],17,ORBIT_M);ui_text(u,1000,y+26,state[i],18,ORBIT_B);}
        ui_rect(u,147,y+76,1068,1,ORBIT_E);
        touch_add(146,y,1070,76,TCH_PRIMARY,(int[]){1,1,2,4,3}[i]);
    }
    orbit_control(u,152,555,155,"Refresh",!g_section_selected,TCH_SECTION_ACTION,1);
    orbit_control(u,323,555,150,"View log",g_section_selected!=0,TCH_SECTION_ACTION,2);
}
