// SPDX-License-Identifier: MIT
// Keyless, exact-platform box-front provider. The provider may contain reconstructed
// or fan-made art; never advertise this fallback as a verified retail scan.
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
#include <errno.h>
static int fail(char *err,size_t n,const char*m){if(n)snprintf(err,n,"%s",m);return -1;}
static int box_key(const char *name,char *out,size_t cap){
 size_t i=0;if(!strncasecmp(name,"the ",4))name+=4;
 for(const unsigned char*p=(const unsigned char*)name;*p;p++){
  if(*p=='&'){if(i+3>=cap)return 0;memcpy(out+i,"and",3);i+=3;continue;}
  if((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')){
   if(i+1>=cap)return 0;
   out[i++]=(char)tolower(*p);
  }
  else if(*p>=128)return 0; // no lossy Unicode matching
 }
 out[i]=0;return i!=0;
}
static bool image_name(const char *s){
 size_t n=strlen(s);if(n<5||n>127||strstr(s,".."))return false;
 for(const unsigned char*p=(const unsigned char*)s;*p;p++)if(!isalnum(*p)&&*p!='-'&&*p!='_'&&*p!='.')return false;
 return !strcasecmp(s+n-4,".jpg")||!strcasecmp(s+n-4,".png")||(n>=5&&!strcasecmp(s+n-5,".jpeg"));
}
static int region_rank(const char *s){
 const char*preferred[]={"Europe","North America","World","Germany","Japan"};
 for(int i=0;i<5;i++)if(!strcmp(s,preferred[i]))return i;
 return 10;
}
int game_cover_box_fetch(const GameEntry*g,const char*root,char*out,size_t out_n,char*err,size_t err_n){
 if(!g||g->cover[0]||!games_path_valid(root)||!g->title_id||!games_platform(g))return fail(err,err_n,"No known platform/title ID for box-art lookup");
 char key[512],url[1024],dir[GAME_PATH],tmp[GAME_PATH],image[128]={0};
 if(!box_key(g->title,key,sizeof key))return fail(err,err_n,"No exact box-art lookup key");
 int n=snprintf(dir,sizeof dir,"%s/covers",root);if(n<0||(size_t)n>=sizeof dir)return -1;
 if(mkdir(dir,0777)&&errno!=EEXIST)return fail(err,err_n,"Cannot create covers folder");
 struct stat st;if(lstat(dir,&st)||!S_ISDIR(st.st_mode))return fail(err,err_n,"Invalid covers folder");
 n=snprintf(tmp,sizeof tmp,"%s/.boxart-request",dir);if(n<0||(size_t)n>=sizeof tmp)return -1;
 char bucket=(key[0]>='0'&&key[0]<='9')?'0':key[0];
 n=snprintf(url,sizeof url,"https://raw.githubusercontent.com/Denarmo/launchbox-covers/main/data/covers/%s/%c.json",games_platform(g)==2?"nintendo-switch-2":"nintendo-switch",bucket);
 if(n<0||(size_t)n>=sizeof url||http_box_download(url,tmp,err,err_n))return -1;
 FILE*f=fopen(tmp,"rb");if(!f){remove(tmp);return -1;}
 if(fseek(f,0,SEEK_END)){fclose(f);remove(tmp);return -1;}long len=ftell(f);
 if(len<=0||len>4*1024*1024||fseek(f,0,SEEK_SET)){fclose(f);remove(tmp);return -1;}
 char *j=malloc((size_t)len+1);jsmntok_t*t=calloc(65536,sizeof *t);
 if(!j||!t){fclose(f);remove(tmp);free(j);free(t);return -1;}
 size_t got=fread(j,1,(size_t)len,f);fclose(f);remove(tmp);j[got]=0;
 jsmn_parser p;jsmn_init(&p);int count=got==(size_t)len?jsmn_parse(&p,j,got,t,65536):-1;
 int a=count>0?json_array_get(j,t,count,0,key):-1;
 // Require an unambiguous single database record and exact normalized name.
 if(a>=0&&t[a].size==1&&a+1<count&&t[a+1].type==JSMN_ARRAY&&t[a+1].size==3){
  int row=a+1,record=row+1,name=json_token_skip(t,record,count),covers=json_token_skip(t,name,count);
  char title[256],normalized[512];
  if(covers<count&&t[covers].type==JSMN_ARRAY&&!json_token_string_strict(j,&t[name],title,sizeof title)&&box_key(title,normalized,sizeof normalized)&&!strcmp(normalized,key)){
   int best=99;
   for(int i=covers+1;i<count&&t[i].start<t[covers].end;i=json_token_skip(t,i,count)){
    if(t[i].type!=JSMN_ARRAY||t[i].size!=2||i+2>=count)continue;
    char region[64],file[128];if(json_token_string_strict(j,&t[i+1],region,sizeof region)||json_token_string_strict(j,&t[i+2],file,sizeof file)||!image_name(file))continue;
    int rank=region_rank(region);if(rank<best){best=rank;strcpy(image,file);}
   }
  }
 }
 free(j);free(t);if(!image[0])return fail(err,err_n,"No unique exact box-front match");
 snprintf(url,sizeof url,"https://images.launchbox-app.com/%s",image);
 if(http_box_download(url,tmp,err,err_n))return -1;
 unsigned char sig[8];f=fopen(tmp,"rb");if(!f)return -1;bool ok=fread(sig,1,8,f)==8;fclose(f);
 const char*ext=ok&&sig[0]==255&&sig[1]==216?".jpg":ok&&!memcmp(sig,"\x89PNG\r\n\x1a\n",8)?".png":NULL;
 if(!ext){remove(tmp);return fail(err,err_n,"Invalid image response");}
 n=snprintf(out,out_n,"%s/%016" PRIx64 "%s",dir,g->title_id,ext);
 if(n<0||(size_t)n>=out_n||!lstat(out,&st)||rename(tmp,out)){remove(tmp);return fail(err,err_n,"Cannot save box art without overwriting");}
 return 0;
}
