// SPDX-License-Identifier: MIT
#include "torbox.h"
#include "http_torbox_errors.h"
#include "http.h"
#include "public_download.h"
#include "json_util.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <inttypes.h>
#include <errno.h>
#define TB_JSON_CAP (1024u*1024u)
#define TB_TOKENS 32768
bool torbox_key_valid(const char*k){
 if(!k||strlen(k)<16||strlen(k)>=TORBOX_KEY_CAP)return false;
 for(;*k;k++)if(!isalnum((unsigned char)*k)&&*k!='-'&&*k!='_'&&*k!='.')return false;
 return true;
}
typedef struct {char*j;jsmntok_t*t;int n;} Doc;
static void done(Doc*d){if(d->j){memset(d->j,0,TB_JSON_CAP);free(d->j);}free(d->t);memset(d,0,sizeof *d);}
static int call(Doc*d,const char*k,const char*p,const char*form){
 memset(d,0,sizeof *d);if(!torbox_key_valid(k))return 401;
 d->j=malloc(TB_JSON_CAP);d->t=malloc(TB_TOKENS*sizeof *d->t);
 if(!d->j||!d->t){done(d);return -1;}
 int rc=http_torbox_json(p,k,form,d->j,TB_JSON_CAP);
 if(rc){done(d);return rc;}
 jsmn_parser parser;jsmn_init(&parser);d->n=jsmn_parse(&parser,d->j,strlen(d->j),d->t,TB_TOKENS);
 bool success=false;if(d->n<1||d->t[0].type!=JSMN_OBJECT||json_object_get_bool(d->j,d->t,d->n,0,"success",&success) ){done(d);return TB_RESPONSE;}
 if(!success){done(d);return TB_REJECTED;}
 return 0;
}
static int num(Doc*d,int i,const char*name,uint64_t*out){
 char b[32];if(json_object_get(d->j,d->t,d->n,i,name,b,sizeof b)||!b[0])return -1;
 for(const char*p=b;*p;p++)if(*p<'0'||*p>'9')return -1;
 errno=0;char*e;unsigned long long n=strtoull(b,&e,10);if(errno||*e)return -1;*out=n;return 0;
}
static bool encode(const char*s,char*out,size_t cap){
 const char hex[]="0123456789ABCDEF";size_t n=0;
 for(;*s;s++){unsigned char c=*s;bool ok=isalnum(c)||c=='-'||c=='_'||c=='.'||c=='~';
  if(n+(ok?1:3)>=cap)return false;
  if(ok)out[n++]=c;else{out[n++]='%';out[n++]=hex[c>>4];out[n++]=hex[c&15];}
 }out[n]=0;return true;
}
int torbox_verify(const char*k){Doc d;int rc=call(&d,k,"/v1/api/user/me",NULL);if(!rc)done(&d);return rc;}
static const char*kind_prefix(TorBoxKind k){return k==TB_WEB?"webdl":k==TB_TORRENT?"torrents":k==TB_USENET?"usenet":NULL;}
static const char*kind_id(TorBoxKind k){return k==TB_WEB?"web_id":k==TB_TORRENT?"torrent_id":"usenet_id";}
static bool form_field(const char*s){if(!s||strstr(s,TORBOX_BOUNDARY))return false;for(;*s;s++)if((unsigned char)*s<32)return false;return true;}
int torbox_create_kind(const char*k,TorBoxKind kind,const char*url,const char*password,uint64_t*id){
 if(!kind_prefix(kind)||!url||!id||!form_field(url)||!form_field(password?password:"")||
    (kind==TB_TORRENT?strncmp(url,"magnet:?xt=",11)!=0:!public_https_url(url)))return -1;
 *id=0;char form[4096];int n;const char *path;
 if(kind==TB_WEB){
   char enc[3072],pw[384];
   if(!encode(url,enc,sizeof enc)||!encode(password?password:"",pw,sizeof pw))return -1;
   n=snprintf(form,sizeof form,"link=%s&password=%s",enc,pw);
   memset(enc,0,sizeof enc);memset(pw,0,sizeof pw);path="/v1/api/webdl/createwebdownload";
 }else if(kind==TB_TORRENT){
   n=snprintf(form,sizeof form,"--" TORBOX_BOUNDARY "\r\nContent-Disposition: form-data; name=\"magnet\"\r\n\r\n%s\r\n--" TORBOX_BOUNDARY "--\r\n",url);
   path="/v1/api/torrents/createtorrent";
 }else{
   n=snprintf(form,sizeof form,"--" TORBOX_BOUNDARY "\r\nContent-Disposition: form-data; name=\"link\"\r\n\r\n%s\r\n--" TORBOX_BOUNDARY "\r\nContent-Disposition: form-data; name=\"password\"\r\n\r\n%s\r\n--" TORBOX_BOUNDARY "--\r\n",url,password?password:"");
   path="/v1/api/usenet/createusenetdownload";
 }
 if(n<0||(size_t)n>=sizeof form){memset(form,0,sizeof form);return -1;}
 Doc d;int rc=call(&d,k,path,form);memset(form,0,sizeof form);if(rc)return rc;
 int o=json_object_get_object(d.j,d.t,d.n,0,"data");
 if(o>=0&&num(&d,o,kind_id(kind),id))num(&d,o,"id",id);
 done(&d);return 0;
}
int torbox_create(const char*k,const char*url,const char*password,uint64_t*id){return torbox_create_kind(k,TB_WEB,url,password,id);}
int torbox_list_kind(const char*k,TorBoxKind kind,unsigned offset,TorBoxItem*items,size_t*count){
 *count=0;const char*p=kind_prefix(kind);if(!p)return -1;char path[160];snprintf(path,sizeof path,"/v1/api/%s/mylist?offset=%u&limit=%u&files=false",p,offset,TORBOX_MAX_ITEMS);
 Doc d;int rc=call(&d,k,path,NULL);if(rc)return rc;
 int a=json_array_get(d.j,d.t,d.n,0,"data");if(a<0){done(&d);return -1;}
 for(int i=a+1;i<d.n&&d.t[i].start<d.t[a].end&&*count<TORBOX_MAX_ITEMS;i=json_token_skip(d.t,i,d.n)){
  TorBoxItem x={0};char progress[32];
  if(d.t[i].type!=JSMN_OBJECT||num(&d,i,"id",&x.id)||!x.id)continue;
  num(&d,i,"size",&x.size);json_object_get(d.j,d.t,d.n,i,"name",x.name,sizeof x.name);
  json_object_get(d.j,d.t,d.n,i,"download_state",x.state,sizeof x.state);
  if(!json_object_get(d.j,d.t,d.n,i,"progress",progress,sizeof progress)){double v=strtod(progress,NULL);if(v>=0&&v<=1)x.progress=v;}
  items[(*count)++]=x;
 }done(&d);return 0;
}
int torbox_files_kind(const char*k,TorBoxKind kind,uint64_t id,TorBoxFile*files,size_t*count,bool*ready){
 *count=0;*ready=false;const char*p=kind_prefix(kind);if(!p)return -1;char path[128];snprintf(path,sizeof path,"/v1/api/%s/myitem?id=%" PRIu64,p,id);
 Doc d;int rc=call(&d,k,path,NULL);if(rc)return rc;
 int o=json_object_get_object(d.j,d.t,d.n,0,"data");if(o<0){done(&d);return -1;}
 char state[64]={0};json_object_get(d.j,d.t,d.n,o,"download_state",state,sizeof state);
 bool finished=false;json_object_get_bool(d.j,d.t,d.n,o,"download_finished",&finished);
 bool present=false;json_object_get_bool(d.j,d.t,d.n,o,"download_present",&present);
 *ready=finished||present||!strcmp(state,"completed")||!strcmp(state,"cached")||!strcmp(state,"seeding");
 int a=json_array_get(d.j,d.t,d.n,o,"files");
 if(a>=0)for(int i=a+1;i<d.n&&d.t[i].start<d.t[a].end&&*count<TORBOX_MAX_FILES;i=json_token_skip(d.t,i,d.n)){
  TorBoxFile f={0};if(d.t[i].type!=JSMN_OBJECT||num(&d,i,"id",&f.id))continue;
  num(&d,i,"size",&f.size);
  if(json_object_get(d.j,d.t,d.n,i,"name",f.name,sizeof f.name))continue;
  files[(*count)++]=f;
 }done(&d);return 0;
}
int torbox_link_kind(const char*k,TorBoxKind kind,uint64_t id,uint64_t file,char*url,size_t cap){
 const char*p=kind_prefix(kind);if(!p||!torbox_key_valid(k)||!id)return -1;
 char path[512];snprintf(path,sizeof path,"/v1/api/%s/requestdl?token=%s&%s=%" PRIu64 "&file_id=%" PRIu64 "&redirect=false",p,k,kind_id(kind),id,file);
 Doc d;int rc=call(&d,k,path,NULL);memset(path,0,sizeof path);if(rc)return rc;
 rc=json_object_get(d.j,d.t,d.n,0,"data",url,cap);
 if(!rc&&(!public_https_url(url)||strstr(url,k)))rc=-1;
 if(rc)url[0]=0;
 done(&d);return rc;
}

