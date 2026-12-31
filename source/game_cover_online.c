// SPDX-License-Identifier: MIT
#include "game_cover_online.h"
#include "http.h"
#include "json_util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <inttypes.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
int game_cover_key_valid(const char*k){if(!k||strlen(k)!=32)return 0;for(;*k;k++)if(!isxdigit((unsigned char)*k))return 0;return 1;}
static int fail(char*e,size_t n,const char*m){if(n)snprintf(e,n,"%s",m);return -1;}
static bool encode(const char*s,char*out,size_t cap){
 size_t i=0;static const char hex[]="0123456789ABCDEF";
 for(const unsigned char*p=(const unsigned char*)s;*p;p++){
  unsigned c=*p;bool safe=(c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.';
  if(i+(safe?1:3)>=cap)return false;
  if(safe)out[i++]=(char)c;else{out[i++]='%';out[i++]=hex[c>>4];out[i++]=hex[c&15];}
 }
 out[i]=0;return i>0;
}
static char *json_file(const char*path,jsmntok_t*t,int*count){
 FILE*f=fopen(path,"rb");if(!f)return NULL;
 if(fseek(f,0,SEEK_END)){fclose(f);return NULL;}long length=ftell(f);
 if(length<=0||length>1024*1024||fseek(f,0,SEEK_SET)){fclose(f);return NULL;}
 char*buf=malloc((size_t)length+1);if(!buf){fclose(f);return NULL;}
 size_t got=fread(buf,1,(size_t)length,f);fclose(f);if(got!=(size_t)length){free(buf);return NULL;}buf[got]=0;
 jsmn_parser p;jsmn_init(&p);*count=jsmn_parse(&p,buf,got,t,8192);
 if(*count<1||t[0].type!=JSMN_OBJECT){free(buf);return NULL;}return buf;
}
static bool digits(const char*s){if(!*s)return false;for(;*s;s++)if(*s<'0'||*s>'9')return false;return true;}
int game_cover_fetch(const GameEntry*g,const char*root,const char*key,char*out,size_t out_n,char*err,size_t err_n){
 if(!g||!game_cover_key_valid(key)||!games_path_valid(root))return fail(err,err_n,"Set a SteamGridDB API key first");
 if(g->cover[0])return fail(err,err_n,"Local cover already exists");
 char query[768],url[1024],tmp[GAME_PATH],base[GAME_PATH],dir[GAME_PATH],id[40]={0};
 int n=snprintf(dir,sizeof dir,"%s/covers",root);if(n<0||(size_t)n>=sizeof dir)return -1;
 if(mkdir(dir,0777)&&errno!=EEXIST)return fail(err,err_n,"Cannot create covers folder");
 struct stat st;if(lstat(dir,&st)||!S_ISDIR(st.st_mode))return fail(err,err_n,"Invalid covers folder");
 n=snprintf(tmp,sizeof tmp,"%s/.artwork-request",dir);if(n<0||(size_t)n>=sizeof tmp)return -1;
 if(!encode(g->title,query,sizeof query))return fail(err,err_n,"Game name too long");
 n=snprintf(url,sizeof url,"https://www.steamgriddb.com/api/v2/search/autocomplete/%s",query);if(n<0||(size_t)n>=sizeof url)return -1;
 if(http_cover_download(url,tmp,key,err,err_n))return -1;
 jsmntok_t*t=calloc(8192,sizeof *t);int count=0;if(!t){remove(tmp);return -1;}
 char*j=json_file(tmp,t,&count);remove(tmp);
 if(!j){free(t);return fail(err,err_n,"Invalid artwork search response");}
 int a=json_array_get(j,t,count,0,"data"),matches=0;
 if(a>=0)for(int i=a+1;i<count&&t[i].start<t[a].end;i=json_token_skip(t,i,count)){
  char name[256],candidate[40];if(t[i].type!=JSMN_OBJECT)continue;
  if(!json_object_get(j,t,count,i,"name",name,sizeof name)&&games_same_title(name,g->title)&&!json_object_get(j,t,count,i,"id",candidate,sizeof candidate)&&digits(candidate)){snprintf(id,sizeof id,"%s",candidate);matches++;}
 }
 free(j);if(matches!=1){free(t);return fail(err,err_n,"No unique artwork match; edit search title or use local cover");}
 const char*dimensions[]={"600x900","660x930","342x482"};
 url[0]=0;
 for(unsigned d=0;d<sizeof dimensions/sizeof dimensions[0];d++){
  n=snprintf(url,sizeof url,"https://www.steamgriddb.com/api/v2/grids/game/%s?dimensions=%s&types=static&nsfw=false&humor=false&epilepsy=false",id,dimensions[d]);
  if(n<0||(size_t)n>=sizeof url||http_cover_download(url,tmp,key,err,err_n)){free(t);return -1;}
  j=json_file(tmp,t,&count);remove(tmp);if(!j){free(t);return fail(err,err_n,"Invalid cover response");}
  a=json_array_get(j,t,count,0,"data");url[0]=0;
  if(a>=0)for(int i=a+1;i<count&&t[i].start<t[a].end;i=json_token_skip(t,i,count)){
   if(t[i].type!=JSMN_OBJECT)continue;
   if(!json_object_get(j,t,count,i,"url",url,sizeof url)&&(!strncmp(url,"https://cdn.steamgriddb.com/",strlen("https://cdn.steamgriddb.com/"))||!strncmp(url,"https://cdn2.steamgriddb.com/",strlen("https://cdn2.steamgriddb.com/"))))break;
   url[0]=0;
  }
  free(j);if(url[0])break;
 }
 free(t);if(!url[0])return fail(err,err_n,"No portrait cover found");
 if(http_cover_download(url,tmp,NULL,err,err_n))return -1;
 unsigned char sig[8];FILE*f=fopen(tmp,"rb");if(!f)return -1;bool ok=fread(sig,1,8,f)==8;fclose(f);
 const char*ext=ok&&sig[0]==255&&sig[1]==216?".jpg":ok&&!memcmp(sig,"\x89PNG\r\n\x1a\n",8)?".png":NULL;
 if(!ext){remove(tmp);return fail(err,err_n,"Provider did not return JPEG/PNG");}
 if(g->title_id)n=snprintf(base,sizeof base,"%s/%016" PRIx64,dir,g->title_id);
 else{n=snprintf(base,sizeof base,"%s",g->path);char*p=strrchr(base,'.');if(p)*p=0;}
 if(n<0||(size_t)n>=sizeof base){remove(tmp);return -1;}
 n=snprintf(out,out_n,"%s%s",base,ext);if(n<0||(size_t)n>=out_n||!lstat(out,&st)||rename(tmp,out)){remove(tmp);return fail(err,err_n,"Cover not saved (file exists or SD error)");}
 return 0;
}

#include "game_metadata.h"
static bool cover_cdn(const char*url){
 return !strncmp(url,"https://cdn.steamgriddb.com/",strlen("https://cdn.steamgriddb.com/"))||
        !strncmp(url,"https://cdn2.steamgriddb.com/",strlen("https://cdn2.steamgriddb.com/"));
}
static const char*cover_extension(const char*path){
 unsigned char sig[8];FILE*f=fopen(path,"rb");if(!f)return NULL;
 bool ok=fread(sig,1,8,f)==8;fclose(f);
 return ok&&sig[0]==255&&sig[1]==216?".jpg":ok&&!memcmp(sig,"\x89PNG\r\n\x1a\n",8)?".png":NULL;
}
void game_cover_suggestions_clear(CoverSuggestions*s){
 if(!s)return;
 for(int i=0;i<s->count;i++)if(s->items[i].preview[0])remove(s->items[i].preview);
 memset(s,0,sizeof *s);
}
int game_cover_suggest(const GameEntry*g,const char*root,const char*key,CoverSuggestions*set,char*err,size_t err_n){
 if(!g||!set||!game_cover_key_valid(key)||!games_path_valid(root))return fail(err,err_n,"Set a SteamGridDB API key first");
 game_cover_suggestions_clear(set);
 char query[768],url[1200],tmp[GAME_PATH],dir[GAME_PATH];
 int n=snprintf(dir,sizeof dir,"%s/covers",root);if(n<0||(size_t)n>=sizeof dir)return -1;
 if(mkdir(dir,0777)&&errno!=EEXIST)return fail(err,err_n,"Cannot create covers folder");
 struct stat st;if(lstat(dir,&st)||!S_ISDIR(st.st_mode))return fail(err,err_n,"Invalid covers folder");
 n=snprintf(tmp,sizeof tmp,"%s/.orbit-suggest-json",dir);if(n<0||(size_t)n>=sizeof tmp)return -1;
 if(!encode(g->title,query,sizeof query))return fail(err,err_n,"Search name too long");
 n=snprintf(url,sizeof url,"https://www.steamgriddb.com/api/v2/search/autocomplete/%s",query);
 if(n<0||(size_t)n>=sizeof url||http_cover_download(url,tmp,key,err,err_n))return -1;
 jsmntok_t*t=calloc(8192,sizeof *t);if(!t){remove(tmp);return -1;}
 int count=0;char*j=json_file(tmp,t,&count);remove(tmp);
 if(!j){free(t);return fail(err,err_n,"Invalid artwork search response");}
 struct {char name[256],id[40];bool exact;} matches[6];int nm=0;
 int a=json_array_get(j,t,count,0,"data");
 if(a>=0)for(int i=a+1;i<count&&t[i].start<t[a].end&&nm<6;i=json_token_skip(t,i,count)){
  if(t[i].type!=JSMN_OBJECT)continue;
  if(json_object_get(j,t,count,i,"name",matches[nm].name,sizeof matches[nm].name)||
     json_object_get(j,t,count,i,"id",matches[nm].id,sizeof matches[nm].id)||!digits(matches[nm].id))continue;
  matches[nm].exact=games_same_title(matches[nm].name,g->title);nm++;
 }
 free(j);
 // Exact titles first; other suggestions are always explicitly confirmed.
 for(int i=1;i<nm;i++)if(matches[i].exact&&!matches[0].exact){
  char name[256],id[40];snprintf(name,sizeof name,"%s",matches[0].name);snprintf(id,sizeof id,"%s",matches[0].id);
  matches[0]=matches[i];snprintf(matches[i].name,sizeof matches[i].name,"%s",name);snprintf(matches[i].id,sizeof matches[i].id,"%s",id);matches[i].exact=false;break;
 }
 for(int m=0;m<nm&&m<3&&set->count<GAME_COVER_SUGGESTIONS;m++){
  const char*dimensions[]={"600x900","660x930","342x482"};
  j=NULL;
  for(int d=0;d<3;d++){
   n=snprintf(url,sizeof url,"https://www.steamgriddb.com/api/v2/grids/game/%s?dimensions=%s&types=static&nsfw=false&humor=false&epilepsy=false",matches[m].id,dimensions[d]);
   if(n<0||(size_t)n>=sizeof url||http_cover_download(url,tmp,key,err,err_n))continue;
   j=json_file(tmp,t,&count);remove(tmp);
   if(j){int arr=json_array_get(j,t,count,0,"data");if(arr>=0&&t[arr].size>0)break;free(j);j=NULL;}
  }
  if(!j)continue;
  a=json_array_get(j,t,count,0,"data");int added=0;
  if(a>=0)for(int i=a+1;i<count&&t[i].start<t[a].end&&added<(m?1:2)&&set->count<GAME_COVER_SUGGESTIONS;i=json_token_skip(t,i,count)){
   if(t[i].type!=JSMN_OBJECT)continue;
   CoverSuggestion item={0};char thumb[1024]={0};
   if(json_object_get(j,t,count,i,"url",item.url,sizeof item.url)||!cover_cdn(item.url))continue;
   if(json_object_get(j,t,count,i,"thumb",thumb,sizeof thumb)||!cover_cdn(thumb))snprintf(thumb,sizeof thumb,"%s",item.url);
   n=snprintf(item.preview,sizeof item.preview,"%s/.orbit-suggest-%d",dir,set->count);
   if(n<0||(size_t)n>=sizeof item.preview||http_cover_download(thumb,item.preview,NULL,err,err_n)||!cover_extension(item.preview)){remove(item.preview);continue;}
   snprintf(item.title,sizeof item.title,"%s",matches[m].name);
   set->items[set->count++]=item;added++;
  }
  free(j);
 }
 free(t);if(!set->count)return fail(err,err_n,"No covers found; try a shorter or corrected game title");
 return 0;
}
int game_cover_choose(const GameEntry*g,const char*root,const CoverSuggestion*item,char*out,size_t out_n,char*err,size_t err_n){
 if(!g||!item||(item->url[0]&&!cover_cdn(item->url))||!games_path_valid(root))return fail(err,err_n,"Invalid cover choice");
 char dir[GAME_PATH],tmp[GAME_PATH],stem[GAME_PATH];struct stat st;
 int n=snprintf(dir,sizeof dir,"%s/covers/selected",root);if(n<0||(size_t)n>=sizeof dir)return -1;
 if(mkdir(dir,0777)&&errno!=EEXIST)return fail(err,err_n,"Cannot create selected covers folder");
 if(lstat(dir,&st)||!S_ISDIR(st.st_mode))return fail(err,err_n,"Invalid selected covers folder");
 n=snprintf(stem,sizeof stem,"%s/%016" PRIx64,dir,game_meta_hash(g->path));if(n<0||(size_t)n>=sizeof stem)return -1;
 n=snprintf(tmp,sizeof tmp,"%s.part",stem);if(n<0||(size_t)n>=sizeof tmp)return -1;
 if(item->url[0]){
  if(http_cover_download(item->url,tmp,NULL,err,err_n))return -1;
 }else{
  char expected[GAME_PATH];int k=snprintf(expected,sizeof expected,"%s/covers/.orbit-box-preview",root);
  if(k<0||(size_t)k>=sizeof expected||strcmp(expected,item->preview)||!cover_extension(expected))return fail(err,err_n,"Invalid local preview");
  if(rename(expected,tmp))return fail(err,err_n,"Cannot move selected preview");
 }
 const char*ext=cover_extension(tmp);if(!ext){remove(tmp);return fail(err,err_n,"Invalid image");}
 n=snprintf(out,out_n,"%s%s",stem,ext);if(n<0||(size_t)n>=out_n||rename(tmp,out)){remove(tmp);return fail(err,err_n,"Could not save artwork");}
 char alternate[GAME_PATH];n=snprintf(alternate,sizeof alternate,"%s%s",stem,!strcmp(ext,".jpg")?".png":".jpg");
 if(n>0&&(size_t)n<sizeof alternate)remove(alternate);
 return 0;
}
