/* Native NRO launcher. The Store retains orbit_library.inc unchanged. */
typedef struct { GameEntry game; char package[64]; bool update; } LauncherApp;
static LauncherApp launcher_apps[MAX_DISCOVERED_NROS];
static int launcher_count,launcher_visible[MAX_DISCOVERED_NROS],launcher_total;
static char launcher_query[128];
static bool launcher_menu,launcher_confirm,launcher_yes;
static int launcher_choice;
static const char*launcher_layouts[]={"Orbit Compact","Orbit Shelf","Orbit Flow","Orbit Focus"};
typedef struct {int index,w,h;u32*pixels;} LauncherArt;
static LauncherArt launcher_art[16];
static unsigned launcher_cache_next;
static void launcher_clear_art(void){
    for(int i=0;i<16;i++){free(launcher_art[i].pixels);launcher_art[i]=(LauncherArt){.index=-1};}
    launcher_cache_next=0;
}
static const HbPackage*launcher_package(const LauncherApp*a){
    if(!a->package[0])return NULL;
    for(int i=0;i<g_manifest.count;i++)if(!strcmp(g_manifest.items[i].name,a->package))return &g_manifest.items[i];
    return NULL;
}
static int launcher_cmp(const void*a,const void*b){return strcasecmp(((const LauncherApp*)a)->game.title,((const LauncherApp*)b)->game.title);}
static void launcher_filter(void){
    launcher_total=0;
    for(int i=0;i<launcher_count;i++)
        if(!launcher_query[0]||strcasestr(launcher_apps[i].game.title,launcher_query))launcher_visible[launcher_total++]=i;
    if(g_section_selected>=launcher_total)g_section_selected=launcher_total-1;
    if(g_section_selected<0)g_section_selected=0;
}
static void launcher_refresh(void){
    launcher_menu=launcher_confirm=false;launcher_clear_art();launcher_count=0;rebuild_nro_index();
    for(int i=0;i<g_nro_count;i++){
        const char*p=g_nro_paths[i];
        if(strstr(p,"/.runtime/")||strstr(p,"/orbit-engine/"))continue;
        LauncherApp*a=&launcher_apps[launcher_count];memset(a,0,sizeof *a);
        if(!games_read_nro(p,&a->game))continue;
        /* Match only the exact catalog installation path. Never fuzzy-match
           a similarly named application for update or deletion. */
        for(int j=0;j<g_manifest.count;j++){
            const HbPackage*pkg=&g_manifest.items[j];char expected[MAX_NRO_PATH];
            package_install_path(pkg,expected,sizeof expected);
            if(strcasecmp(p,expected)){
                char ver[64],hash[65],actual[MAX_NRO_PATH];
                if(!read_state(pkg,ver,sizeof ver,hash,sizeof hash,actual,sizeof actual,NULL,NULL)||strcasecmp(p,actual))continue;
            }
            snprintf(a->package,sizeof a->package,"%s",pkg->name);
            const InstalledState*state=package_state(pkg);
            a->update=(state&&state->update)||(!pkg->local_only&&a->game.version[0]&&version_is_newer(pkg->version,a->game.version));
            break;
        }
        launcher_count++;
    }
    qsort(launcher_apps,launcher_count,sizeof launcher_apps[0],launcher_cmp);
    launcher_filter();
}
static LauncherApp*launcher_selected(void){return launcher_total?&launcher_apps[launcher_visible[g_section_selected]]:NULL;}
static void launcher_icon(Ui*u,int index,int x,int y,int side){
    LauncherApp*a=&launcher_apps[index];LauncherArt*art=NULL;
    for(int i=0;i<16;i++)if(launcher_art[i].index==index){art=&launcher_art[i];break;}
    if(!art){
        art=&launcher_art[launcher_cache_next++%16];free(art->pixels);*art=(LauncherArt){.index=index};
        size_t len=0;unsigned char*bytes=games_embedded_art(&a->game,&len);
        if(bytes){ui_load_image_memory(bytes,len,&art->pixels,&art->w,&art->h);free(bytes);}
    }
    if(art->pixels){ui_image_rounded(u,x,y,side,side,13,art->pixels,art->w,art->h);return;}
    const HbPackage*pkg=launcher_package(a);
    const CachedIcon*ci=pkg?icon_for(pkg):NULL;
    if(ci&&ci->pixels){ui_image_rounded(u,x,y,side,side,13,ci->pixels,ci->width,ci->height);return;}
    ui_fill_gradient(u,x,y,side,side,13,RGBA8(42,101,166,255),RGBA8(13,37,75,255));
    orbit_icon(u,x+side/2-12,y+side/2-12,0,ORBIT_W);
}
static void launcher_card(Ui*u,int pos,int x,int y,int w,int h,int side){
    int index=launcher_visible[pos];LauncherApp*a=&launcher_apps[index];bool selected=pos==g_section_selected;
    orbit_panel(u,x,y,w,h,16,selected);
    launcher_icon(u,index,x+(w-side)/2,y+12,side);
    if(a->update){ui_circle(u,x+w-20,y+23,12,ORBIT_B);ui_text(u,x+w-26,y+12,"↑",18,ORBIT_D);}
    orbit_label(u,x+12,y+side+20,a->game.title,19,ORBIT_W,w-24);
    ui_text_truncated(u,x+12,y+side+46,a->game.version[0]?a->game.version:"Homebrew",14,ORBIT_M,w-24);
    touch_add(x,y,w,h,TCH_SECTION_ROW,pos);
}
static void launcher_draw(Ui*u){
    char label[144];snprintf(label,sizeof label,"Installed applications   /   %d%s",launcher_total,g_nro_count>=MAX_DISCOVERED_NROS?"+":"");
    orbit_shell(u,7,"Launcher",label);
    for(int i=0;i<4;i++)orbit_control(u,124+i*232,94,220,launcher_layouts[i],g_settings.launcher_layout==i,TCH_SECTION_ACTION,100+i);
    orbit_control(u,1052,94,190,"Refresh",false,TCH_SECTION_ACTION,104);
    LauncherApp*a=launcher_selected();
    if(!a){orbit_panel(u,124,159,1118,424,18,false);orbit_title(u,154,187,"No installed applications",27,ORBIT_W);ui_text(u,154,229,"Install homebrew from Store, then open Launcher.",19,ORBIT_M);}
    else if(g_settings.launcher_layout==0){
        int cols=g_settings.launcher_columns,first=g_section_selected/(cols*2)*(cols*2),pitch=1118/cols,w=pitch-10;
        int side=w-28;if(side>135)side=135;
        for(int j=0;j<cols*2&&first+j<launcher_total;j++)launcher_card(u,first+j,124+j%cols*pitch,149+j/cols*211,w,201,side);
    }else if(g_settings.launcher_layout==1||g_settings.launcher_layout==2){
        bool flow=g_settings.launcher_layout==2;
        for(int d=-2;d<=2;d++){
            int pos=g_section_selected+d;if(pos<0||pos>=launcher_total||!d)continue;
            int w=flow?(abs(d)==1?192:150):192,h=flow?(abs(d)==1?276:236):276;
            int x=683+d*218-w/2,y=flow?192+abs(d)*25:211;
            launcher_card(u,pos,x,y,w,h,flow?w-28:164);
        }
        launcher_card(u,g_section_selected,548,166,270,342,236);
        if(flow){ui_fill_gradient(u,558,512,250,42,12,RGBA8(59,121,174,90),RGBA8(9,17,35,0));}
        snprintf(label,sizeof label,"%d / %d",g_section_selected+1,launcher_total);ui_text(u,635,554,label,18,ORBIT_M);
    }else{
        int first=g_section_selected/7*7;
        orbit_panel(u,124,149,661,425,18,false);orbit_panel(u,801,149,441,425,18,false);
        for(int j=0;j<7&&first+j<launcher_total;j++){
            int pos=first+j,index=launcher_visible[pos],y=157+j*58;LauncherApp*b=&launcher_apps[index];
            if(pos==g_section_selected)orbit_panel(u,136,y,637,54,10,true);
            launcher_icon(u,index,146,y+6,42);orbit_label(u,203,y+9,b->game.title,19,ORBIT_W,430);
            if(b->update)ui_text(u,661,y+15,"Update",15,ORBIT_B);
            touch_add(136,y,637,54,TCH_SECTION_ROW,pos);
        }
        launcher_icon(u,launcher_visible[g_section_selected],914,166,212);
        orbit_label(u,825,397,a->game.title,25,ORBIT_W,393);
        ui_text_truncated(u,825,435,a->game.author,18,ORBIT_M,393);
        ui_text_truncated(u,825,468,a->game.version,18,ORBIT_B,393);
    }
    orbit_control(u,124,600,168,"Launch",a!=NULL,TCH_SECTION_ACTION,110);
    orbit_control(u,305,600,168,"Options",false,TCH_SECTION_ACTION,111);
    if(a&&a->update)orbit_control(u,488,600,163,"Update",false,TCH_SECTION_ACTION,112);
    if(a)orbit_danger(u,1072,600,170,"Delete",false,TCH_SECTION_ACTION,113);
    if(launcher_menu||launcher_confirm){
        touch_targets_clear();ui_rect(u,0,0,1280,720,RGBA8(0,0,0,150));orbit_panel(u,390,168,540,374,24,true);
        orbit_title(u,422,190,launcher_confirm?"Delete application?":"Launcher options",26,ORBIT_W);
        if(launcher_confirm&&a){
            orbit_label(u,422,245,a->game.title,22,ORBIT_W,474);
            if(launcher_package(a)){
                ui_text(u,422,288,"Remove this app using Store uninstall.",18,ORBIT_M);
                ui_text(u,422,318,"Its registered package files will be removed.",17,ORBIT_M);
            }else{
                ui_text(u,422,288,"Remove this exact installed NRO.",18,ORBIT_M);
                ui_text(u,422,318,"Other files stay unchanged.",17,ORBIT_M);
            }
            orbit_control(u,422,408,215,"Cancel",!launcher_yes,TCH_SECTION_ACTION,114);
            orbit_danger(u,659,408,215,"Delete",launcher_yes,TCH_SECTION_ACTION,115);
        }else{
            const char*options[]={"Search installed apps","Change layout","Refresh installed apps","Update selected app","Delete selected app"};
            int glyph[]={5,0,1,16,18};
            for(int i=0;i<5;i++){int y=241+i*53;orbit_panel(u,412,y,496,46,10,i==launcher_choice);orbit_icon(u,428,y+10,glyph[i],ORBIT_B);orbit_label(u,468,y+11,options[i],19,ORBIT_W,420);touch_add(412,y,496,46,TCH_SECTION_ACTION,120+i);}
        }
    }
}
static void launcher_search(void){
    char query[128];if(prompt_text("Find installed app","Search by application name",launcher_query,query,sizeof query)){snprintf(launcher_query,sizeof launcher_query,"%s",query);g_section_selected=0;launcher_filter();}
    draw_shop(g_ui);
}
static void launcher_set_layout(int value){
    int old=g_settings.launcher_layout;g_settings.launcher_layout=value;
    char err[128];if(settings_save(SETTINGS_PATH,&g_settings,err,sizeof err)){g_settings.launcher_layout=old;set_status("Cannot save launcher layout.");}
}
static bool launcher_protected(const LauncherApp*a){
    if(!a)return true;
    const HbPackage*p=launcher_package(a);
    return is_protected_path(a->game.path)||!strcasecmp(a->game.path,g_self_nro_path)||(p&&(p->local_only||p->protected_entry));
}
static void launcher_delete(void){
    LauncherApp*a=launcher_selected();if(!a||launcher_protected(a)){set_status("This application is protected.");return;}
    if(store_busy()){set_status("Finish Wi-Fi transfers or stop USB before deleting.");return;}
    char path[GAME_PATH];snprintf(path,sizeof path,"%s",a->game.path);
    GameEntry check;
    if(!games_read_nro(path,&check))set_status("App no longer available.");
    else {
        const HbPackage*p=launcher_package(a);
        if(p){
            char target[MAX_NRO_PATH],ver[64],hash[65],registered[MAX_NRO_PATH];
            bool known=read_state(p,ver,sizeof ver,hash,sizeof hash,registered,sizeof registered,NULL,NULL);
            if(!package_delete_target(p,target,sizeof target)||strcasecmp(target,path)||(known&&registered[0]&&strcasecmp(registered,path)))
                set_status("Uninstall path does not match the selected NRO. No files removed.");
            else {remove_package(p);launcher_refresh();}
        }else if(unlink(path))set_status("Cannot delete application: %s",strerror(errno));
        else{invalidate_visible();launcher_refresh();set_status("Application removed.");}
    }
    transfer_server_resume(g_transfer_server);
}
static void launcher_action(int action){
    LauncherApp*a=launcher_selected();
    if(action>=100&&action<104)launcher_set_layout(action-100);
    else if(action==104){launcher_refresh();set_status("Installed applications refreshed.");}
    else if(action==110&&a){
        if(!strcasecmp(a->game.path,g_self_nro_path)){g_section_view=0;return;}
        if(!envHasNextLoad()){set_status("This launch environment does not support starting another NRO.");return;}
        GameEntry check;if(!games_read_nro(a->game.path,&check)){set_status("App no longer available.");launcher_refresh();return;}
        if(store_busy()){set_status("Finish active transfers before launching.");return;}
        char args[GAME_PATH+4];snprintf(args,sizeof args,"\"%s\"",a->game.path);
        if(R_SUCCEEDED(envSetNextLoad(a->game.path,args)))g_quit=true;
        else{transfer_server_resume(g_transfer_server);set_status("Application launch rejected.");}
    }else if(action==111){launcher_menu=true;launcher_choice=0;}
    else if(action==112&&a){const HbPackage*p=launcher_package(a);if(p&&a->update){install_package(p,g_pad,NULL);launcher_refresh();}else set_status("No verified Store update for this application.");}
    else if(action==113&&a){if(launcher_protected(a))set_status("This application is protected.");else{launcher_confirm=true;launcher_yes=false;}}
}
static void launcher_input(const TouchRegion*r,u64 down,u64 nav,bool accept,bool exit){
    int action=r&&r->kind==TCH_SECTION_ACTION?r->index:-1;
    bool a=accept||(down&HidNpadButton_A),b=exit||(down&HidNpadButton_B);
    if(launcher_confirm){
        if(nav&(HidNpadButton_Left|HidNpadButton_Right))launcher_yes=!launcher_yes;
        if(action==115||(a&&launcher_yes)){launcher_confirm=false;launcher_delete();}
        else if(action==114||a||b)launcher_confirm=false;
    }else if(launcher_menu){
        if(b||down&(HidNpadButton_X|HidNpadButton_Y))launcher_menu=false;
        else if(nav&HidNpadButton_Down)launcher_choice=(launcher_choice+1)%5;
        else if(nav&HidNpadButton_Up)launcher_choice=(launcher_choice+4)%5;
        else if(a||(action>=120&&action<=124)){
            int choice=action>=120?action-120:launcher_choice;launcher_menu=false;
            if(choice==0){launcher_search();return;}
            if(choice==1)launcher_set_layout((g_settings.launcher_layout+1)%4);
            else if(choice==2)launcher_action(104);
            else if(choice==3)launcher_action(112);
            else if(choice==4)launcher_action(113);
        }
    }else if(b){g_section_view=0;draw_shop(g_ui);return;}
    else if(action>=100&&action<=113)launcher_action(action);
    else if(r&&r->kind==TCH_SECTION_ROW){if(r->index>=0&&r->index<launcher_total)g_section_selected=r->index;}
    else if(down&(HidNpadButton_X|HidNpadButton_Y))launcher_action(111);
    else if(a)launcher_action(110);
    else if(launcher_total){
        int step=g_settings.launcher_layout==0?g_settings.launcher_columns:1;
        if(nav&HidNpadButton_Left)g_section_selected--;
        else if(nav&HidNpadButton_Right)g_section_selected++;
        else if(nav&HidNpadButton_Up)g_section_selected-=step;
        else if(nav&HidNpadButton_Down)g_section_selected+=step;
        else return;
        if(g_section_selected<0)g_section_selected=0;
        if(g_section_selected>=launcher_total)g_section_selected=launcher_total-1;
    }else return;
    draw_shop(g_ui);
}
