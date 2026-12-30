#define _POSIX_C_SOURCE 200809L
#include "file_extract.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static size_t index_of(FileBrowser*f,const char*name){for(size_t i=0;i<f->count;i++)if(!strcmp(f->entries[i].name,name))return i;abort();}
int main(int argc,char**argv){assert(argc==2);FileBrowser*f=calloc(1,sizeof *f);assert(f&&fb_scan(f,argv[1])==0);char err[256],p[1024];
 const char* names[]={"fixture.zip","fixture.tar","fixture.tar.gz","fixture.tar.xz"};
 for(size_t i=0;i<4;i++){char dest[32];snprintf(dest,sizeof dest,"extracted%zu",i);assert(!fb_extract(f,argv[1],index_of(f,names[i]),dest,err,sizeof err,NULL,NULL));snprintf(p,sizeof p,"%s/%s/sub/sample.bin",argv[1],dest);FILE*in=fopen(p,"rb");assert(in);char b[8]={0};assert(fread(b,1,7,in)==7&&!memcmp(b,"sample!",7));fclose(in);assert(fb_extract(f,argv[1],index_of(f,names[i]),dest,err,sizeof err,NULL,NULL)!=0);}
 assert(fb_extract(f,argv[1],index_of(f,"bad.zip"),"bad-output",err,sizeof err,NULL,NULL)!=0);snprintf(p,sizeof p,"%s/bad-output",argv[1]);assert(access(p,F_OK)!=0);free(f);puts("Archive extraction ZIP/TAR/TGZ/TXZ, preserve roots, no overwrite and traversal refusal PASS");}
