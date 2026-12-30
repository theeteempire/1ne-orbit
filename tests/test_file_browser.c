#define _POSIX_C_SOURCE 200809L
#include "file_browser.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
int main(void) {
    char dir[]="/tmp/allnro-fb-XXXXXX";assert(mkdtemp(dir));assert(!chdir(dir));
    assert(!mkdir("switch",0777));assert(!mkdir("switch/allnrostore",0777));assert(!mkdir("switch/example",0777));
    FILE* fp=fopen("switch/data.txt","wb");assert(fp);assert(fputs("data",fp)>=0);assert(!fclose(fp));
    FileBrowser* f=calloc(1,sizeof *f);assert(f);
    assert(!fb_scan(f,dir)&&f->count==1);assert(!fb_enter(f,dir,0));
    assert(!strcmp(f->relative,"switch") && f->count==3 && f->entries[0].dir);
    assert(!fb_component("..")&&!fb_component("a/b")&&!fb_component("bad.")&&!fb_component("a:b"));
    assert(!fb_writable("switch/ALLNROSTORE/data")&&!fb_writable("kaihen/plugins/ftpd")&&!fb_writable("switch"));
    assert(fb_rename(f,dir,0,"old")!=0);assert(fb_rename(f,dir,2,"example")!=0);
    assert(!fb_copy(f,dir,2,"copy.txt"));assert(fb_copy(f,dir,2,"copy.txt")!=0);
    assert(!fb_paste(f,dir,"switch/data.txt","second.txt",false));
    assert(fb_paste(f,dir,"switch/second.txt","data.txt",true)!=0);
    assert(fb_paste(f,dir,"../escape","more",true)!=0);
    assert(!fb_paste(f,dir,"switch/second.txt","moved.txt",true));
    assert(!unlink("switch/moved.txt"));
    assert(!fb_delete(f,dir,2));assert(access("switch/data.txt",F_OK)!=0);assert(fb_delete(f,dir,0)!=0);assert(!fb_mkdir(f,dir,"new"));assert(fb_mkdir(f,dir,"../escape")!=0);
    assert(!fb_scan(f,dir));
    assert(!mkdir("switch/example/sub",0777));fp=fopen("switch/example/sub/content.txt","wb");assert(fp);fputs("nested",fp);fclose(fp);
    assert(!fb_paste(f,dir,"switch/example","example-copy",false));assert(!access("switch/example-copy/sub/content.txt",F_OK));
    assert(!fb_scan(f,dir));size_t idx=0;while(idx<f->count&&strcmp(f->entries[idx].name,"example-copy"))idx++;assert(idx<f->count&&!fb_delete(f,dir,idx));assert(access("switch/example-copy",F_OK));
    fp=fopen("switch/large.nro","wb");assert(fp);assert(!ftruncate(fileno(fp),65*1024*1024+1));fclose(fp);
    assert(!fb_paste(f,dir,"switch/large.nro","large-copy.nro",false));struct stat st;assert(!stat("switch/large-copy.nro",&st)&&st.st_size==65*1024*1024+1);
    assert(!fb_scan(f,dir));idx=0;while(idx<f->count&&strcmp(f->entries[idx].name,"large-copy.nro"))idx++;assert(idx<f->count);assert(!fb_set_readonly(f,dir,idx,true));assert(!stat("switch/large-copy.nro",&st)&&!(st.st_mode&0222));assert(!fb_set_readonly(f,dir,idx,false));assert(!fb_delete(f,dir,idx));assert(!unlink("switch/large.nro"));
    assert(!fb_scan(f,dir));idx=0;while(idx<f->count&&strcmp(f->entries[idx].name,"example"))idx++;assert(idx<f->count&&!fb_delete(f,dir,idx));
    assert(!fb_scan(f,dir));assert(!fb_parent(f,dir));assert(!strcmp(f->relative,""));
    fp=fopen("user-file.bin","wb");assert(fp);fputs("root",fp);fclose(fp);assert(!fb_scan(f,dir));idx=0;while(idx<f->count&&strcmp(f->entries[idx].name,"user-file.bin"))idx++;assert(idx<f->count&&!fb_delete(f,dir,idx));
    fp=fopen("switch/copy.txt","rb");assert(fp);char b[8]={0};assert(fread(b,1,4,fp)==4&&!strcmp(b,"data"));fclose(fp);
    unlink("switch/copy.txt");rmdir("switch/new");rmdir("switch/allnrostore");rmdir("switch");free(f);assert(!chdir("/"));assert(!rmdir(dir));
    puts("File browser path, scan, protected mutation, no-overwrite and copy checks passed");
}
