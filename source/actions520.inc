static void ds_activate(int a){
    if(a==20){
        g_workspace_view=0;ds_advanced=false;g_settings_screen=true;g_setting_row=0;draw_settings(g_ui);return;
    }
    if(a==10||a==11||a==14){workspace_open(a==10?1:a==11?2:3);return;}
    g_workspace_view=0;
    if(a==15){
        g_filter=FILTER_ALL;g_category=CAT_ALL;g_selected=g_scroll_page=0;
        g_sidebar_focus=false;snprintf(g_search,sizeof g_search,"@kaihen");
        invalidate_visible();clamp_selection();
    }else open_transfer_panel(a==13);
    draw_shop(g_ui);
}
static bool fm_action(int action){
    fm_menu=false;fm_velocity=0;
    if(action>=4000){
        int i=action-4000;
        if(i<(int)g_files.count||!g_files.count){g_workspace_selected=i;fm_choice=g_files.count?0:5;fm_menu=true;}
    }else if(action>=2000){
        int i=action-2000;
        if(i<(int)g_files.count){fm_mark[i]=!fm_mark[i];fm_count+=fm_mark[i]?1:-1;g_workspace_selected=i;}
    }else if(action>=30&&action<=33){
        if(action==33) { if(!fb_parent(&g_files,"sdmc:/"))fm_reset(); }
        else {
            const char* path=action==30?"":action==31?"switch":"allnrostore/files";
            char old[FB_PATH];snprintf(old,sizeof old,"%s",g_files.relative);
            snprintf(g_files.relative,sizeof g_files.relative,"%s",path);
            if(fb_scan(&g_files,"sdmc:/")==0)fm_reset();
            else {snprintf(g_files.relative,sizeof g_files.relative,"%s",old);fb_scan(&g_files,"sdmc:/");set_status("Folder is unavailable.");}
        }
    }else if(action==21){
        for(int i=0,j=(int)g_files.count-1;i<j;i++,j--){
            FbEntry e=g_files.entries[i];g_files.entries[i]=g_files.entries[j];g_files.entries[j]=e;
            bool b=fm_mark[i];fm_mark[i]=fm_mark[j];fm_mark[j]=b;
        }
        fm_reverse=!fm_reverse;fm_top=0;g_workspace_selected=0;
    }else if(action==26){
        bool on=fm_count!=(int)g_files.count;
        for(size_t i=0;i<g_files.count;i++)fm_mark[i]=on;
        fm_count=on?(int)g_files.count:0;
    }else if(action==24){
        char query[96]="";
        if(prompt_text("Find in folder","Part of a file or folder name","",query,sizeof query)){
            int i=0;while(i<(int)g_files.count&&!text_contains_nocase(g_files.entries[i].name,query))i++;
            if(i<(int)g_files.count){g_workspace_selected=i;fm_focus();}else set_status("No match in this folder.");
        }
    }else if(action==25){fm_split=false;fm_grid=!fm_grid;fm_focus();}
    else if(action==23||action==27){
        fm_move=action==23;fm_clip_count=0;
        snprintf(fm_source,sizeof fm_source,"%s",g_files.relative);
        for(int i=0;i<(int)g_files.count;i++)if(fm_count?fm_mark[i]:i==g_workspace_selected){
            if(!fm_move&&g_files.entries[i].dir)continue;
            snprintf(fm_clip[fm_clip_count++],256,"%s",g_files.entries[i].name);
        }
        memset(fm_mark,0,sizeof fm_mark);fm_count=0;
        set_status("%d ready to %s. Choose a destination and Paste. Copy supports files up to 64 MiB.",fm_clip_count,fm_move?"move":"copy");
    }else if(action==22){
        if(!fm_clip_count)set_status("Copy or move an item first.");
        else if(store_busy())set_status("Stop transfers and sync before pasting.");
        else{
            int ok=0,total=fm_clip_count;
            for(int i=0;i<total;i++){
                char path[FB_PATH+256];
                snprintf(path,sizeof path,"%s%s%s",fm_source,fm_source[0]?"/":"",fm_clip[i]);
                if(!fb_paste(&g_files,"sdmc:/",path,fm_clip[i],fm_move))ok++;
            }
            fm_clip_count=0;fb_scan(&g_files,"sdmc:/");fm_reset();invalidate_visible();
            set_status("%d of %d completed. Existing targets and protected paths are skipped.",ok,total);
        }
    }else if(action!=28)return false;
    draw_shop(g_ui);return true;
}
