#define _POSIX_C_SOURCE 200809L
#include "file_browser.h"
#include "path_safe.h"
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
bool fb_component(const char* x) {
    if(!x||!path_safe_relative(x)||strchr(x,'/')||!strcmp(x,".")) return false;
    size_t n=strlen(x);
    return n && x[n-1]!='.' && x[n-1]!=' ';
}
static bool relative_ok(const char* x) {
    if (!x || !*x) return true;
    const char* p=x;
    while (*p) {
        const char* slash=strchr(p,'/');
        size_t n=slash?(size_t)(slash-p):strlen(p);
        if(n==0||n>255)return false;
        char part[256];memcpy(part,p,n);part[n]=0;
        if(!fb_component(part))return false;
        if(!slash)return true;
        p=slash+1;if(!*p)return false;
    }
    return true;
}
bool fb_join(char* out,size_t cap,const char* root,const char* rel) {
    if(!root||!*root||!relative_ok(rel))return false;
    int n=snprintf(out,cap,"%s%s%s",root,root[strlen(root)-1]=='/'?"":"/",rel?rel:"");
    return n>=0&&(size_t)n<cap;
}
static bool within(const char* p,const char* base) {
    size_t n=strlen(base);
    return !strncasecmp(p,base,n)&&(p[n]==0||p[n]=='/');
}
bool fb_writable(const char* rel) {
    if(!rel||!*rel||!relative_ok(rel))return false;
    if(within(rel,"allnrostore/files"))return strcasecmp(rel,"allnrostore/files")!=0;
    static const char* blocked[]={"Nintendo","emuMMC","atmosphere","bootloader","sept","warmboot","kaihen","allnrostore","brewstore","sw2store","switch/allnrostore","switch/brewstore","switch/sw2store","switch/ounceshell","switch/sw2transfer","switch/shortcuts.txt","switch/allnrostore.nro","switch/sw2store.nro","switch/brewstore.nro","switch/ounceshell.nro","switch/sw2transfer.nro"};
    if(!strcasecmp(rel,"switch"))return false;
    for(size_t i=0;i<sizeof blocked/sizeof blocked[0];i++)if(within(rel,blocked[i])) return false;
    return true;
}
/* Check every existing parent, not just the leaf. FAT/exFAT has no symlinks,
 * but the host tests and other filesystems must not escape through one. */
