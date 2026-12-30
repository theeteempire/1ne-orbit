#define _POSIX_C_SOURCE 200809L
#include "game_library.h"
#include <dirent.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <errno.h>
static int suffix(const char *n,const char *s){size_t a=strlen(n),b=strlen(s);return a>=b&&!strcasecmp(n+a-b,s);}
bool games_path_valid(const char *p){return p&&*p&&strlen(p)<GAME_PATH-1&&!strstr(p,"..")&&!strchr(p,'\\')&&!strchr(p,'"')&&!strchr(p,'\n')&&!strchr(p,'\r');}
static int cmp(const void *a,const void *b){return strcasecmp(((const GameEntry*)a)->title,((const GameEntry*)b)->title);}
static int scan(GameLibrary *lib,const char *folder,unsigned depth){
 DIR *d=opendir(folder);if(!d)return -1;struct dirent *e;
 while((e=readdir(d))){if(e->d_name[0]=='.'||!games_path_valid(e->d_name)||strchr(e->d_name,':'))continue;
 char p[GAME_PATH];int n=snprintf(p,sizeof p,"%s/%s",folder,e->d_name);if(n<0||(size_t)n>=sizeof p)continue;
 struct stat st;if(lstat(p,&st))continue;
 int type=suffix(e->d_name,".nro")?1:suffix(e->d_name,".nup")?2:(suffix(e->d_name,".nsp")||suffix(e->d_name,".xci")||suffix(e->d_name,".nsz"))?3:0;
 if(S_ISDIR(st.st_mode)&&type!=2){if(depth<2)scan(lib,p,depth+1);continue;}
 if(!type||(!S_ISREG(st.st_mode)&&!(S_ISDIR(st.st_mode)&&type==2)))continue;
 if(lib->count==GAME_MAX){lib->truncated=true;break;}
 GameEntry *g=&lib->entries[lib->count++];memset(g,0,sizeof *g);g->type=type;strcpy(g->path,p);
 snprintf(g->title,sizeof g->title,"%s",e->d_name);char *dot=strrchr(g->title,'.');if(dot)*dot=0;
 char stem[GAME_PATH];strcpy(stem,p);dot=strrchr(stem,'.');if(dot)*dot=0;
 const char *exts[]={".jpg",".png"};for(int i=0;i<2;i++){n=snprintf(g->cover,sizeof g->cover,"%s%s",stem,exts[i]);if(n>0&&(size_t)n<sizeof g->cover&&!lstat(g->cover,&st)&&S_ISREG(st.st_mode)&&st.st_size>0&&st.st_size<=4*1024*1024)break;g->cover[0]=0;}
 }
 closedir(d);return 0;
}
int games_scan(GameLibrary *lib,const char *folder){if(!lib||!games_path_valid(folder))return -1;lib->count=0;lib->truncated=false;int rc=scan(lib,folder,0);qsort(lib->entries,lib->count,sizeof lib->entries[0],cmp);return rc;}
