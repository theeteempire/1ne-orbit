// SPDX-License-Identifier: MIT
// Shared on-SD metadata cache between the menu and its bundled local inspector.
// Only public title data and an optional icon are persisted; never key material.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <dirent.h>
#define GAME_META_ROOT "sdmc:/switch/orbit-engine/metadata"
#define GAME_META_MAGIC 0x4f4d4401u
#define GAME_META_ICON_MAX (4u*1024u*1024u)
typedef struct {
    uint32_t magic,role,art_size,reserved;
    uint64_t stamp,title_id,base_id;
    char path[512],title[256],author[128],version[32];
} GameMetadata;
static inline uint64_t game_meta_hash(const char*p){
    uint64_t k=1469598103934665603ull;
    for(;*p;p++)k=(k^(unsigned char)*p)*1099511628211ull;
    return k;
}
static inline uint64_t game_meta_stat(const struct stat*s){
    return ((uint64_t)s->st_size*0x9e3779b97f4a7c15ull)^((uint64_t)s->st_mtime*0x100000001b3ull);
}
static inline uint64_t game_meta_stamp(const char*path){
    struct stat s;if(lstat(path,&s))return 0;
    uint64_t stamp=game_meta_stat(&s);
    if(S_ISDIR(s.st_mode)){
        DIR*d=opendir(path);if(!d)return 0;
        struct dirent*e;unsigned count=0;
        while((e=readdir(d))){
            const char*p=e->d_name;size_t n=strlen(p);if(n<2||n>9)continue;
            while(*p>='0'&&*p<='9')p++;
            if(*p)continue;
            char child[640];int k=snprintf(child,sizeof child,"%s/%s",path,e->d_name);
            if(k<0||(size_t)k>=sizeof child||lstat(child,&s)||!S_ISREG(s.st_mode)){closedir(d);return 0;}
            stamp^=game_meta_stat(&s)*game_meta_hash(e->d_name);count++;
        }
        closedir(d);if(!count)return 0;stamp^=count;
    }else if(!S_ISREG(s.st_mode))return 0;
    return stamp?stamp:1;
}
static inline int game_meta_path(char*out,size_t n,const char*path,const char*ext){
    int len=snprintf(out,n,GAME_META_ROOT "/%016llx%s",(unsigned long long)game_meta_hash(path),ext);
    return len>0&&(size_t)len<n;
}
static inline int game_meta_read(const char*path,GameMetadata*m){
    char file[128];if(!game_meta_path(file,sizeof file,path,".bin"))return 0;
    FILE*f=fopen(file,"rb");if(!f)return 0;
    int ok=fread(m,1,sizeof *m,f)==sizeof *m&&fgetc(f)==EOF&&!ferror(f);fclose(f);
    if(!ok||m->magic!=GAME_META_MAGIC||m->role>2||!m->title_id||m->art_size>GAME_META_ICON_MAX||
       !memchr(m->path,0,sizeof m->path)||!memchr(m->title,0,sizeof m->title)||
       !memchr(m->version,0,sizeof m->version)||!memchr(m->author,0,sizeof m->author)||
       strcmp(m->path,path))return 0;
    return m->stamp&&m->stamp==game_meta_stamp(path);
}
static inline int game_meta_write(const GameMetadata*m,const void*icon){
    char file[128],tmp[140],art[128],art_tmp[140];
    if(!m->stamp||m->magic!=GAME_META_MAGIC||m->art_size>GAME_META_ICON_MAX||
       !game_meta_path(file,sizeof file,m->path,".bin")||
       !game_meta_path(art,sizeof art,m->path,".img"))return 0;
    snprintf(tmp,sizeof tmp,"%s.part",file);snprintf(art_tmp,sizeof art_tmp,"%s.part",art);
    if(m->art_size){
        if(!icon)return 0;
        FILE*f=fopen(art_tmp,"wb");if(!f)return 0;
        int ok=fwrite(icon,1,m->art_size,f)==m->art_size;if(fclose(f))ok=0;
        if(!ok||rename(art_tmp,art)){remove(art_tmp);return 0;}
    }
    FILE*f=fopen(tmp,"wb");if(!f)return 0;
    int ok=fwrite(m,1,sizeof *m,f)==sizeof *m;if(fclose(f))ok=0;
    if(ok&&!rename(tmp,file))return 1;
    remove(tmp);return 0;
}
