#define _POSIX_C_SOURCE 200809L
#include "game_cover_online.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
static int ambiguous,requests,both_platforms;
int http_box_download(const char*u,const char*d,char*e,size_t n){
 (void)e;(void)n;requests++;FILE*f=fopen(d,"wb");assert(f);
 if(strstr(u,"raw.githubusercontent.com")){
  if(strstr(u,"nintendo-switch/t.json")&&!both_platforms){fputs("{}",f);fclose(f);return 0;}
  assert(strstr(u,"nintendo-switch-2/t.json")||strstr(u,"nintendo-switch/t.json"));
  fputs(ambiguous?"{\"testname\":[[12,\"Test Name\",[[\"Europe\",\"a.jpg\"]]],[13,\"Test Name\",[[\"Europe\",\"b.jpg\"]]]]}":"{\"testname\":[[12,\"Test Name\",[[\"North America\",\"a.jpg\"],[\"Europe\",\"b.png\"]]]]}",f);
 }else{assert(!strcmp(u,"https://images.launchbox-app.com/b.png"));fwrite("\x89PNG\r\n\x1a\n",1,8,f);}
 fclose(f);return 0;
}
int main(void){
 char d[]="/tmp/box-test-XXXXXX";assert(mkdtemp(d));
 GameEntry g={.title="Test Name",.type=2,.title_id=0x0400000000000001ull};char out[512],err[128];
 ambiguous=1;assert(game_cover_box_fetch(&g,d,out,sizeof out,err,sizeof err)<0&&requests==1);
 ambiguous=0;assert(!game_cover_box_fetch(&g,d,out,sizeof out,err,sizeof err)&&requests==3&&strstr(out,"covers/0400000000000001.png"));
 struct stat st;assert(!stat(out,&st)&&st.st_size==8);assert(game_cover_box_fetch(&g,d,out,sizeof out,err,sizeof err)<0);
 g.title_id=0;snprintf(g.path,sizeof g.path,"%s/Test Name.nsp",d);g.type=3;
 both_platforms=1;assert(game_cover_box_fetch(&g,d,out,sizeof out,err,sizeof err)<0);
 both_platforms=0;assert(!game_cover_box_fetch(&g,d,out,sizeof out,err,sizeof err)&&strstr(out,"Test Name.png"));
 puts("Box fronts: platform, unique match, region and no overwrite PASS");return 0;
}
