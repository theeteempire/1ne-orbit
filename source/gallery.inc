/* Full-width library. All controls dispatch the original store actions. */
static void gallery_button(Ui*u,int x,int y,int w,const char*label,TouchKind kind,int id,bool active){
    command_surface6(u,x,y,w,42,active);
    int k=kind==TCH_WORKSPACE?17:kind==TCH_TRANSFER_TOGGLE?13:kind==TCH_NAV_SETTINGS?6:
        kind==TCH_FOOTER_FIND?15:kind==TCH_FOOTER_DELETE?19:kind==TCH_FOOTER_SELECT?21:
        kind==TCH_FOOTER_UPDATE_ALL?20:kind==TCH_FOOTER_VERSIONS?10:kind==TCH_FOOTER_VIEW?28:kind==TCH_LAYOUT?(id==3?18:id==2?13:id==1?29:22):0;
    int font=ui_text_width(u,label,15)+46>w?13:15;
    int left=x+(w-ui_text_width(u,label,font)-38)/2;
    u32 ink=COLOR_TEXT;
    ds_icon(u,left,y+5,k,active?ink:kind==TCH_FOOTER_DELETE?COLOR_RED:COLOR_ACCENT);
    ui_text_truncated(u,left+38,y+12,label,font,ink,x+w-left-40);
    touch_add(x,y,w,42,kind,id);
}
static void density6(Ui*u,int x,int y,int n){
    for(int i=0;i<2;i++){
        int bx=x+98*i;
        button6(u,bx,y,48,44,COLOR_CARD_HOVER,COLOR_PANEL);
        ui_rect_rounded(u,bx+13,y+20,22,4,2,COLOR_TEXT);
        if(i)ui_rect_rounded(u,bx+22,y+11,4,22,2,COLOR_TEXT);
        touch_add(bx,y,48,44,TCH_LAYOUT,4+i);
    }
    char value[8];snprintf(value,sizeof value,"%d",n);
    ui_text(u,x+73-ui_text_width(u,value,18)/2,y+12,value,18,COLOR_ACCENT);
}
static void details601(Ui*u,HbPackage*p){
    glass6(u,824,131,424,509,22,COLOR_CARD_HOVER,COLOR_PANEL);
    if(!p){ui_text(u,848,160,"Select an application",23,COLOR_MUTED);return;}
    const CachedIcon*ic=icon_for(p);
    ui_rect_rounded(u,846,151,78,78,18,COLOR_BACKGROUND);
    if(ic)ui_image_rounded(u,846,151,78,78,18,ic->pixels,ic->width,ic->height);
    else{char initial[2]={p->title[0],0};ui_text(u,874,174,initial,32,COLOR_ACCENT);}
    ui_text_truncated(u,941,153,p->title,22,COLOR_TEXT,286);
    ui_text_truncated(u,941,184,p->author,16,COLOR_MUTED,286);
    ui_text_truncated(u,941,208,package_category_name(p),14,COLOR_ACCENT,286);
    const InstalledState*state=package_state(p);
    bool installed=state&&state->installed;
    char line[256];
    if(own_store_identity(p))snprintf(line,sizeof line,"Running %s / catalog %s",APP_VERSION,p->version);
    else snprintf(line,sizeof line,"%s / Available %s",installed?(state->update?"Update available":"Installed"):"Not installed",display_version(p));
    ui_text_truncated(u,846,248,line,16,installed?COLOR_GREEN:COLOR_TEXT,380);
    snprintf(line,sizeof line,"%s / %s",p->source[0]?p->source:"Curated",p->sha256[0]?"SHA-256 supplied":"No catalog digest");
    ui_text_truncated(u,846,278,line,14,COLOR_MUTED,380);
    snprintf(line,sizeof line,"Stars %s%llu  /  Downloads %s%llu",p->stars_known?"":"?",p->stars_known?p->stars:0ULL,p->downloads_known?"":"?",p->downloads_known?p->downloads:0ULL);
    ui_text_truncated(u,846,305,line,15,COLOR_TEXT,380);
    if(p->activity_known){snprintf(line,sizeof line,"Activity %u/100",p->activity_score);ui_text(u,846,330,line,14,COLOR_ACCENT);}
    else ui_text(u,846,330,"Activity: no metrics yet",14,COLOR_MUTED);
    if(installed){unsigned long long when=state->updated_at?state->updated_at:state->installed_at;char date[64]="";if(when)format_installed_time(when,date,sizeof date);snprintf(line,sizeof line,"Installed %s",date);ui_text_truncated(u,846,352,line,13,COLOR_MUTED,380);}
    ui_markdown_wrap(u,846,378,p->description,15,COLOR_TEXT,380,6,21);
    ui_text_truncated(u,846,518,p->target,13,COLOR_MUTED,380);
    if(package_touch_installable(p)){
        draw_pill(u,846,548,380,42,COLOR_ACCENT,COLOR_ACCENT_ALT,package_action_label(p),18,pill_text_color(COLOR_ACCENT,COLOR_ACCENT_ALT));
        touch_add(846,548,380,42,TCH_DETAIL_INSTALL,g_selected);
    }else ui_text(u,846,561,"Local / protected",18,COLOR_MUTED);
    if(installed){draw_pill(u,846,597,185,34,COLOR_CARD_HOVER,COLOR_PANEL,"Delete",15,COLOR_RED);touch_add(846,597,185,34,TCH_DETAIL_DELETE,g_selected);}
    draw_pill(u,1041,597,185,34,COLOR_CARD_HOVER,COLOR_PANEL,"Versions",15,COLOR_TEXT);
    touch_add(1041,597,185,34,TCH_FOOTER_VERSIONS,0);
}
static void library_row601(Ui*u,HbPackage*p,int id,int y,int w,int h){
    int x=28;bool selected=id==g_selected,marked=is_marked(p);
    glass6(u,x,y,w,h-4,12,selected?COLOR_ACCENT_DIM:COLOR_CARD_HOVER,selected?COLOR_CARD_HOVER:COLOR_PANEL);
    if(selected)ui_rect_rounded(u,x+4,y+9,4,h-22,2,COLOR_ACCENT);
    int icon=h-15;if(icon>65)icon=65;
    const CachedIcon*ic=icon_for(p);
    ui_rect_rounded(u,x+14,y+5,icon,icon,10,COLOR_BACKGROUND);
    if(ic)ui_image_rounded(u,x+14,y+5,icon,icon,10,ic->pixels,ic->width,ic->height);
    else {char initial[2]={p->title[0],0};ui_text(u,x+14+(icon-ui_text_width(u,initial,21))/2,y+5+(icon-21)/2,initial,21,COLOR_ACCENT);}
    int tx=x+icon+27,btn=x+w-153;
    int title_w=w>1000?410:btn-tx-120;
    ui_text_truncated(u,tx,y+6,p->title,h>70?21:17,COLOR_TEXT,title_w);
    ui_text_truncated(u,tx,y+(h>70?34:27),p->author,13,COLOR_MUTED,title_w);
    char meta[96];
    if(w>1000){ui_text_truncated(u,x+540,y+9,package_category_name(p),16,COLOR_ACCENT,154);ui_text_truncated(u,x+540,y+31,display_version(p),13,COLOR_MUTED,154);
        int mx=x+730; if(p->stars_known){format_compact_count(p->stars,meta,sizeof meta);draw_small_star(u,mx,y+11,RGBA8(255,202,79,255));ui_text(u,mx+20,y+7,meta,14,COLOR_TEXT);}
        if(p->downloads_known){format_compact_count(p->downloads,meta,sizeof meta);draw_small_download(u,mx+100,y+11,COLOR_ACCENT);ui_text(u,mx+120,y+7,meta,14,COLOR_TEXT);}
    }else{ui_text_truncated(u,btn-114,y+8,display_version(p),13,COLOR_MUTED,105);if(p->stars_known){format_compact_count(p->stars,meta,sizeof meta);draw_small_star(u,btn-114,y+30,RGBA8(255,202,79,255));ui_text(u,btn-94,y+26,meta,13,COLOR_TEXT);}}
    if(marked)ui_circle(u,btn-12,y+h/2,4,COLOR_GREEN);
    int top=y<128?128:y,bot=y+h-4>640?640:y+h-4;if(bot>top)touch_add(x,top,w,bot-top,TCH_ITEM,id);
    bool enabled=package_touch_installable(p),update=package_has_update(p);
    u32 color=ux_mix(COLOR_ACCENT_DIM,COLOR_ACCENT,update?55:38);
    draw_pill(u,btn,y+(h-40)/2-2,142,40,enabled?color:COLOR_CARD_HOVER,enabled?COLOR_ACCENT_DIM:COLOR_PANEL,package_action_label(p),15,enabled?COLOR_TEXT:COLOR_MUTED);
    int by=y+(h-40)/2-2;
    if(enabled&&by>=128&&by+40<=640)touch_add(btn,by,142,40,TCH_ITEM_ACTION,id);
}
static void nav_draw601(Ui*u){
    /* Drawer is an overlay: the library never changes layout or page size. */
    touch_targets_clear();ui_rect(u,0,0,1280,720,RGBA8(0,0,0,100));
    touch_add(0,0,1280,720,TCH_NAV_PICK,-1);
    glass6(u,812,119,436,576,20,COLOR_CARD_HOVER,COLOR_PANEL);
    ui_text(u,832,137,"Categories & filters",23,COLOR_TEXT);
    const char*filters[]={"All apps","Updates","Installed","Available","Favorites","Discover"};
    int y=174;
    for(int i=0;i<6;i++){
        int x=827+(i%2)*205,ry=y+i/2*49;
        gallery_button(u,x,ry,195,filters[i],TCH_NAV_PICK,i,g_sidebar_selected==i);
    }
    y=322;ui_text(u,834,y,"Categories",16,COLOR_MUTED);y+=24;
    for(int i=CAT_SYSTEM;i<CAT_COUNT;i++){
        int j=i-CAT_SYSTEM,idx=SIDEBAR_NAV_CATEGORY_FIRST+j;
        gallery_button(u,827+j%2*205,y+j/2*45,195,kCategoryNames[i],TCH_NAV_PICK,idx,g_sidebar_selected==idx);
    }
    y=506;
    const char*shortcuts[]={"Connections","Search","Change view","Settings","Workspace","Load icons"};
    for(int i=0;i<6;i++)gallery_button(u,827+i%2*205,y+i/2*44,195,shortcuts[i],TCH_NAV_PICK,SIDEBAR_NAV_SYNC+i,g_sidebar_selected==SIDEBAR_NAV_SYNC+i);
    ui_text(u,834,665,"A Select   B Close",14,COLOR_MUTED);
}
/* Exact approved Orbit Compact library: no extra toolbar or footer buttons. */
static void orbit_metric(Ui*u,int x,int y,const HbPackage*p){
    char num[40];
    draw_small_star(u,x,y+3,RGBA8(255,201,87,255));
    if(p->stars_known)format_compact_count(p->stars,num,sizeof num);else strcpy(num,"—");
    ui_text_truncated(u,x+19,y,num,16,ORBIT_W,63);
    draw_small_download(u,x+87,y+3,ORBIT_B);
    if(p->downloads_known)format_compact_count(p->downloads,num,sizeof num);else strcpy(num,"—");
    ui_text_truncated(u,x+100,y,num,16,ORBIT_W,82);
}
static void orbit_library_header(Ui*u,int total){
    char count[96];snprintf(count,sizeof count,"%d apps   /   %d categories",total,CAT_COUNT-CAT_SYSTEM);
    orbit_shell(u,0,"Library",count);
    /* One stable featured app, resolved from the visible catalog rather than a hard-coded index. */
    int featured=g_selected;
    for(int i=0;i<total;i++){HbPackage*p=visible_package(i);if(p&&!strcasecmp(p->name,"sphaira")){featured=i;break;}}
    HbPackage*p=visible_package(featured);
    ui_orbit_art(u,124,91,1118,131,18,1,COLOR_ACCENT_DIM,COLOR_PANEL);
    ui_rect_rounded_outline(u,124,91,1118,131,18,1,ORBIT_E);
    if(p){
        char cat[120];snprintf(cat,sizeof cat,"FEATURED    /    %s",package_category_name(p));
        for(char*q=cat;*q;q++)*q=(char)toupper((unsigned char)*q);
        ui_text_truncated(u,146,105,cat,14,ORBIT_B,390);
        ui_text_truncated(u,145,125,p->title,36,ORBIT_W,250);
        int tw=ui_text_width(u,p->title,36);int vx=145+tw+16;if(vx>315)vx=315;
        ui_text_truncated(u,vx,140,display_version(p),17,ORBIT_M,90);
        orbit_metric(u,148,179,p);
        if(package_touch_installable(p)){
            orbit_button(u,411,136,127,package_action_label(p),true);
            touch_add(411,136,127,42,TCH_ITEM_ACTION,featured);
        }
    }else ui_text(u,146,141,"No application selected",28,ORBIT_W);
}
static void gallery(Ui*u,int total,int first){
    ui_fill_gradient(u,0,0,1280,720,0,COLOR_BACKGROUND_ALT,COLOR_BACKGROUND);
    char buf[128];

    if(library_list6()){
    primary_header(u,0);
    /* One compact toolbar, no sync control in the touch-scroll viewport. */
    gallery_button(u,28,74,175,g_category==CAT_ALL?"All categories":kCategoryNames[g_category],TCH_LAYOUT,1,false);
    gallery_button(u,210,74,138,library_list6()?"Grid":"List view",TCH_FOOTER_VIEW,0,g_list_view);
    gallery_button(u,355,74,126,gallery_details?"Hide info":"Details",TCH_LAYOUT,0,gallery_details);
    density6(u,488,73,library_list6()?LIST_VISIBLE_COUNT:rows6());
    snprintf(buf,sizeof buf,"%d apps",total);
    ui_text_truncated(u,649,88,buf,15,COLOR_MUTED,130);
    gallery_button(u,796,74,280,sort_name(),TCH_LAYOUT,2,false);
    gallery_button(u,1084,74,165,g_filter==FILTER_ALL?"All apps":filter_name(),TCH_LAYOUT,1,g_filter!=FILTER_ALL);
    }else{
        orbit_library_header(u,total);
        ui_text(u,125,238,"Browse apps",23,ORBIT_W);
        ui_text(u,327,242,"GitHub stars    /    Downloads",16,ORBIT_M);
        const char*category=g_category==CAT_ALL?"All categories":kCategoryNames[g_category];
        ui_text_truncated(u,826,240,category,18,ORBIT_M,125);
        orbit_icon(u,952,238,13,ORBIT_B);
        touch_add(813,229,169,43,TCH_LAYOUT,1);
        ui_text(u,1023,240,"Sort apps",18,ORBIT_M);
        touch_add(1009,229,153,43,TCH_LAYOUT,2);
        orbit_icon(u,1199,237,4,ORBIT_B);
        touch_add(1183,226,59,46,TCH_LAYOUT,7);
    }
    int shift=(int)lroundf(g_scroll_pixels);
    if(library_list6()){
        int pitch=LIST_ROW_HEIGHT,size=LIST_VISIBLE_COUNT,w=gallery_details?782:1220;
        ui_clip_set(u,18,128,w+12,512);
        for(int slot=(int)floorf(-shift/(float)pitch);slot<(int)ceilf((512-shift)/(float)pitch);slot++){
            int id=first+slot;if(id<0||id>=total)continue;
            HbPackage*p=visible_package(id);if(p)library_row601(u,p,id,131+slot*pitch+shift,w,pitch);
        }
        ui_clip_clear(u);
        if(gallery_details)details601(u,visible_package(g_selected));
        if(total>size){int h=512*size/total;if(h<16)h=16;int x=gallery_details?814:1260;ui_rect_rounded(u,x,128+first*(512-h)/(((total-1)/size)*size),5,h,2,COLOR_ACCENT);touch_add(x-4,128,14,512,TCH_SCROLLBAR,0);}
    }else{
    int pitch=scroll_row_height(),size=rows6()*3;
    int lo=3*(int)floorf(-shift/(float)pitch),hi=3*(int)ceilf((ORBIT_GRID_HEIGHT-shift)/(float)pitch)-1;
    ui_clip_set(u,124,ORBIT_GRID_TOP,1120,ORBIT_GRID_HEIGHT);
    for(int slot=lo;slot<=hi;slot++){
        int id=first+slot;if(id<0||id>=total)continue;
        HbPackage*p=visible_package(id);if(!p)continue;
        int x=124+((slot%3+3)%3)*377,y=ORBIT_GRID_TOP+(int)floorf(slot/3.f)*pitch+shift;
        bool focus=id==g_selected,marked=is_marked(p);
        int h=pitch-10;if(y+h<=ORBIT_GRID_TOP||y>=ORBIT_GRID_BOTTOM)continue;
        bool dense=rows6()==4;int side=dense?58:rows6()==3?78:110;
        int iy=y+(h-side)/2,tx=x+side+26;
        orbit_panel(u,x,y,364,h,14,focus);
        const CachedIcon*ic=icon_for(p);
        if(ic)ui_image_rounded(u,x+13,iy,side,side,15,ic->pixels,ic->width,ic->height);
        else{ui_fill_gradient(u,x+13,iy,side,side,15,kCategoryColors[package_category_index(p)],COLOR_PANEL);
            char initial[2]={p->title[0],0};ui_text(u,x+13+(side-ui_text_width(u,initial,27))/2,iy+(side-27)/2,initial,27,ORBIT_W);}
        int font=dense?20:22,ty=y+(dense?9:13);
        ui_text_truncated(u,tx,ty,p->title,font,ORBIT_W,x+292-tx);
        char info[150];snprintf(info,sizeof info,"%s    /    %s",package_category_name(p),display_version(p));
        ui_text_truncated(u,tx,ty+font+5,info,15,ORBIT_M,x+299-tx);
        orbit_metric(u,tx,y+h-28,p);
        if(marked)ui_circle(u,x+348,y+10,4,ORBIT_G);
        int top=y<ORBIT_GRID_TOP?ORBIT_GRID_TOP:y,bot=y+h>ORBIT_GRID_BOTTOM?ORBIT_GRID_BOTTOM:y+h;
        if(bot>top)touch_add(x,top,364,bot-top,TCH_ITEM,id);
        int bx=x+318,by=y+(h-24)/2;
        const InstalledState*state=package_state(p);
        bool installed=state&&state->installed&&!package_has_update(p);
        bool enabled=package_touch_installable(p);
        if(installed)orbit_icon(u,bx,by,10,ORBIT_G);
        else if(enabled)orbit_icon(u,bx,by,3,ORBIT_B);
        else ui_text(u,x+292,by+3,package_reference_label(p),15,ORBIT_B);
        if(enabled&&!installed&&by>=ORBIT_GRID_TOP&&by+24<=ORBIT_GRID_BOTTOM)
            touch_add(x+302,y+(h-46)/2,60,46,TCH_ITEM_ACTION,id);
    }
    ui_clip_clear(u);
    if(!total)ui_text(u,140,310,catalog_sync_active()?"Refreshing library...":"No results. Try another filter or search.",23,COLOR_TEXT);
    if(total>size){int h=ORBIT_GRID_HEIGHT*size/total;if(h<16)h=16;ui_rect_rounded(u,1252,ORBIT_GRID_TOP+first*(ORBIT_GRID_HEIGHT-h)/(((total-1)/size)*size),5,h,2,COLOR_ACCENT);touch_add(1246,ORBIT_GRID_TOP,19,ORBIT_GRID_HEIGHT,TCH_SCROLLBAR,0);}
    }
    if(library_list6()&&!total)ui_text(u,60,258,catalog_sync_active()?"Refreshing library...":"No results",23,COLOR_TEXT);
    if(!library_list6()){
        touch_add(828,662,145,47,TCH_FOOTER_MENU,0);
        touch_add(1088,662,146,47,TCH_FOOTER_INSTALL,0);
        return;
    }
    if(g_settings.navigation_layout==2){
        glass6(u,18,650,1244,58,14,COLOR_CARD_HOVER,COLOR_PANEL);
        primary_tabs(u,30,658,0);
        primary_chip(u,550,658,138,"Settings",6,3,false);
        primary_chip(u,696,658,136,"Updates",20,4,false);
        gallery_button(u,840,658,132,"Menu",TCH_FOOTER_MENU,0,false);
        gallery_button(u,980,658,123,"Mark",TCH_FOOTER_SELECT,0,false);
        gallery_button(u,1111,658,137,"Delete",TCH_FOOTER_DELETE,0,false);
        return;
    }
    ui_text_truncated(u,28,671,g_status,15,COLOR_MUTED,440);
    gallery_button(u,480,656,126,"X  Menu",TCH_FOOTER_MENU,0,false);
    gallery_button(u,616,656,126,"Y  Mark",TCH_FOOTER_SELECT,0,false);
    gallery_button(u,752,656,148,"ZR  Delete",TCH_FOOTER_DELETE,0,false);
    gallery_button(u,910,656,164,g_update_all_pending?"Checking...":"R  Update all",TCH_FOOTER_UPDATE_ALL,0,false);
    gallery_button(u,1084,656,167,"Versions",TCH_FOOTER_VERSIONS,0,false);
}
