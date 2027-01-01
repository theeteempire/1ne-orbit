// SPDX-License-Identifier: MIT
// Versioned private handoff; no credentials or game data stored here.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define ORBIT_ENGINE_ROOT "sdmc:/switch/orbit-engine"
#define ORBIT_ENGINE_PATH ORBIT_ENGINE_ROOT "/.runtime/orbit-engine.nro"
#define ORBIT_ENGINE_REQUEST ORBIT_ENGINE_ROOT "/request.bin"
#define ORBIT_ENGINE_OWNER ORBIT_ENGINE_ROOT "/layered-owner"
#define ORBIT_ENGINE_STATE "sdmc:/nx2-flow/.layered"
#define ORBIT_ENGINE_FOREIGN "sdmc:/nx2/.layered"
#define ORBIT_ENGINE_FOREIGN2 "sdmc:/nx2-relink/.layered"
#define ORBIT_ENGINE_RESULT ORBIT_ENGINE_ROOT "/result.txt"
#define ORBIT_ENGINE_ABI 0x4f524204u
enum { ENGINE_AUTO=0,ENGINE_DIRECT2=1,ENGINE_DIRECT1=2,ENGINE_LAYERED=3,ENGINE_RESTORE=4,ENGINE_INSPECT=5 };
typedef struct {
 uint32_t version,mode,loader_mb,gpu_mb;
 uint64_t donor;
 char game[512],menu[512],language[8],update[512],dlc[4][512];
} EngineRequest;
static inline int engine_sd_path(const char *p,size_t n,int empty){
 const char *end=(const char*)memchr(p,0,n);
 if(!end)return 0;
 if(p==end)return empty;
 if(end-p<7||strncmp(p,"sdmc:/",6)||strstr(p,"..")||strchr(p+6,':'))return 0;
 for(;p<end;p++)if((unsigned char)*p<32||*p=='"'||*p=='\\')return 0;
 return 1;
}
static inline int engine_request_valid(const EngineRequest *r){
 if(!r||r->version!=ORBIT_ENGINE_ABI||r->mode>ENGINE_INSPECT||
    !engine_sd_path(r->menu,sizeof r->menu,0)||
    !engine_sd_path(r->game,sizeof r->game,r->mode==ENGINE_RESTORE)||
    !engine_sd_path(r->update,sizeof r->update,1)||
    (r->loader_mb&&(r->loader_mb<128||r->loader_mb>2048))||
    (r->gpu_mb&&(r->gpu_mb<32||r->gpu_mb>512)))return 0;
 const char *e=(const char*)memchr(r->language,0,sizeof r->language);
 if(!e)return 0;
 for(const char *p=r->language;p<e;p++)if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='-'))return 0;
 for(int i=0;i<4;i++)if(!engine_sd_path(r->dlc[i],sizeof r->dlc[i],1))return 0;
 return 1;
}
static inline int engine_request_read(const char *path,EngineRequest *r){
 FILE*f=fopen(path,"rb");if(!f)return 0;
 int ok=fread(r,1,sizeof *r,f)==sizeof *r&&fgetc(f)==EOF&&!ferror(f);
 fclose(f);return ok&&engine_request_valid(r);
}
static inline int engine_request_write(const char *path,const EngineRequest *r){
 char tmp[640];int n=snprintf(tmp,sizeof tmp,"%s.part",path);
 if(n<0||(size_t)n>=sizeof tmp||!engine_request_valid(r))return 0;
 FILE*f=fopen(tmp,"wb");if(!f)return 0;
 int ok=fwrite(r,1,sizeof *r,f)==sizeof *r;
 if(fclose(f))ok=0;
 /* Validate the staged bytes before replacing any existing preference. */
 EngineRequest check;
 if(ok)ok=engine_request_read(tmp,&check)&&memcmp(r,&check,sizeof check)==0;
 char prev[640];n=snprintf(prev,sizeof prev,"%s.previous",path);
 if(ok&&n>0&&(size_t)n<sizeof prev){
  if(rename(tmp,path)==0){remove(prev);return 1;}
  /* FAT may reject rename-over-existing. An existing valid current file
     supersedes an orphan backup from a previously completed replacement. */
  if(engine_request_read(path,&check))remove(prev);
  FILE *existing=fopen(path,"rb");if(existing){fclose(existing);
   FILE *prior=fopen(prev,"rb");if(prior){fclose(prior);remove(tmp);return 0;}
   if(rename(path,prev)==0){if(rename(tmp,path)==0){remove(prev);return 1;}rename(prev,path);}
  }
 }
 remove(tmp);return 0;
}
