// SPDX-License-Identifier: MIT
#define _POSIX_C_SOURCE 200809L
#include "package_bundle.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void join(char *out,size_t cap,const char *a,const char *b){
    int n=snprintf(out,cap,"%s/%s",a,b);assert(n>0&&n<(int)cap);
}
static void dir(const char *root,const char *rel){char p[512];join(p,sizeof p,root,rel);assert(mkdir(p,0700)==0);}
static void put(const char *root,const char *rel,const char *data){
    char p[512];join(p,sizeof p,root,rel);FILE *f=fopen(p,"wb");assert(f);
    assert(fwrite(data,1,strlen(data),f)==strlen(data));assert(fclose(f)==0);
}
static void rmfile(const char *root,const char *rel){char p[512];join(p,sizeof p,root,rel);assert(unlink(p)==0);}
static bool exists(const char *root,const char *rel){char p[512];join(p,sizeof p,root,rel);return access(p,F_OK)==0;}
static void same(const char *root,const char *rel,const char *data){
    char p[512],v[64]={0};join(p,sizeof p,root,rel);FILE *f=fopen(p,"rb");assert(f);
    assert(fread(v,1,sizeof v-1,f)==strlen(data));fclose(f);assert(!strcmp(v,data));
}
static void collision(size_t current,size_t total,const char *name,void *user){
    (void)total;
    if(current==1)put(user,!strcmp(name,"switch/NUPlay/NUPlay.nro")?
        "switch/NUPlay/resource.dat":"switch/NUPlay/NUPlay.nro","foreign");
}
int main(void){
    HbPackage p={.local_only=true};
    strcpy(p.name,"nuplay-aurora");strcpy(p.url,"https://github.com/amariscalc/NUPlay");
    strcpy(p.version,"0.5.6");strcpy(p.sha256,"064e6b27ee4cae734086b3d924325c450a8978c71cd306e87ba79e53d1f5f695");
    const BundleSpec *b=bundle_for(&p);assert(b&&b->switch_only&&b->files==7859);
    p.sha256[0]='0';p.sha256[1]='0';assert(!bundle_for(&p));
    strcpy(p.sha256,b->sha256);p.local_only=false;assert(!bundle_for(&p));
    char temp[]="/tmp/allnro-bundle-XXXXXX";assert(mkdtemp(temp));
    char stage[512],root[512],collision_root[512];join(stage,sizeof stage,temp,"stage");
    join(root,sizeof root,temp,"sd");join(collision_root,sizeof collision_root,temp,"collision");
    assert(mkdir(stage,0700)==0&&mkdir(root,0700)==0&&mkdir(collision_root,0700)==0);
    dir(stage,"switch");dir(stage,"switch/NUPlay");
    put(stage,"switch/NUPlay/NUPlay.nro","abc");put(stage,"switch/NUPlay/resource.dat","data");
    BundleSpec fixture=*b;fixture.files=2;fixture.unpacked=7;
    dir(root,"switch");dir(root,"switch/NUPlay");
    put(root,"switch/NUPlay/NUPlay.nro","old");
    char err[512]="";
    assert(bundle_apply(&fixture,stage,root,err,sizeof err,NULL,NULL)!=0);
    same(root,"switch/NUPlay/NUPlay.nro","old");assert(!exists(root,"switch/NUPlay/resource.dat"));
    rmfile(root,"switch/NUPlay/NUPlay.nro");
    assert(bundle_apply(&fixture,stage,root,err,sizeof err,NULL,NULL)==0);
    same(root,"switch/NUPlay/NUPlay.nro","abc");same(root,"switch/NUPlay/resource.dat","data");
    assert(bundle_apply(&fixture,stage,root,err,sizeof err,NULL,NULL)==0);
    put(stage,"hbmenu.nro","bad");assert(bundle_apply(&fixture,stage,root,err,sizeof err,NULL,NULL)!=0);
    assert(!exists(root,"hbmenu.nro"));rmfile(stage,"hbmenu.nro");
    dir(collision_root,"switch");dir(collision_root,"switch/NUPlay");
    assert(bundle_apply(&fixture,stage,collision_root,err,sizeof err,collision,collision_root)!=0);
    bool main=exists(collision_root,"switch/NUPlay/NUPlay.nro"),res=exists(collision_root,"switch/NUPlay/resource.dat");
    assert(main!=res);same(collision_root,main?"switch/NUPlay/NUPlay.nro":"switch/NUPlay/resource.dat","foreign");
    puts("PASS: bundle identity, preflight conflict, fresh install, retry, root guard, exclusive write rollback");
}
