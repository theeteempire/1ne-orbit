/* Full-width library. All controls dispatch the original store actions. */
static void density6(Ui*u,int x,int y,int n){
    for(int i=0;i<2;i++){
        int bx=x+98*i;
        orbit_panel(u,bx,y,48,44,14,false);
        ui_rect_rounded(u,bx+13,y+20,22,4,2,COLOR_TEXT);
        if(i)ui_rect_rounded(u,bx+22,y+11,4,22,2,COLOR_TEXT);
        touch_add(bx,y,48,44,TCH_LAYOUT,4+i);
    }
    char value[8];snprintf(value,sizeof value,"%d",n);
    ui_text(u,x+73-ui_text_width(u,value,18)/2,y+12,value,18,COLOR_ACCENT);
}
static void details601(Ui*u,HbPackage*p){
    orbit_panel(u,824,131,424,509,22,false);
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
    char stars[32]="–",downloads[32]="–";
    if(p->stars_known)format_compact_count(p->stars,stars,sizeof stars);
    if(p->downloads_known)format_compact_count(p->downloads,downloads,sizeof downloads);
    snprintf(line,sizeof line,"%s stars    /    %s downloads",stars,downloads);
    ui_text_truncated(u,846,305,line,15,COLOR_TEXT,380);
    if(p->activity_known){snprintf(line,sizeof line,"Activity %u/100",p->activity_score);ui_text(u,846,330,line,14,COLOR_ACCENT);}
    else ui_text(u,846,330,"Activity: no metrics yet",14,COLOR_MUTED);
    if(installed){unsigned long long when=state->updated_at?state->updated_at:state->installed_at;char date[64]="";if(when)format_installed_time(when,date,sizeof date);snprintf(line,sizeof line,"Installed %s",date);ui_text_truncated(u,846,352,line,13,COLOR_MUTED,380);}
    ui_markdown_wrap(u,846,378,p->description,15,COLOR_TEXT,380,6,21);
    ui_text_truncated(u,846,518,p->target,13,COLOR_MUTED,380);
    if(package_touch_installable(p)){
        orbit_control(u,846,542,380,package_action_label(p),true,TCH_DETAIL_INSTALL,g_selected);
    }else ui_text(u,846,556,package_action_label(p),18,ORBIT_M);
    if(installed&&!own_store_identity(p))orbit_control(u,846,590,185,"Options",false,TCH_DETAIL_DELETE,g_selected);
    orbit_control(u,1041,590,185,"Versions",false,TCH_FOOTER_VERSIONS,0);
}
static void library_row601(Ui*u,HbPackage*p,int id,int y,int w,int h){
    int x=124;bool selected=id==g_selected,marked=is_marked(p);
    orbit_panel(u,x,y,w,h-4,12,selected);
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
        int mx=x+716; if(p->stars_known){format_compact_count(p->stars,meta,sizeof meta);draw_small_star(u,mx,y+11,RGBA8(255,202,79,255));ui_text(u,mx+20,y+7,meta,14,COLOR_TEXT);}
        if(p->downloads_known){format_compact_count(p->downloads,meta,sizeof meta);draw_small_download(u,mx+100,y+11,COLOR_ACCENT);ui_text(u,mx+120,y+7,meta,14,COLOR_TEXT);}
    }else{ui_text_truncated(u,btn-114,y+8,display_version(p),13,COLOR_MUTED,105);if(p->stars_known){format_compact_count(p->stars,meta,sizeof meta);draw_small_star(u,btn-114,y+30,RGBA8(255,202,79,255));ui_text(u,btn-94,y+26,meta,13,COLOR_TEXT);}}
    if(marked)ui_circle(u,btn-12,y+h/2,4,COLOR_GREEN);
    int top=y<128?128:y,bot=y+h-4>640?640:y+h-4;if(bot>top)touch_add(x,top,w,bot-top,TCH_ITEM,id);
    int by=y+(h-42)/2-2;
    bool enabled=package_touch_installable(p);
    orbit_button(u,btn,by,142,package_action_label(p),enabled&&(selected||package_has_update(p)));
    if(enabled&&by>=128&&by+42<=640)touch_add(btn,by,142,42,TCH_ITEM_ACTION,id);
}
/* Attached to the category control. Outside taps close without selecting the card beneath. */
static void nav_draw601(Ui*u){
    ui_orbit_enter(122,g_settings.animations);
    touch_targets_clear();
    touch_add(0,0,1280,720,TCH_NAV_PICK,-1);
    int top=library_list6()?130:272,left=library_list6()?124:623;
    ui_rect(u,90,top,1190,656-top,RGBA8(2,7,17,118));
    orbit_panel(u,left,top,619,379,20,false);
    ui_fill_gradient(u,left+(library_list6()?42:229),top,85,3,1,ORBIT_G,ORBIT_B);
    const char*names[]={"All apps","Updates","Installed","Available","Favorites","Discover"};
    const int icons[]={0,1,10,3,15,9,4,12,14,7,8,2};
    for(int i=0;i<12;i++){
        int col=i%2,y=top+43+(i/2)*50+(i>=6?32:0),x=left+15+col*295;
        bool selected=i==g_sidebar_selected;
        bool applied=i<6?(g_category==CAT_ALL&&g_filter==i):g_category==CAT_SYSTEM+i-6;
        if(!i||i==6)ui_text(u,x+13,y-26,i?"Categories":"Show",16,ORBIT_M);
        if(selected)orbit_panel(u,x,y,285,45,12,true);
        orbit_icon(u,x+14,y+10,icons[i],i>=6?kCategoryColors[CAT_SYSTEM+i-6]:ORBIT_B);
        ui_text(u,x+53,y+12,i<6?names[i]:kCategoryNames[CAT_SYSTEM+i-6],18,ORBIT_W);
        if(applied)orbit_icon(u,x+242,y+10,10,ORBIT_G);
        touch_add(x,y,285,45,TCH_NAV_PICK,i);
    }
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
    /* Activity is the primary catalog quality signal; stars/downloads break ties.
     * Refreshing the catalog naturally changes the featured app. */
    int featured=-1;unsigned long long best=0,secondary=0;
    for(int i=0;i<total;i++){HbPackage*q=visible_package(i);if(!q||q->protected_entry||q->local_only||own_store_identity(q))continue;
        unsigned long long score=g_settings.featured_rank==1?(q->stars_known?q->stars:0):g_settings.featured_rank==2?(q->downloads_known?q->downloads:0):(q->activity_known?q->activity_score:0);
        unsigned long long tie=g_settings.featured_rank==1?(q->downloads_known?q->downloads:0):(q->stars_known?q->stars:0);
        if(featured<0||score>best||(score==best&&tie>secondary)){featured=i;best=score;secondary=tie;}
    }
    if(featured<0)featured=g_selected;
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
        snprintf(buf,sizeof buf,"%d apps   /   %s",total,filter_name());
        orbit_shell(u,0,"Library",buf);
        orbit_control(u,124,84,172,g_category==CAT_ALL?"All categories":kCategoryNames[g_category],false,TCH_LAYOUT,1);
        orbit_control(u,309,84,124,"Grid",false,TCH_FOOTER_VIEW,0);
        orbit_control(u,446,84,157,gallery_details?"Hide info":"Details",gallery_details,TCH_LAYOUT,0);
        density6(u,629,83,LIST_VISIBLE_COUNT);
        orbit_control(u,986,84,253,sort_name(),false,TCH_LAYOUT,2);
    }else{
        orbit_library_header(u,total);
        ui_text(u,125,238,"Browse apps",23,ORBIT_W);
        ui_text(u,327,242,"GitHub stars    /    Downloads",16,ORBIT_M);
        const char*category=g_category==CAT_ALL?(g_filter==FILTER_ALL?"All categories":filter_name()):kCategoryNames[g_category];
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
        int pitch=LIST_ROW_HEIGHT,size=LIST_VISIBLE_COUNT,w=gallery_details?685:1118;
        ui_clip_set(u,118,128,w+12,512);
        for(int slot=(int)floorf(-shift/(float)pitch);slot<(int)ceilf((512-shift)/(float)pitch);slot++){
            int id=first+slot;if(id<0||id>=total)continue;
            HbPackage*p=visible_package(id);if(p)library_row601(u,p,id,131+slot*pitch+shift,w,pitch);
        }
        ui_clip_clear(u);
        if(gallery_details)details601(u,visible_package(g_selected));
        if(total>size){int h=512*size/total;if(h<16)h=16;int x=gallery_details?814:1260;ui_rect_rounded(u,x,128+first*(512-h)/(((total-1)/size)*size),5,h,2,(COLOR_ACCENT&0xffffffu)|((u32)(store_scroll.opacity*255)<<24));touch_add(x-4,128,14,512,TCH_SCROLLBAR,0);}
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
    if(total>size){int h=ORBIT_GRID_HEIGHT*size/total;if(h<16)h=16;ui_rect_rounded(u,1252,ORBIT_GRID_TOP+first*(ORBIT_GRID_HEIGHT-h)/(((total-1)/size)*size),5,h,2,(COLOR_ACCENT&0xffffffu)|((u32)(store_scroll.opacity*255)<<24));touch_add(1246,ORBIT_GRID_TOP,19,ORBIT_GRID_HEIGHT,TCH_SCROLLBAR,0);}
    }
    if(store_scroll.dragging&&store_scroll.pull>=24){orbit_panel(u,480,library_list6()?132:ORBIT_GRID_TOP+3,320,40,12,false);ui_text(u,500,library_list6()?142:ORBIT_GRID_TOP+13,store_scroll.pull>=72?"Release to refresh":"Pull to refresh",17,ORBIT_B);}
    if(library_list6()&&!total)ui_text(u,140,258,catalog_sync_active()?"Refreshing library...":"No results",23,COLOR_TEXT);
 }
