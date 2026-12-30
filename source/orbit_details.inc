/* The Library stays visible behind this modal. Only the drawer receives input. */
static void orbit_details(Ui*u,HbPackage*p,int selected,bool favorite){
    touch_targets_clear();
    touch_add(0,0,1280,720,TCH_CONTEXT_CLOSE,0);
    ui_rect(u,0,0,1280,720,RGBA8(2,6,14,180));
    orbit_panel(u,702,20,556,680,18,false);
    touch_add(702,20,556,680,TCH_NONE,0);
    const CachedIcon*ic=icon_for(p);
    if(ic)ui_image_rounded(u,740,63,58,58,15,ic->pixels,ic->width,ic->height);
    else{
        ui_fill_gradient(u,740,63,58,58,15,RGBA8(174,132,255,255),RGBA8(76,41,176,255));
        orbit_icon(u,757,80,0,ORBIT_W);
    }
    orbit_label(u,821,65,p->title,32,ORBIT_W,400);
    char line[512],category[96],path[512],stars[32]="–",downloads[32]="–";
    snprintf(line,sizeof line,"%s   /   %s",p->author[0]?p->author:"Unknown",display_version(p));
    ui_text_truncated(u,823,103,line,18,ORBIT_M,395);
    snprintf(category,sizeof category,"%s",package_category_name(p));
    for(char*q=category;*q;q++)*q=(char)toupper((unsigned char)*q);
    orbit_label(u,740,171,category,19,ORBIT_B,478);
    ui_markdown_wrap(u,740,210,p->description[0]?p->description:p->title,21,ORBIT_W,475,2,24);
    ui_text(u,740,265,"GitHub activity",19,ORBIT_M);
    if(p->stars_known)format_compact_count(p->stars,stars,sizeof stars);
    if(p->downloads_known)format_compact_count(p->downloads,downloads,sizeof downloads);
    snprintf(line,sizeof line,"%s stars     %s downloads",stars,downloads);
    orbit_label(u,740,294,line,25,ORBIT_W,477);
    ui_rect(u,740,363,480,1,ORBIT_E);
    ui_text(u,740,393,p->local_only?"Project":"Install location",19,ORBIT_M);
    if(p->local_only)snprintf(path,sizeof path,"%s",p->url);
    else package_install_path(p,path,sizeof path);
    if(!strncmp(path,"sdmc:/",6))snprintf(line,sizeof line,"SD Card   /   %.480s",path+6);
    else snprintf(line,sizeof line,"%s",path);
    ui_markdown_wrap(u,740,426,line,20,ORBIT_W,474,3,25);
    if(selected<2){
        if(is_installed(p)&&!p->protected_entry&&!p->local_only&&!own_store_identity(p))orbit_danger(u,740,526,207,"Y  Delete app",false,TCH_CONTEXT,4);
        if(package_touch_installable(p))
            orbit_control(u,740,580,207,package_action_label(p),!selected,TCH_CONTEXT,0);
        else orbit_button(u,740,580,207,package_action_label(p),false);
        orbit_control(u,961,580,205,"Versions",selected==1,TCH_CONTEXT,1);
    }else{
        const char*actions[]={is_marked(p)?"Unmark":"Mark",favorite?"Unfavorite":"Favorite","Remove"};
        for(int i=0;i<3;i++){if(i==2)orbit_danger(u,740+162*i,580,152,"Delete app",selected==i+2,TCH_CONTEXT,i+2);else orbit_control(u,740+162*i,580,152,actions[i],selected==i+2,TCH_CONTEXT,i+2);}
    }
    ui_circle(u,751,661,11,RGBA8(195,211,233,255));ui_text(u,746,653,"B",15,ORBIT_D);
    ui_text(u,770,651,"Close",18,ORBIT_M);touch_add(730,640,136,42,TCH_CONTEXT_CLOSE,0);
    ui_circle(u,975,661,11,RGBA8(195,211,233,255));ui_text(u,970,653,"X",15,ORBIT_D);
    ui_text(u,994,651,selected<2?"Options":"Details",18,ORBIT_M);touch_add(951,640,191,42,TCH_CONTEXT,5);
}