static bool safe_parents(const char* root,const char* rel){
    char part[FB_PATH],p[FB_PATH*2];struct stat st;
    if(strlen(rel)>=sizeof part){errno=ENAMETOOLONG;return false;}
    strcpy(part,rel);
    for(char* q=part;*q;q++)if(*q=='/'){
        *q=0;bool ok=fb_join(p,sizeof p,root,part)&&lstat(p,&st)==0&&S_ISDIR(st.st_mode);*q='/';
        if(!ok){errno=EACCES;return false;}
    }
    return true;
}
static int cmp(const void* a,const void* b) {
    const FbEntry *x=a,*y=b;
    if(x->dir!=y->dir)return x->dir?-1:1;
    return strcasecmp(x->name,y->name);
}
int fb_scan(FileBrowser* f,const char* root) {
    char dir[FB_PATH*2];if(!fb_join(dir,sizeof dir,root,f->relative))return -1;
    DIR* d=opendir(dir);if(!d)return -1;
    f->count=0;f->truncated=false;
    struct dirent* e;
    while((e=readdir(d))) {
        if(!fb_component(e->d_name))continue;
        if(f->count==FB_MAX){f->truncated=true;break;}
        char path[FB_PATH*2+256];int n=snprintf(path,sizeof path,"%s/%s",dir,e->d_name);
        struct stat st;
        if(n<0||(size_t)n>=sizeof path||lstat(path,&st)!=0||(!S_ISREG(st.st_mode)&&!S_ISDIR(st.st_mode)))continue;
        FbEntry* row=&f->entries[f->count++];snprintf(row->name,sizeof row->name,"%s",e->d_name);
        row->mode=(unsigned)st.st_mode;row->modified=st.st_mtime;row->dir=S_ISDIR(st.st_mode);row->size=row->dir?0:(uint64_t)st.st_size;
    }
    closedir(d);qsort(f->entries,f->count,sizeof f->entries[0],cmp);return 0;
}
static bool relative_child(const FileBrowser* f,const char* name,char* rel,size_t cap) {
    if(!fb_component(name))return false;
    int n=snprintf(rel,cap,"%s%s%s",f->relative,f->relative[0]?"/":"",name);
    return n>=0&&(size_t)n<cap;
}
static int change(FileBrowser* f,const char* root,const char* rel) {
    char old[FB_PATH];snprintf(old,sizeof old,"%s",f->relative);
    snprintf(f->relative,sizeof f->relative,"%s",rel);
    if(fb_scan(f,root)==0)return 0;
    snprintf(f->relative,sizeof f->relative,"%s",old);return -1;
}
int fb_enter(FileBrowser* f,const char* root,size_t i) {
    char rel[FB_PATH];if(i>=f->count||!f->entries[i].dir||!relative_child(f,f->entries[i].name,rel,sizeof rel))return -1;
    return change(f,root,rel);
}
int fb_parent(FileBrowser* f,const char* root) {
    char rel[FB_PATH];snprintf(rel,sizeof rel,"%s",f->relative);
    char* slash=strrchr(rel,'/');if(slash)*slash=0;else rel[0]=0;
    return change(f,root,rel);
}
static bool writable_child(const FileBrowser* f,const char* root,const char* name,char* path,size_t cap) {
    char rel[FB_PATH];
    if(!relative_child(f,name,rel,sizeof rel)||!fb_writable(rel)){errno=EACCES;return false;}
    return safe_parents(root,rel)&&fb_join(path,cap,root,rel);
}
bool fb_entry_path(const FileBrowser* f,const char* root,size_t i,char* path,size_t cap){
    if(i>=f->count){errno=ENOENT;return false;}return writable_child(f,root,f->entries[i].name,path,cap);
}
bool fb_target_path(const FileBrowser* f,const char* root,const char* name,char* path,size_t cap){return writable_child(f,root,name,path,cap);}
static bool absent(const char* p){struct stat st;if(lstat(p,&st)==0){errno=EEXIST;return false;}return errno==ENOENT;}
int fb_mkdir(const FileBrowser* f,const char* root,const char* name) {
    char p[FB_PATH*2];if(!writable_child(f,root,name,p,sizeof p))return -1;return mkdir(p,0777);
}
int fb_rename(const FileBrowser* f,const char* root,size_t i,const char* name) {
    char a[FB_PATH*2],b[FB_PATH*2];struct stat st;
    if(!fb_entry_path(f,root,i,a,sizeof a)||!writable_child(f,root,name,b,sizeof b)||lstat(a,&st)!=0)return -1;
    if(!S_ISREG(st.st_mode)&&!S_ISDIR(st.st_mode)){errno=EACCES;return -1;}
    return absent(b)?rename(a,b):-1;
}
static bool child_path(char* out,size_t cap,const char* base,const char* name){int n=snprintf(out,cap,"%s/%s",base,name);if(n<0||(size_t)n>=cap){errno=ENAMETOOLONG;return false;}return true;}
static int tree_check(const char* path,unsigned depth){
    struct stat st;if(depth>64){errno=ELOOP;return -1;}if(lstat(path,&st))return -1;
    if(S_ISREG(st.st_mode))return 0;
    if(!S_ISDIR(st.st_mode)){errno=EACCES;return -1;}
    DIR* d=opendir(path);if(!d)return -1;struct dirent* e;int rc=0;
    while((e=readdir(d))){if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;
        char p[FB_PATH*2];if(!fb_component(e->d_name)||!child_path(p,sizeof p,path,e->d_name)||tree_check(p,depth+1)){rc=-1;break;}}
    int saved=errno;closedir(d);errno=saved;return rc;
}
/* Cleanup only trees created by us, or explicitly preflighted for deletion. */
static int tree_remove(const char* path,unsigned depth){
    struct stat st;if(depth>64){errno=ELOOP;return -1;}if(lstat(path,&st))return -1;
    if(!S_ISDIR(st.st_mode))return unlink(path);
    DIR* d=opendir(path);if(!d)return -1;struct dirent* e;int rc=0,saved=0;
    while((e=readdir(d))){if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;char p[FB_PATH*2];if(!child_path(p,sizeof p,path,e->d_name)||tree_remove(p,depth+1)){if(!rc)saved=errno;rc=-1;}}
    closedir(d);if(rc){errno=saved;return -1;}return rmdir(path);
}
static int copy_tree(const char* a,const char* b,unsigned depth,unsigned char* buf){
    struct stat st;if(depth>64){errno=ELOOP;return -1;}if(lstat(a,&st))return -1;
    if(S_ISDIR(st.st_mode)){
        if(mkdir(b,0777))return -1;
        DIR* d=opendir(a);if(!d)return -1;struct dirent* e;int rc=0;
        while((e=readdir(d))){if(!strcmp(e->d_name,".")||!strcmp(e->d_name,".."))continue;char p[FB_PATH*2],q[FB_PATH*2];if(!fb_component(e->d_name)||!child_path(p,sizeof p,a,e->d_name)||!child_path(q,sizeof q,b,e->d_name)||copy_tree(p,q,depth+1,buf)){rc=-1;break;}}
        int saved=errno;closedir(d);errno=saved;return rc;
    }
    if(!S_ISREG(st.st_mode)||st.st_size<0){errno=EACCES;return -1;}
    FILE* in=fopen(a,"rb");if(!in)return -1;
    int fd=open(b,O_WRONLY|O_CREAT|O_EXCL,0666);if(fd<0){int saved=errno;fclose(in);errno=saved;return -1;}
    FILE* out=fdopen(fd,"wb");if(!out){int saved=errno;close(fd);fclose(in);errno=saved;return -1;}
    uint64_t copied=0;bool ok=true;size_t n;
    while((n=fread(buf,1,512*1024,in))!=0){if(fwrite(buf,1,n,out)!=n){ok=false;break;}copied+=n;if(copied>(uint64_t)st.st_size){ok=false;break;}}
    if(ferror(in)||copied!=(uint64_t)st.st_size)ok=false;
    if(fclose(in))ok=false;
    if(fflush(out))ok=false;
    if(fclose(out))ok=false;
    if(!ok){if(!errno)errno=EIO;return -1;}return 0;
}
static int transfer_entry(const FileBrowser* f,const char* root,const char* from,const char* name,bool move) {
    char a[FB_PATH*2],b[FB_PATH*2],rel[FB_PATH],tmp[FB_PATH*2];struct stat st;
    if(!fb_writable(from)||!safe_parents(root,from)||!fb_join(a,sizeof a,root,from)||!relative_child(f,name,rel,sizeof rel)||!writable_child(f,root,name,b,sizeof b)){errno=EACCES;return -1;}
    if(within(rel,from)){errno=EINVAL;return -1;}
    if(lstat(a,&st)||!absent(b)||tree_check(a,0))return -1;
    if(move)return rename(a,b);
    /* Stage in a new private sibling directory. Never overwrite an existing
     * file or remove a pre-existing partial path. */
    char stage_name[96];int made=0;for(unsigned i=0;i<128;i++){snprintf(stage_name,sizeof stage_name,".allnro-copy-%u",i);if(!writable_child(f,root,stage_name,tmp,sizeof tmp))return -1;if(!mkdir(tmp,0777)){made=1;break;}if(errno!=EEXIST)return -1;}
    if(!made){errno=EEXIST;return -1;}
    char payload[FB_PATH*2];int rc=-1;unsigned char* buf=malloc(512*1024);
    if(buf&&child_path(payload,sizeof payload,tmp,"payload")&&!copy_tree(a,payload,0,buf)&&absent(b))rc=rename(payload,b);
    int saved=errno;free(buf);tree_remove(tmp,0);if(rc)errno=saved?saved:EIO;return rc;
}
int fb_paste(const FileBrowser* f,const char* root,const char* from,const char* name,bool move){return transfer_entry(f,root,from,name,move);}
int fb_copy(const FileBrowser* f,const char* root,size_t i,const char* name){char rel[FB_PATH];if(i>=f->count||!relative_child(f,f->entries[i].name,rel,sizeof rel)){errno=ENOENT;return -1;}return transfer_entry(f,root,rel,name,false);}
int fb_delete(const FileBrowser* f,const char* root,size_t i){
    char p[FB_PATH*2];if(!fb_entry_path(f,root,i,p,sizeof p)||tree_check(p,0)||tree_remove(p,0))return -1;
    return absent(p)?0:-1;
}
int fb_set_readonly(const FileBrowser* f,const char* root,size_t i,bool readonly){
    char p[FB_PATH*2];struct stat st;if(!fb_entry_path(f,root,i,p,sizeof p)||lstat(p,&st))return -1;
    if(!S_ISREG(st.st_mode)){errno=ENOTSUP;return -1;}
    mode_t mode=st.st_mode&0777;mode=readonly?(mode&~0222):(mode|0200);
    if(chmod(p,mode)||lstat(p,&st))return -1;
    if(((st.st_mode&0222)==0)!=readonly){errno=ENOTSUP;return -1;}return 0;
}
