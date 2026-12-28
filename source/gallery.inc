/* Full-width library. All controls dispatch the original store actions. */
static void gallery_button(Ui*u,int x,int y,int w,const char*label,TouchKind kind,int id,bool active){
    button6(u,x,y,w,42,active?COLOR_ACCENT:COLOR_CARD_HOVER,active?COLOR_ACCENT:COLOR_PANEL);
    int k=kind==TCH_WORKSPACE?17:kind==TCH_TRANSFER_TOGGLE?13:kind==TCH_NAV_SETTINGS?6:
        kind==TCH_FOOTER_FIND?15:kind==TCH_FOOTER_DELETE?19:kind==TCH_FOOTER_SELECT?21:
        kind==TCH_FOOTER_UPDATE_ALL?20:kind==TCH_FOOTER_VERSIONS?10:kind==TCH_LAYOUT?(id==3?18:id==2?13:id==1?0:22):0;
    int font=ui_text_width(u,label,15)+46>w?13:15;
    int left=x+(w-ui_text_width(u,label,font)-38)/2;
    u32 ink=active?pill_text_color(COLOR_ACCENT,COLOR_ACCENT):COLOR_TEXT;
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
    snprintf(line,sizeof line,"%s / Available %s",installed?(state->update?"Update available":"Installed"):"Not installed",display_version(p));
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
    u32 color=update?COLOR_UPDATE:COLOR_ACCENT;
    draw_pill(u,btn,y+(h-40)/2-2,142,40,enabled?color:COLOR_PANEL,enabled?(update?color:COLOR_ACCENT_ALT):COLOR_PANEL,package_action_label(p),15,enabled?pill_text_color(color,COLOR_ACCENT_ALT):COLOR_MUTED);
    int by=y+(h-40)/2-2;
    if(enabled&&by>=128&&by+40<=640)touch_add(btn,by,142,40,TCH_ITEM_ACTION,id);
}
static void nav_draw601(Ui*u){
    /* Drawer is an overlay: the library never changes layout or page size. */
    touch_targets_clear();ui_rect(u,0,0,1280,720,RGBA8(0,0,0,100));
    touch_add(0,0,1280,720,TCH_NAV_PICK,-1);
    glass6(u,32,72,418,615,23,COLOR_CARD_HOVER,COLOR_PANEL);
    ui_text(u,54,94,"Browse & shortcuts",25,COLOR_TEXT);
    const char*filters[]={"All apps","Updates","Installed","Available","Favorites","Discover"};
    int y=140;
    for(int i=0;i<6;i++){
        int x=48+(i%2)*197,ry=y+i/2*49;
        gallery_button(u,x,ry,188,filters[i],TCH_NAV_PICK,i,g_sidebar_selected==i);
    }
    y=300;ui_text(u,54,y,"Categories",18,COLOR_MUTED);y+=32;
    for(int i=CAT_SYSTEM;i<CAT_COUNT;i++){
        int j=i-CAT_SYSTEM,idx=SIDEBAR_NAV_CATEGORY_FIRST+j;
        gallery_button(u,48+j%2*197,y+j/2*49,188,kCategoryNames[i],TCH_NAV_PICK,idx,g_sidebar_selected==idx);
    }
    y=491;
    const char*shortcuts[]={"Connections","Search","Change view","Settings","Workspace","Load icons"};
    for(int i=0;i<6;i++)gallery_button(u,48+i%2*197,y+i/2*49,188,shortcuts[i],TCH_NAV_PICK,SIDEBAR_NAV_SYNC+i,g_sidebar_selected==SIDEBAR_NAV_SYNC+i);
    ui_text(u,55,655,"A Select   B Close",14,COLOR_MUTED);
}
static void gallery(Ui*u,int total,int first){
    ui_fill_gradient(u,0,0,1280,720,0,COLOR_BACKGROUND_ALT,COLOR_BACKGROUND);
    char buf[128];

    if(g_app_icon_pixels)ui_image_rounded(u,24,13,44,44,10,g_app_icon_pixels,g_app_icon_w,g_app_icon_h);
    else ds_icon(u,29,18,20,COLOR_ACCENT);
    ui_text(u,78,25,"AllNROStore",19,COLOR_TEXT);
    gallery_button(u,212,14,58,"",TCH_LAYOUT,1,false);
    gallery_button(u,283,14,146,"Workspace",TCH_WORKSPACE,0,false);
    gallery_button(u,440,14,115,"Transfer",TCH_TRANSFER_TOGGLE,0,false);
    gallery_button(u,566,14,106,"Settings",TCH_NAV_SETTINGS,0,false);
    gallery_button(u,683,14,132,"Sync",TCH_LAYOUT,3,false);
    gallery_button(u,826,14,122,gallery_details?"Hide info":"Details",TCH_LAYOUT,0,gallery_details);
    gallery_button(u,959,14,113,library_list6()?"Grid":"List view",TCH_FOOTER_VIEW,0,g_list_view);
    gallery_button(u,1083,14,168,g_search[0]?"Edit search":"Search",TCH_FOOTER_FIND,0,true);
    ui_rect(u,28,69,1224,1,COLOR_OUTLINE);
    const char* labels[]={"All apps","Installed","Updates","Favorites","Discover"};
    int filters[]={FILTER_ALL,FILTER_INSTALLED,FILTER_UPDATES,FILTER_FAVORITES,FILTER_DISCOVER};
    for(int i=0;i<5;i++){
        int x=28+123*i;bool on=g_filter==filters[i]&&g_category==CAT_ALL;
        ui_text(u,x,87,labels[i],17,on?COLOR_TEXT:COLOR_MUTED);
        if(on)ui_rect_rounded(u,x,113,ui_text_width(u,labels[i],17),3,1,COLOR_ACCENT);
        touch_add(x,73,118,46,TCH_FILTER,filters[i]);
    }
    snprintf(buf,sizeof buf,"%d apps   /   %s",total,sort_name());
    ui_text_truncated(u,650,88,buf,14,COLOR_MUTED,160);
    density6(u,818,76,library_list6()?LIST_VISIBLE_COUNT:rows6());
    gallery_button(u,974,77,136,"Categories",TCH_LAYOUT,1,false);
    gallery_button(u,1120,77,131,"Sort",TCH_LAYOUT,2,false);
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
    int lo,hi;
    int pitch=scroll_row_height(),size=rows6()*3;
    lo=3*(int)floorf(-shift/(float)pitch);hi=3*(int)ceilf((512-shift)/(float)pitch)-1;
    ui_clip_set(u,18,128,1244,512);
    for(int slot=lo;slot<=hi;slot++){
        int id=first+slot;if(id<0||id>=total)continue;
        HbPackage*p=visible_package(id);if(!p)continue;
        int x=28+((slot%3+3)%3)*412,y=131+(int)floorf(slot/3.f)*pitch+shift;
        bool focus=id==g_selected,marked=is_marked(p);
        int cat=package_category_index(p);u32 tint=kCategoryColors[cat];
        int h=rows6()==2?242:pitch-10;
        if(y+h<=128||y>=640)continue;
        ui_rect_rounded(u,x,y,398,h,19,COLOR_CARD);
        if(rows6()>2){
            bool dense=rows6()==4;
            int side=dense?68:86,tx=x+side+25;
            glass6(u,x,y,398,h,18,focus?COLOR_ACCENT_DIM:COLOR_CARD_HOVER,COLOR_CARD);
            if(focus)ui_rect_rounded_outline(u,x,y,398,h,18,2,COLOR_ACCENT);
            const CachedIcon*ic=icon_for(p);
            ui_rect_rounded(u,x+11,y+10,side,side,16,COLOR_PANEL);
            if(ic)ui_image_rounded(u,x+11,y+10,side,side,16,ic->pixels,ic->width,ic->height);
            else{char initial[2]={p->title[0],0};ui_text(u,x+11+(side-ui_text_width(u,initial,28))/2,y+side/2-5,initial,28,tint);}
            ui_text_truncated(u,tx,y+10,kCategoryNames[cat],14,tint,124);
            if(marked)ui_text(u,x+308,y+10,"Queued",14,COLOR_TEXT);
            else ui_text_truncated(u,x+273,y+10,display_version(p),13,COLOR_MUTED,110);
            ui_text_truncated(u,tx,y+(dense?29:36),p->title,dense?18:22,COLOR_TEXT,x+382-tx);
            ui_text_truncated(u,tx,y+(dense?51:65),p->author,14,COLOR_MUTED,x+382-tx);
            if(!dense)ui_rect_rounded(u,tx,y+91,66,3,1,tint);
        }else{
        ui_fill_gradient(u,x,y,398,128,21,focus?COLOR_ACCENT_DIM:COLOR_CARD_HOVER,COLOR_CARD);
        ui_rect(u,x+23,y+2,352,1,RGBA8(255,255,255,62));
        int phase=g_settings.animations&&focus?(int)(g_scroll_pixels*.08f):0;
        for(int j=0;j<11;j++){
            int last=0;
            for(int t=0;t<=38;t++){
                int v=61+j*4+(int)(sinf(t*.14f+cat*.63f+phase*.1f+j*.094f)*17);
                if(t)ui_line(u,x+122+(t-1)*7,y+last,x+122+t*7,y+v,1,j==5?tint:COLOR_OUTLINE);
                last=v;
            }
        }

        ui_rect_rounded_outline(u,x,y,398,242,22,focus?3:1,focus?COLOR_ACCENT:COLOR_OUTLINE);
        const CachedIcon*ic=icon_for(p);
        ui_rect_rounded(u,x+18,y+16,96,96,22,COLOR_PANEL);
        if(ic)ui_image_rounded(u,x+22,y+20,88,88,19,ic->pixels,ic->width,ic->height);
        else {char letter[2]={p->title[0],0};ui_text(u,x+50,y+41,letter,36,tint);}
        ui_text(u,x+134,y+18,kCategoryNames[cat],15,tint);
        if(marked)ui_text(u,x+304,y+18,"Queued",15,COLOR_TEXT);
        ui_text_truncated(u,x+20,y+122,p->title,23,COLOR_TEXT,356);
        ui_text_truncated(u,x+20,y+153,p->author,15,COLOR_MUTED,217);
        ui_text_truncated(u,x+253,y+153,display_version(p),14,COLOR_MUTED,127);
        }
        int base=y+h-(rows6()==4?47:55);
        if(p->stars_known){format_compact_count(p->stars,buf,sizeof buf);draw_small_star(u,x+21,base+17,RGBA8(255,202,79,255));ui_text(u,x+38,base+14,buf,14,COLOR_TEXT);}
        if(p->downloads_known){format_compact_count(p->downloads,buf,sizeof buf);draw_small_download(u,x+104,base+17,COLOR_ACCENT);ui_text(u,x+122,base+14,buf,14,COLOR_TEXT);}
        int top=y<128?128:y,bot=y+h>640?640:y+h;
        if(bot>top)touch_add(x,top,398,bot-top,TCH_ITEM,id);
        bool enabled=package_touch_installable(p);
        draw_pill(u,x+220,base,158,43,enabled?COLOR_ACCENT:COLOR_PANEL,enabled?COLOR_ACCENT:COLOR_PANEL,package_action_label(p),16,enabled?pill_text_color(COLOR_ACCENT,COLOR_ACCENT):COLOR_MUTED);
        if(enabled&&base>=128&&base+43<=640)touch_add(x+220,base,158,43,TCH_ITEM_ACTION,id);
    }
    ui_clip_clear(u);
    if(!total)ui_text(u,60,258,catalog_sync_active()?"Refreshing library...":"No results. Try another filter or search.",23,COLOR_TEXT);
    if(total>size){int h=512*size/total;if(h<16)h=16;ui_rect_rounded(u,1263,128+first*(512-h)/(((total-1)/size)*size),5,h,2,COLOR_ACCENT);touch_add(1253,128,19,512,TCH_SCROLLBAR,0);}
    }
    if(library_list6()&&!total)ui_text(u,60,258,catalog_sync_active()?"Refreshing library...":"No results",23,COLOR_TEXT);
    ui_text_truncated(u,28,671,g_status,15,COLOR_MUTED,440);
    gallery_button(u,480,656,126,"X  Menu",TCH_FOOTER_MENU,0,false);
    gallery_button(u,616,656,126,"Y  Mark",TCH_FOOTER_SELECT,0,false);
    gallery_button(u,752,656,148,"ZR  Delete",TCH_FOOTER_DELETE,0,false);
    gallery_button(u,910,656,164,g_update_all_pending?"Checking...":"R  Update all",TCH_FOOTER_UPDATE_ALL,0,false);
    gallery_button(u,1084,656,167,"Versions",TCH_FOOTER_VERSIONS,0,false);
}
