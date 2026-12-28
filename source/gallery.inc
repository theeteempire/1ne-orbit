/* Full-width library. All controls dispatch the original store actions. */
static void gallery_button(Ui*u,int x,int y,int w,const char*label,TouchKind kind,int id,bool active){
    ui_rect_rounded(u,x,y,w,42,13,active?COLOR_ACCENT:COLOR_PANEL);
    ui_text(u,x+(w-ui_text_width(u,label,15))/2,y+12,label,15,active?pill_text_color(COLOR_ACCENT,COLOR_ACCENT):COLOR_TEXT);
    touch_add(x,y,w,42,kind,id);
}
static void gallery(Ui*u,int total,int first){
    ui_clear(u,COLOR_BACKGROUND);
    char buf[128];
    for(int j=0;j<3;j++)ui_rect_rounded(u,29+j*11,21+(2-j)*6,8,19+j*6,4,j==1?COLOR_ACCENT_ALT:COLOR_ACCENT);
    ui_text(u,76,21,"AllNROStore",25,COLOR_TEXT);
    gallery_button(u,283,14,146,"Workspace",TCH_WORKSPACE,0,false);
    gallery_button(u,440,14,115,"Transfer",TCH_TRANSFER_TOGGLE,0,false);
    gallery_button(u,566,14,106,"Settings",TCH_NAV_SETTINGS,0,false);
    gallery_button(u,826,14,122,"Details",TCH_LAYOUT,0,false);
    gallery_button(u,959,14,113,"List view",TCH_FOOTER_VIEW,0,false);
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
    ui_text_truncated(u,662,88,buf,15,COLOR_MUTED,297);
    gallery_button(u,974,77,136,"Categories",TCH_LAYOUT,1,false);
    gallery_button(u,1120,77,131,"Sort",TCH_LAYOUT,2,false);
    int lo,hi,shift=(int)lroundf(g_scroll_pixels);
    scroll_visible_slots(shift,&lo,&hi);
    ui_clip_set(u,18,128,1244,512);
    for(int slot=lo;slot<=hi;slot++){
        int id=first+slot;if(id<0||id>=total)continue;
        HbPackage*p=visible_package(id);if(!p)continue;
        int x=28+((slot%3+3)%3)*412,y=131+(int)floorf(slot/3.f)*264+shift;
        bool focus=id==g_selected,marked=is_marked(p);
        int cat=package_category_index(p);u32 tint=kCategoryColors[cat];
        ui_rect_rounded(u,x,y,398,242,22,COLOR_CARD);
        if(y+242<=128||y>=640)continue;
        ui_fill_gradient(u,x,y,398,128,21,focus?COLOR_ACCENT_DIM:COLOR_CARD_HOVER,COLOR_CARD);
        for(int j=0;j<11;j++){
            int last=0;
            for(int t=0;t<=38;t++){
                int v=61+j*4+(int)(sinf(t*.14f+cat*.63f+j*.094f)*17);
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
        if(p->stars_known){format_compact_count(p->stars,buf,sizeof buf);draw_small_star(u,x+21,y+204,RGBA8(255,202,79,255));ui_text(u,x+38,y+201,buf,14,COLOR_TEXT);}
        if(p->downloads_known){format_compact_count(p->downloads,buf,sizeof buf);draw_small_download(u,x+104,y+204,COLOR_ACCENT);ui_text(u,x+122,y+201,buf,14,COLOR_TEXT);}
        int top=y<128?128:y,bot=y+242>640?640:y+242;
        if(bot>top)touch_add(x,top,398,bot-top,TCH_ITEM,id);
        bool enabled=package_touch_installable(p);
        draw_pill(u,x+220,y+187,158,43,enabled?COLOR_ACCENT:COLOR_PANEL,enabled?COLOR_ACCENT:COLOR_PANEL,package_action_label(p),16,enabled?pill_text_color(COLOR_ACCENT,COLOR_ACCENT):COLOR_MUTED);
        if(enabled&&y+187>=128&&y+230<=640)touch_add(x+220,y+187,158,43,TCH_ITEM_ACTION,id);
    }
    ui_clip_clear(u);
    if(!total)ui_text(u,60,258,catalog_sync_active()?"Refreshing library...":"No results. Try another filter or search.",23,COLOR_TEXT);
    if(total>6){int h=512*6/total;if(h<16)h=16;ui_rect_rounded(u,1263,128+first*(512-h)/(((total-1)/6)*6),5,h,2,COLOR_ACCENT);}
    ui_text_truncated(u,28,671,g_status,15,COLOR_MUTED,440);
    gallery_button(u,480,656,126,"X  Menu",TCH_FOOTER_MENU,0,false);
    gallery_button(u,616,656,126,"Y  Mark",TCH_FOOTER_SELECT,0,false);
    gallery_button(u,752,656,148,"ZR  Delete",TCH_FOOTER_DELETE,0,false);
    gallery_button(u,910,656,164,"R  Update all",TCH_FOOTER_UPDATE_ALL,0,false);
    gallery_button(u,1084,656,167,"Versions",TCH_FOOTER_VERSIONS,0,false);
}
