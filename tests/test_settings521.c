#define _POSIX_C_SOURCE 200809L
#include "settings.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
int main(void) {
    char dir[]="/tmp/allnro-settings-XXXXXX";
    assert(mkdtemp(dir));
    char path[256], err[256]={0}; AppSettings s;
    snprintf(path,sizeof path,"%s/settings.json",dir);
    assert(settings_load(path,&s,err,sizeof err)==0);
    assert(s.wifi_auto && !s.usb_auto && !s.wifi_password);
    s.wifi_auto=false; s.usb_auto=true; s.wifi_password=true;
    assert(settings_save(path,&s,err,sizeof err)==0);
    assert(settings_load(path,&s,err,sizeof err)==0);
    assert(!s.wifi_auto && s.usb_auto && s.wifi_password);
    unlink(path); rmdir(dir);
    puts("settings defaults and explicit preferences: PASS");
    return 0;
}
