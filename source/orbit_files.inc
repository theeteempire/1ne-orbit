static bool fm_confirm,fm_confirm_yes;
static bool fm_mark[FB_MAX],fm_menu,fm_reverse,fm_move;
static int fm_count,fm_clip_count,fm_choice;
static int fm_command(int index){
    int ids[]={1,2000+g_section_selected,2,27,23,22,3,5,36,37,6,28};
    return ids[index];
}
static float fm_top,fm_velocity;
static OrbitScroll fm_pull;
static char fm_clip[FB_MAX][256],fm_source[FB_PATH];
static void fm_reset(void){
    memset(fm_mark,0,sizeof fm_mark);fm_count=0;fm_menu=false;fm_confirm=fm_confirm_yes=false;
    fm_top=fm_velocity=0;fm_pull=(OrbitScroll){.page=-1};g_section_selected=0;fm_reverse=false;
}
static bool fm_peer_valid;
static FileBrowser fm_peer;
static void fm_swap_panes(void){
    char old[FB_PATH];
    snprintf(old,sizeof old,"%s",g_files.relative);
    snprintf(g_files.relative,sizeof g_files.relative,"%s",fm_peer.relative);
    if(fb_scan(&g_files,"sdmc:/")!=0){
        snprintf(g_files.relative,sizeof g_files.relative,"%s",old);
        fb_scan(&g_files,"sdmc:/");set_status("Folder unavailable. Refresh the SD card.");
        fm_peer.relative[0]=0;
    }else snprintf(fm_peer.relative,sizeof fm_peer.relative,"%s",old);
    fm_peer_valid=false;fm_reset();
}
#define fm_split (g_settings.file_layout==3)
#define fm_grid (g_settings.file_layout==2)
static int fm_pitch(void){return fm_grid?117:fm_split?44:g_settings.file_layout==1?49:37;}
static int fm_rows(void){return fm_grid?4:fm_split?10:g_settings.file_layout==1?9:12;}
static void fm_limit(void){
    int cols=fm_grid?4:1,rows=((int)g_files.count+cols-1)/cols;
    int max=(rows-fm_rows())*fm_pitch();
    if(fm_top>max)fm_top=max;
    if(fm_top<0)fm_top=0;
    if(g_section_selected>=(int)g_files.count)g_section_selected=(int)g_files.count-1;
    if(g_section_selected<0)g_section_selected=0;
}
static void fm_focus(void){
    fm_limit();
    int y=g_section_selected/(fm_grid?4:1)*fm_pitch();
    int end=y-(fm_rows()-1)*fm_pitch();
    if(y<fm_top)fm_top=y;
    if(end>fm_top)fm_top=end;
    fm_velocity=0;fm_pull=(OrbitScroll){.page=-1};
}
static void fm_actions(Ui*u){
    ui_orbit_enter(fm_confirm?126:125,g_settings.animations);
    touch_targets_clear();
    ui_rect(u,0,0,1280,720,RGBA8(2,6,14,145));
    touch_add(0,0,1280,720,TCH_SECTION_ACTION,28);
    const char*name=g_files.count?g_files.entries[g_section_selected].name:"Folder actions";
    if(fm_confirm){
        orbit_panel(u,318,236,644,227,22,false);
        orbit_title(u,350,264,"Delete permanently?",25,ORBIT_W);
        char summary[300];if(fm_count)snprintf(summary,sizeof summary,"%d selected items, including folder contents",fm_count);else snprintf(summary,sizeof summary,"%s%s",name,g_files.count&&g_files.entries[g_section_selected].dir?" (including contents)":"");
        ui_text_truncated(u,350,312,summary,20,ORBIT_M,580);
        ui_text(u,350,345,"This cannot be undone. Protected system paths are refused.",15,ORBIT_M);
        orbit_control(u,350,383,260,"Cancel",!fm_confirm_yes,TCH_SECTION_ACTION,28);
        orbit_danger(u,650,383,272,"Delete",fm_confirm_yes,TCH_SECTION_ACTION,29);
        return;
    }
    const char*labels[]={"Open","Select","Rename","Copy","Move","Paste","New folder","Duplicate","Extract archive","Read-only / writable","Delete permanently","Close"};
    orbit_panel(u,859,79,374,562,18,false);
    orbit_label(u,886,101,name,24,ORBIT_W,318);
    for(int i=0;i<12;i++){
        int y=144+i*40;
        if(i==fm_choice)ui_rect_rounded(u,875,y,342,38,10,RGBA8(25,70,126,255));
        ui_text(u,893,y+9,labels[i],19,i==10?RGBA8(255,131,146,255):ORBIT_W);
        touch_add(875,y,342,38,TCH_SECTION_ACTION,fm_command(i));
    }
}
static void ds_files(Ui*u){
    fm_limit();
    int mode=g_settings.file_layout;
    char text[1024];
    snprintf(text,sizeof text,"SD Card   /   %s%s%zu%s items%s",g_files.relative,
        g_files.relative[0]?"   /   ":"",g_files.count,g_files.truncated?"+":"",fm_clip_count?"   /   Clipboard ready":"");
    orbit_shell(u,2,"File manager",text);
    if(g_files.relative[0])touch_add(124,52,660,38,TCH_SECTION_ACTION,4);
    for(int i=0;i<4;i++)orbit_control(u,124+120*i,96,112,orbit_layouts[i],mode==i,TCH_SECTION_ACTION,60+i);
    orbit_control(u,628,96,139,"New folder",false,TCH_SECTION_ACTION,3);
    snprintf(text,sizeof text,"%d selected",fm_count);
    orbit_control(u,781,96,105,fm_count?text:"Select",fm_count!=0,TCH_SECTION_ACTION,26);
    orbit_storage(u,true);
    orbit_panel(u,124,153,1118,490,18,false);
    if(fm_split){
        if(!fm_peer_valid){
            if(fb_scan(&fm_peer,"sdmc:/")!=0){fm_peer.relative[0]=0;fb_scan(&fm_peer,"sdmc:/");}
            fm_peer_valid=true;
        }
        ui_rect(u,682,164,1,466,ORBIT_E);
        for(int p=0;p<2;p++){
            snprintf(text,sizeof text,"SD Card   /   %s",p?fm_peer.relative:g_files.relative);
            ui_text_truncated(u,147+559*p,165,text,18,p?ORBIT_M:ORBIT_B,510);
        }
        touch_add(694,160,536,475,TCH_SECTION_ACTION,35);
    }else if(!fm_grid){
        ui_text(u,193,165,fm_reverse?"Name   ↓":"Name   ↑",15,ORBIT_M);
        touch_add(130,155,470,34,TCH_SECTION_ACTION,21);
        ui_text(u,614,165,"Type",15,ORBIT_M);ui_text(u,804,165,"Size",15,ORBIT_M);
        ui_text(u,958,165,"Modified",15,ORBIT_M);
    }
    int top=fm_grid?166:190,pitch=fm_pitch(),cols=fm_grid?4:1,bottom=top+pitch*fm_rows();
    ui_clip_set(u,129,top,1106,bottom-top);
    for(int pane=0;pane<=(int)fm_split;pane++){
        const FileBrowser*f=pane?&fm_peer:&g_files;
        int offset=pane?0:(int)fm_top;
        if(!f->count)ui_text(u,192+558*pane,324,"This folder is empty",21,ORBIT_M);
        for(int i=offset/pitch*cols;i<(int)f->count;i++){
            int y=top+i/cols*pitch-offset;
            if(y>=bottom)break;
            const FbEntry*e=&f->entries[i];
            bool marked=!pane&&fm_mark[i],focus=!pane&&g_section_selected==i;
            int x=fm_grid?139+i%4*274:136+pane*558,w=fm_grid?262:fm_split?536:1094,h=fm_grid?105:pitch-2;
            if(focus||marked)orbit_panel(u,x,y,w,h,8,true);
            else if(fm_grid)ui_rect_rounded(u,x,y,w,h,12,RGBA8(76,120,171,29));
            else ui_rect(u,x+6,y+pitch-1,w-12,1,ORBIT_E);
            int cy=y+pitch/2;
            const char*ext=strrchr(e->name,'.');bool nro=ext&&!strcasecmp(ext,".nro"),archive=archive_is_archive(e->name),picture=ext&&(!strcasecmp(ext,".png")||!strcasecmp(ext,".jpg")||!strcasecmp(ext,".jpeg"));
            orbit_icon(u,x+(fm_grid?119:14),fm_grid?y+14:cy-12,marked?10:e->dir?2:nro?19:archive?20:picture?21:8,marked?ORBIT_G:e->dir?ORBIT_B:nro?RGBA8(148,185,255,255):archive?RGBA8(255,194,105,255):picture?ORBIT_G:ORBIT_M);
            char size[48]="—";
            if(!e->dir)format_byte_size(e->size,size,sizeof size);
            if(fm_grid){
                int tw=ui_text_width(u,e->name,18);if(tw>234)tw=234;
                orbit_label(u,x+131-tw/2,y+48,e->name,18,ORBIT_W,234);
                const char*info=e->dir?"Folder":size;
                ui_text(u,x+131-ui_text_width(u,info,15)/2,y+76,info,15,ORBIT_M);
            }else{
                orbit_label(u,x+57,cy-10,e->name,18,ORBIT_W,fm_split?296:397);
                if(fm_split)ui_text_truncated(u,x+365,cy-9,e->dir?"Folder":size,16,ORBIT_M,115);
                else{
                    char type[24]="File",date[56]="—";
                    const char*ext=strrchr(e->name,'.');
                    if(ext&&ext[1]){
                        snprintf(type,sizeof type,"%.18s",ext+1);
                        for(char*q=type;*q;q++)*q=toupper((unsigned char)*q);
                    }
                    struct tm when,now;time_t t=time(NULL);
                    if(e->modified>0&&localtime_r(&e->modified,&when)&&localtime_r(&t,&now))
                        strftime(date,sizeof date,when.tm_year==now.tm_year&&when.tm_yday==now.tm_yday?"Today, %H:%M":"%d %b %Y",&when);
                    ui_text_truncated(u,614,cy-9,e->dir?"Folder":type,17,ORBIT_M,170);
                    ui_text(u,804,cy-9,size,17,ORBIT_M);
                    ui_text(u,958,cy-9,date,17,ORBIT_M);
                }
            }
            if(!pane){
                int a=y<top?top:y,b=y+h>bottom?bottom:y+h;
                if(b>a){
                    touch_add(x,a,w-63,b-a,TCH_SECTION_ROW,i);
                    touch_add(x+w-63,a,63,b-a,TCH_SECTION_ACTION,4000+i);
                }
                for(int j=0;j<3;j++)ui_circle(u,x+w-43+j*8,fm_grid?y+23:cy,2,ORBIT_W);
            }
        }
    }
    ui_clip_clear(u);
    if(fm_menu||fm_confirm)fm_actions(u);
}
