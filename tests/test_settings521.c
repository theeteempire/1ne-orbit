#define _POSIX_C_SOURCE 200809L
#include "settings.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
int main(void) {
    char dir[]="/tmp/allnro-settings-XXXXXX";
    assert(mkdtemp(dir));
    char path[256], err[256]={0}; AppSettings s;
    snprintf(path,sizeof path,"%s/settings.json",dir);
    assert(settings_load(path,&s,err,sizeof err)==0);
    assert(s.wifi_auto && !s.usb_auto && !s.wifi_password);
    assert(s.button_theme == BUTTON_THEME_LIGHT_BLUE);
    assert(s.gallery_rows==4 && s.list_rows==8);
    assert(s.games_enabled&&s.launcher_enabled);
    assert(s.navigation_layout==0 && s.file_layout==0);
    assert(s.launcher_layout==0 && s.launcher_startup==0 && s.launcher_columns==6);
    for(int i=0;i<8;i++){s.launcher_layout=i%7;s.launcher_enabled=i%2;s.games_view=i;s.library_layout=i%6;s.local_reports=i%2;s.launcher_startup=i%3;s.launcher_columns=4+i%3;
        assert(!settings_save(path,&s,err,sizeof err));
        assert(!settings_load(path,&s,err,sizeof err));
        assert(s.launcher_enabled==(bool)(i%2)&&s.launcher_layout==i%7&&s.launcher_startup==i%3&&s.launcher_columns==4+i%3&&s.games_view==i&&s.library_layout==i%6&&s.local_reports==(bool)(i%2));
    }
    for(int i=0;i<4;i++){
        s.file_layout=i;
        assert(!settings_save(path,&s,err,sizeof err));
        assert(!settings_load(path,&s,err,sizeof err)&&s.file_layout==i);
    }
    s.games_enabled=true;strcpy(s.games_folder,"sdmc:/games/test");assert(!settings_save(path,&s,err,sizeof err));assert(!settings_load(path,&s,err,sizeof err)&&s.games_enabled&&!strcmp(s.games_folder,"sdmc:/games/test"));
    for(int i=0;i<3;i++){s.featured_rank=i;assert(!settings_save(path,&s,err,sizeof err));assert(!settings_load(path,&s,err,sizeof err)&&s.featured_rank==i);}
    for(int i=0;i<3;i++){s.navigation_layout=i; s.last_sort=4;
        assert(!settings_save(path,&s,err,sizeof err));
        assert(!settings_load(path,&s,err,sizeof err)&&s.navigation_layout==i&&s.last_sort==4);}
    for(int r=2;r<=4;r++)for(int l=6;l<=10;l+=2){
        s.gallery_rows=r;s.list_rows=l;s.button_theme=BUTTON_THEME_CORAL;
        assert(settings_save(path,&s,err,sizeof err)==0);
        assert(settings_load(path,&s,err,sizeof err)==0);
        assert(s.gallery_rows==r && s.list_rows==l && s.button_theme==BUTTON_THEME_CORAL);
    }
    s.button_theme=BUTTON_THEME_AURORA; s.wifi_auto=false; s.usb_auto=true; s.wifi_password=true;
    assert(settings_save(path,&s,err,sizeof err)==0);
    assert(settings_load(path,&s,err,sizeof err)==0);
    assert(!s.wifi_auto && s.usb_auto && s.wifi_password);
    assert(s.button_theme == BUTTON_THEME_AURORA);
    FILE* legacy=fopen(path,"wb"); assert(legacy);
    fputs("{\"buttonTheme\":7,\"wifiAuto\":0,\"usbAuto\":1,\"wifiPassword\":1}",legacy);
    assert(!fclose(legacy));
    assert(!settings_load(path,&s,err,sizeof err));
    assert(s.button_theme==BUTTON_THEME_LIGHT_BLUE && !s.wifi_auto && s.usb_auto && !s.wifi_password);
    s.button_theme=7;
    assert(!settings_save(path,&s,err,sizeof err));
    assert(!settings_load(path,&s,err,sizeof err) && s.button_theme==7);
    unlink(path); rmdir(dir);
    puts("settings defaults and explicit preferences: PASS");
    return 0;
}
