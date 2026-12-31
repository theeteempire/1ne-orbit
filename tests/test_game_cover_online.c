#define _POSIX_C_SOURCE 200809L
#include "game_cover_online.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
static int requests,ambiguous;
int http_cover_download(const char*url,const char*dest,const char*token,char*err,size_t err_n){
 (void)err;(void)err_n;requests++;FILE*f=fopen(dest,"wb");assert(f);
 if(strstr(url,"/search/autocomplete/")){assert(token&&strstr(url,"Test%20Name"));fputs(ambiguous?"{\"success\":true,\"data\":[{\"id\":12,\"name\":\"Test Name\"},{\"id\":13,\"name\":\"Test Name\"}]}":"{\"success\":true,\"data\":[{\"id\":12,\"name\":\"Test Name\"}]}",f);}
 else if(strstr(url,"/grids/game/12?")){assert(token);fputs("{\"success\":true,\"data\":[{\"url\":\"https://bad.example/test.png\"},{\"url\":\"https://cdn.steamgriddb.com/test.png\"}]}",f);}
 else{assert(!token&&!strcmp(url,"https://cdn.steamgriddb.com/test.png"));fwrite("\x89PNG\r\n\x1a\n",1,8,f);}
 fclose(f);return 0;
}
int main(void){
 char d[]="/tmp/art-test-XXXXXX";assert(mkdtemp(d));
 GameEntry g={.title="Test Name",.title_id=0x0400000000000001ull};char out[512],err[128];
 const char *k="0123456789abcdef0123456789abcdef";
 assert(game_cover_key_valid(k)&&!game_cover_key_valid("bad"));
 ambiguous=1;assert(game_cover_fetch(&g,d,k,out,sizeof out,err,sizeof err)<0&&requests==1);
 ambiguous=0;assert(!game_cover_fetch(&g,d,k,out,sizeof out,err,sizeof err)&&requests==4&&strstr(out,"covers/0400000000000001.png"));
 struct stat st;assert(!stat(out,&st)&&st.st_size==8);assert(game_cover_fetch(&g,d,k,out,sizeof out,err,sizeof err)<0);
 snprintf(g.path,sizeof g.path,"%s/Test Name.nsp",d);
 CoverSuggestions set={0};assert(!game_cover_suggest(&g,d,k,&set,err,sizeof err)&&set.count==1);
 assert(!game_cover_choose(&g,d,&set.items[0],out,sizeof out,err,sizeof err)&&strstr(out,"covers/selected/"));
 assert(!stat(out,&st)&&st.st_size==8);game_cover_suggestions_clear(&set);assert(!set.count);
 CoverSuggestion local={0};snprintf(local.preview,sizeof local.preview,"%s/covers/.orbit-box-preview",d);
 FILE*f=fopen(local.preview,"wb");assert(f);fwrite("\x89PNG\r\n\x1a\n",1,8,f);fclose(f);
 assert(!game_cover_choose(&g,d,&local,out,sizeof out,err,sizeof err)&&strstr(out,"covers/selected/"));
 assert(access(local.preview,F_OK)!=0);
 puts("Artwork: exact unique match, trusted CDN, cache and no overwrite PASS");return 0;
}
