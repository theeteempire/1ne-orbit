#define _POSIX_C_SOURCE 200809L
#include "file_extract.h"
#include "archive.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
int fb_extract(const FileBrowser* f,const char* root,size_t i,const char* name,char* err,size_t cap,ZipProgress progress,void* user){
    char from[FB_PATH*2],dest[FB_PATH*2],stage[FB_PATH*2],part[64];struct stat st;
    if(!fb_entry_path(f,root,i,from,sizeof from)||!fb_target_path(f,root,name,dest,sizeof dest)||lstat(from,&st)||!S_ISREG(st.st_mode)||!archive_is_archive(f->entries[i].name)){snprintf(err,cap,"Protected, invalid or unsupported archive");return -1;}
    if(!lstat(dest,&st)||errno!=ENOENT){snprintf(err,cap,"Destination already exists or inaccessible");return -1;}
    bool made=false;for(unsigned n=0;n<128;n++){snprintf(part,sizeof part,".allnro-extract-%u",n);if(!fb_target_path(f,root,part,stage,sizeof stage))break;if(!mkdir(stage,0777)){made=true;break;}if(errno!=EEXIST)break;}
    if(!made){snprintf(err,cap,"Cannot create extraction folder");return -1;}
    int rc=archive_extract(from,f->entries[i].name,stage,"/",NULL,NULL,err,cap,progress,user);
    if(!rc){if(!lstat(dest,&st)||errno!=ENOENT||rename(stage,dest)){snprintf(err,cap,"Cannot publish extracted folder: %s",strerror(errno));rc=-1;}}
    if(rc)path_remove_tree(stage);
    return rc;
}
