/* Full-width library. All controls dispatch the original store actions. */
static void gallery_button(Ui*u,int x,int y,int w,const char*label,TouchKind kind,int id,bool active){
    button6(u,x,y,w,42,active?COLOR_ACCENT:COLOR_CARD_HOVER,active?COLOR_ACCENT:COLOR_PANEL);
    int k=kind==TCH_WORKSPACE?17:kind==TCH_TRANSFER_TOGGLE?13:kind==TCH_NAV_SETTINGS?6:
        kind==TCH_FOOTER_FIND?15:kind==TCH_FOOTER_DELETE?19:kind==TCH_FOOTER_SELECT?21:
        kind==TCH_FOOTER_UPDATE_ALL?20:kind==TCH_FOOTER_VERSIONS?10:kind==TCH_LAYOUT?(id==3?18:id==2?13:id==1?17:22):0;
    int font=ui_text_width(u,label,15)+46>w?13:15;
    int left=x+(w-ui_text_width(u,label,font)-38)/2;
    u32 ink=active?pill_text_color(COLOR_ACCENT,COLOR_ACCENT):COLOR_TEXT;
    ds_icon(u,left,y+5,k,active?ink:kind==TCH_FOOTER_DELETE?COLOR_RED:COLOR_ACCENT);
    ui_text(u,left+38,y+12,label,font,ink);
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
static void gallery(Ui*u,int total,int first){
    ui_fill_gradient(u,0,0,1280,720,0,COLOR_BACKGROUND_ALT,COLOR_BACKGROUND);
    char buf[128];
    for(int j=0;j<3;j++)ui_rect_rounded(u,29+j*11,21+(2-j)*6,8,19+j*6,4,j==1?COLOR_ACCENT_ALT:COLOR_ACCENT);
    ui_text(u,76,21,"AllNROStore",25,COLOR_TEXT);
    gallery_button(u,283,14,146,"Workspace",TCH_WORKSPACE,0,false);
    gallery_button(u,440,14,115,"Transfer",TCH_TRANSFER_TOGGLE,0,false);
    gallery_button(u,566,14,106,"Settings",TCH_NAV_SETTINGS,0,false);
    gallery_button(u,683,14,132,"Sync",TCH_LAYOUT,3,false);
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
    ui_text_truncated(u,662,88,buf,14,COLOR_MUTED,145);
    density6(u,818,76,rows6());
    gallery_button(u,974,77,136,"Categories",TCH_LAYOUT,1,false);
    gallery_button(u,1120,77,131,"Sort",TCH_LAYOUT,2,false);
    int lo,hi,shift=(int)lroundf(g_scroll_pixels);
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
    if(total>size){int h=512*size/total;if(h<16)h=16;ui_rect_rounded(u,1263,128+first*(512-h)/(((total-1)/size)*size),5,h,2,COLOR_ACCENT);}
    ui_text_truncated(u,28,671,g_status,15,COLOR_MUTED,440);
    gallery_button(u,480,656,126,"X  Menu",TCH_FOOTER_MENU,0,false);
    gallery_button(u,616,656,126,"Y  Mark",TCH_FOOTER_SELECT,0,false);
    gallery_button(u,752,656,148,"ZR  Delete",TCH_FOOTER_DELETE,0,false);
    gallery_button(u,910,656,164,"R  Update all",TCH_FOOTER_UPDATE_ALL,0,false);
    gallery_button(u,1084,656,167,"Versions",TCH_FOOTER_VERSIONS,0,false);
}