int torbox_list(const char*k,unsigned off,TorBoxItem*items,size_t*count){return torbox_list_kind(k,TB_WEB,off,items,count);}
int torbox_files(const char*k,uint64_t id,TorBoxFile*files,size_t*count,bool*ready){return torbox_files_kind(k,TB_WEB,id,files,count,ready);}
int torbox_link(const char*k,uint64_t id,uint64_t file,char*url,size_t cap){return torbox_link_kind(k,TB_WEB,id,file,url,cap);}
int torbox_control(const char*k,TorBoxKind kind,uint64_t id,const char*op){
 const char*prefix=kind_prefix(kind);if(!prefix||!id||!op)return -1;
 if(strcmp(op,"delete")&&(kind==TB_WEB||(strcmp(op,"pause")&&strcmp(op,"resume")&&(kind!=TB_TORRENT||strcmp(op,"reannounce")))))return -1;
 char path[128],form[128];snprintf(path,sizeof path,"/v1/api/%s/%s",prefix,kind==TB_TORRENT?"controltorrent":kind==TB_USENET?"controlusenetdownload":"controlwebdownload");
 snprintf(form,sizeof form,"{\"operation\":\"%s\",\"%s\":%" PRIu64 "}",op,kind==TB_WEB?"webdl_id":kind_id(kind),id);
 Doc d;int rc=call(&d,k,path,form);if(!rc)done(&d);return rc;
}
