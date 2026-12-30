// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include "package_bundle.h"
#include "path_safe.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

static const BundleSpec specs[] = {
    {"nuplay-aurora","https://github.com/amariscalc/NUPlay","0.5.6",
     "NUPlay-Aurora-0.5.6-SD.zip",
     "https://github.com/amariscalc/NUPlay/releases/download/v0.5.6/NUPlay-Aurora-0.5.6-SD.zip",
     "064e6b27ee4cae734086b3d924325c450a8978c71cd306e87ba79e53d1f5f695",
     "switch/NUPlay/NUPlay.nro",241745320ULL,571601401ULL,7859,true},
    {"iz2s-platform","https://github.com/byizmysh/IZ2S-Platform","0.7.1",
     "iz2sciv-core-sd.zip",
     "https://github.com/byizmysh/IZ2S-Platform/releases/download/v0.7.1/iz2sciv-core-sd.zip",
     "2417ea3fe924679d81e40f0e58076e31fa8b11ea12c74e46e14988ed68e6531a",
     "iz2s/iz2s.nro",91379947ULL,207003793ULL,160,false}
};
const BundleSpec *bundle_for(const HbPackage *p) {
    if(!p||!p->local_only)return NULL;
    for(size_t i=0;i<sizeof specs/sizeof specs[0];i++){
        const BundleSpec *s=&specs[i];
        if(!strcmp(p->name,s->name)&&!strcmp(p->url,s->repo)&&
           !strcmp(p->version,s->version)&&!strcasecmp(p->sha256,s->sha256))return s;
    }
    return NULL;
}
#define REL_MAX 256
#define FULL_MAX 1024
#define ENTRY_MAX 16000
typedef struct { char rel[REL_MAX]; bool dir, exists, created; } Entry;
typedef struct {
    const BundleSpec *spec; const char *stage,*root;
    char *error; size_t error_size;
    Entry *entries; size_t n, files; unsigned long long bytes;
    bool main_found, boot_found;
    unsigned char *a,*b;
} Plan;
static int fail(Plan *p,const char *reason,const char *rel){
    if(p->error&&p->error_size)snprintf(p->error,p->error_size,"%s: %.200s",reason,rel?rel:"");
    return -1;
}
static bool path_join(char out[FULL_MAX],const char *base,const char *rel){
    int n=snprintf(out,FULL_MAX,"%s%s%s",base,base[0]&&base[strlen(base)-1]=='/'?"":"/",rel);
    return n>0&&n<FULL_MAX;
}
static bool under(const char *p,const char *prefix){
    size_t n=strlen(prefix);return !strncmp(p,prefix,n)&&(p[n]=='/'||p[n]=='\0');
}
static bool allowed(const BundleSpec *s,const char *p,bool dir){
    if(!path_safe_relative(p))return false;
    /* Only these reviewed release trees. Never grant a generic SD-root installer. */
    if(s->switch_only){
        return (dir&&!strcmp(p,"switch"))||under(p,"switch/NUPlay")||
               under(p,"switch/retroarch")||under(p,"switch/GAMES");
    }
    return (dir&&!strcmp(p,"switch"))||under(p,"iz2s")||under(p,"kaihen")||
           under(p,"licenses")||under(p,"switch/iz2s-cheese")||
           under(p,"switch/iz2s-startup")||under(p,"switch/nx2-brerun")||
           under(p,"switch/ounceshell")||(!dir&&(!strcmp(p,"switch/hpak.nro")||
           !strcmp(p,"hbmenu.nro")||!strcmp(p,"iz2s-setup-manifest.json")));
}
static int files_equal(Plan *p,const char *a,const char *b){
    FILE *fa=fopen(a,"rb"),*fb=fopen(b,"rb");
    if(!fa||!fb){if(fa)fclose(fa);if(fb)fclose(fb);return -1;}
    int result=1;
    for(;;){
        size_t na=fread(p->a,1,65536,fa),nb=fread(p->b,1,65536,fb);
        if(ferror(fa)||ferror(fb)){result=-1;break;}
        if(na!=nb||memcmp(p->a,p->b,na)){result=0;break;}
        if(na<65536)break;
    }
    fclose(fa);fclose(fb);return result;
}
static int scan(Plan *p,const char *rel,unsigned depth){
    char src[FULL_MAX],dst[FULL_MAX];
    if(depth>32||!path_join(src,p->stage,rel)||!path_join(dst,p->root,rel))
        return fail(p,"Path too long",rel);
    DIR *d=opendir(src);
    if(!d)return fail(p,"Cannot read staged directory",rel);
    struct dirent *de;int result=0;
    for(;;){
        errno=0;de=readdir(d);
        if(!de){if(errno)result=fail(p,"Cannot list staged directory",rel);break;}
        if(!strcmp(de->d_name,".")||!strcmp(de->d_name,".."))continue;
        char child[REL_MAX];
        int n=snprintf(child,sizeof child,"%s%s%s",rel,*rel?"/":"",de->d_name);
        if(n<=0||n>=(int)sizeof child||p->n>=ENTRY_MAX||
           !path_join(src,p->stage,child)||!path_join(dst,p->root,child)){
            result=fail(p,"Too many or long package paths",rel);break;
        }
        struct stat st,old;
        if(lstat(src,&st)||(!S_ISDIR(st.st_mode)&&!S_ISREG(st.st_mode))||
           !allowed(p->spec,child,S_ISDIR(st.st_mode))){
            result=fail(p,"Unapproved package path",child);break;
        }
        Entry *e=&p->entries[p->n++];
        snprintf(e->rel,sizeof e->rel,"%s",child);
        e->dir=S_ISDIR(st.st_mode);
        int status=lstat(dst,&old);
        if(status==0){
            e->exists=true;
            if((e->dir&&!S_ISDIR(old.st_mode))||(!e->dir&&(!S_ISREG(old.st_mode)||
               old.st_size!=st.st_size||files_equal(p,src,dst)!=1))){
                result=fail(p,"Existing file conflict (nothing replaced)",child);break;
            }
        }else if(errno!=ENOENT){result=fail(p,"Cannot inspect SD destination",child);break;}
        if(e->dir){
            if(scan(p,child,depth+1)!=0){result=-1;break;}
        }else{
            if(st.st_size<0||p->bytes+(unsigned long long)st.st_size<p->bytes){
                result=fail(p,"Invalid package size",child);break;
            }
            p->files++;p->bytes+=(unsigned long long)st.st_size;
            if(!strcmp(child,p->spec->main_file))p->main_found=true;
            if(!strcmp(child,"hbmenu.nro"))p->boot_found=true;
        }
    }
    closedir(d);return result;
}
static int copy_new(Plan *p,Entry *e,const char *src,const char *dst){
    FILE *in=fopen(src,"rb");
    if(!in)return fail(p,"Cannot read staged file",e->rel);
    int fd=open(dst,O_WRONLY|O_CREAT|O_EXCL,0666);
    if(fd<0){fclose(in);return fail(p,"Cannot create exclusive destination",e->rel);}
    e->created=true;
    int result=0;
    for(;;){
        size_t n=fread(p->a,1,65536,in);
        if(ferror(in)){result=-1;break;}
        size_t off=0;
        while(off<n){
            ssize_t w=write(fd,p->a+off,n-off);
            if(w<0&&errno==EINTR)continue;
            if(w<=0){result=-1;break;}
            off+=(size_t)w;
        }
        if(result||n<65536)break;
    }
    if(close(fd)!=0)result=-1;
    fclose(in);
    return result?fail(p,"Write failed",e->rel):0;
}
static int put(Plan *p,Entry *e){
    if(e->exists)return 0;
    char src[FULL_MAX],dst[FULL_MAX];
    if(!path_join(src,p->stage,e->rel)||!path_join(dst,p->root,e->rel))
        return fail(p,"Path too long",e->rel);
    if(e->dir){
        if(mkdir(dst,0777)!=0)return fail(p,"Cannot create exclusive directory",e->rel);
        e->created=true;return 0;
    }
    return copy_new(p,e,src,dst);
}
static void rollback(Plan *p){
    bool failed=false;
    for(size_t i=p->n;i>0;i--){
        Entry *e=&p->entries[i-1];char dst[FULL_MAX];
        if(e->created&&path_join(dst,p->root,e->rel)){
            if((e->dir?rmdir(dst):unlink(dst))!=0)failed=true;
        }
    }
    if(failed)fail(p,"Rollback incomplete; inspect SD before retry","existing files were never overwritten");
}
int bundle_apply(const BundleSpec *spec,const char *stage,const char *root,
                 char *err,size_t err_size,BundleProgress progress,void *user){
    Plan p={.spec=spec,.stage=stage,.root=root,.error=err,.error_size=err_size};
    struct stat ss,rs;
    if(!spec||!stage||!*stage||!root||!*root||lstat(stage,&ss)||
       lstat(root,&rs)||!S_ISDIR(ss.st_mode)||!S_ISDIR(rs.st_mode))
        return fail(&p,"Invalid stage or SD root","");
    p.entries=calloc(ENTRY_MAX,sizeof *p.entries);
    p.a=malloc(65536);p.b=malloc(65536);
    int result=-1;
    if(!p.entries||!p.a||!p.b){fail(&p,"Out of memory","");goto done;}
    if(scan(&p,"",0)!=0)goto done;
    if(p.files!=spec->files||p.bytes!=spec->unpacked||!p.main_found||
       (!spec->switch_only&&!p.boot_found)){
        fail(&p,"Package contents differ from reviewed manifest","");goto done;
    }
    /* Walk parent-first, write boot entry last. No preflight failure writes SD. */
    for(size_t i=0,done_files=0;i<p.n;i++){
        Entry *e=&p.entries[i];
        if(!strcmp(e->rel,"hbmenu.nro"))continue;
        if(put(&p,e)!=0){rollback(&p);goto done;}
        if(!e->dir&&progress)progress(++done_files,p.files,e->rel,user);
    }
    for(size_t i=0;i<p.n;i++){
        Entry *e=&p.entries[i];
        if(!strcmp(e->rel,"hbmenu.nro")){
            if(put(&p,e)!=0){rollback(&p);goto done;}
            if(progress)progress(p.files,p.files,e->rel,user);
        }
    }
    result=0;
done:
    free(p.a);free(p.b);free(p.entries);
    return result;
}
