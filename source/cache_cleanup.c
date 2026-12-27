// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include "cache_cleanup.h"
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <sys/stat.h>
#include <unistd.h>

#define PATH_CAP 1024
static bool join(char out[PATH_CAP], const char *dir, const char *name) {
    int n = snprintf(out, PATH_CAP, "%s/%s", dir, name);
    return n > 0 && n < PATH_CAP;
}
static bool suffix(const char *s, const char *tail) {
    size_t n = strlen(s), m = strlen(tail);
    return n >= m && !strcmp(s+n-m, tail);
}
static bool batch_file(const char *s) {
    if (strncmp(s,"batch-",6)) return false;
    s += 6;
    if (*s<'0' || *s>'9') return false;
    while (*s>='0' && *s<='9') ++s;
    return !*s || !strcmp(s,".tmp");
}
static bool temp_file(const char *name) {
    return batch_file(name) ||
           (!strncmp(name,"plugin-",7) && (suffix(name,".zip") || suffix(name,".zip.tmp"))) ||
           !strcmp(name,"release-asset") || !strcmp(name,"release-asset.tmp") ||
           !strcmp(name,"package.zip") || !strcmp(name,"package.zip.tmp") ||
           !strcmp(name,"allnrostore-update.nro") || !strcmp(name,"allnrostore-update.nro.tmp");
}
static bool refresh_file(const char *name) {
    return !strcmp(name,"release.json") || !strcmp(name,"release.json.tmp") ||
           !strcmp(name,"self-update.json") || !strcmp(name,"self-update.json.tmp") ||
           !strcmp(name,"suggestions.json") || !strcmp(name,"suggestions.json.tmp") ||
           !strcmp(name,"app_icon.jpg") || !strcmp(name,"app_icon.jpg.tmp");
}
/* Never follow links or recursively descend into unrecognized directories. */
static int remove_file(const char *path, uint64_t *freed) {
    struct stat s;
    if (lstat(path,&s)!=0) return errno==ENOENT ? 0 : -1;
    if (!S_ISREG(s.st_mode)) return 0;
    if (unlink(path)!=0) return -1;
    if (s.st_size>0) *freed+=(uint64_t)s.st_size;
    return 0;
}
static int sweep(const char *dir, int kind, bool upgrade, uint64_t *freed) {
    struct stat s;
    if (lstat(dir,&s)!=0) return errno==ENOENT ? 0 : -1;
    if (!S_ISDIR(s.st_mode)) return -1;
    DIR *d=opendir(dir);
    if (!d) return -1;
    int rc=0;
    for (;;) {
        errno=0;
        struct dirent *e=readdir(d);
        if (!e) { if(errno)rc=-1; break; }
        const char *n=e->d_name;
        bool selected=false;
        if (kind==0) selected=temp_file(n) || (upgrade && refresh_file(n));
        if (kind==1) selected=suffix(n,".gif.tmp") || suffix(n,".gif.new") ||
            suffix(n,".gif.new.tmp") || (upgrade && suffix(n,".gif"));
        if (kind==2) selected=suffix(n,".txt.tmp") || (upgrade && suffix(n,".txt"));
        if (kind==3) selected=suffix(n,".img.tmp");
        if (kind==4) selected=suffix(n,".json.new") || suffix(n,".json.new.tmp") || suffix(n,".json.tmp");
        if (!selected) continue;
        char path[PATH_CAP];
        if (!join(path,dir,n) || remove_file(path,freed)!=0) rc=-1;
    }
    closedir(d);
    return rc;
}
int cache_cleanup(const char *root,const char *version,uint64_t *freed) {
    if (!root || !version || !freed || !*version || strlen(version)>=64 ||
        strpbrk(version,"\r\n")) return -1;
    *freed=0;
    char cache[PATH_CAP],marker[PATH_CAP],tmp[PATH_CAP],path[PATH_CAP];
    if (!join(cache,root,"cache") || !join(marker,cache,".cleanup-version") ||
        !join(tmp,cache,".cleanup-version.tmp")) return -1;
    struct stat s;
    if (lstat(cache,&s)!=0 || !S_ISDIR(s.st_mode)) return -1;
    bool upgrade=true;
    if (lstat(marker,&s)==0 && S_ISREG(s.st_mode)) {
        char old[64]={0};
        FILE *f=fopen(marker,"rb");
        if(f) {
            if(fgets(old,sizeof(old),f)) {
                old[strcspn(old,"\r\n")]=0;
                upgrade=strcmp(old,version)!=0;
            }
            fclose(f);
        }
    }
    int rc=sweep(cache,0,upgrade,freed);
    const char *dirs[]={"assets","readme","icons","repos"};
    for (int i=0;i<4;i++) {
        if (!join(path,cache,dirs[i]) || sweep(path,i+1,upgrade,freed)!=0) rc=-1;
    }
    if (rc || !upgrade) return rc;
    /* Marker commit is last; if interrupted, the same safe sweep retries. */
    if (unlink(tmp)!=0 && errno!=ENOENT) return -1;
    FILE *f=fopen(tmp,"wb");
    if (!f) return -1;
    int written=fprintf(f,"%s\n",version);
    int closed=fclose(f);
    if(written<0 || closed!=0) { unlink(tmp); return -1; }
    if(rename(tmp,marker)!=0) {
        /* FAT implementations may reject replacement; retry only for a
         * regular, known marker and keep a missing marker retryable. */
        if(lstat(marker,&s)!=0 || !S_ISREG(s.st_mode) || unlink(marker)!=0 ||
           rename(tmp,marker)!=0) { unlink(tmp); return -1; }
    }
    return 0;
}
