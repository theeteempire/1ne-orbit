// SPDX-License-Identifier: MIT
#include "engine_request.h"
#ifdef ORBIT_ENGINE_EMBEDDED
extern const u8 orbit_engine_bin[];
extern const u32 orbit_engine_bin_size;
#endif
static bool engine_available(void){
#ifdef ORBIT_ENGINE_EMBEDDED
 return orbit_engine_bin_size>0;
#else
 return false;
#endif
}
static bool engine_install(void){
#ifdef ORBIT_ENGINE_EMBEDDED
 if(path_mkdirs(ORBIT_ENGINE_ROOT "/.runtime")!=0)return false;
 const char *tmp=ORBIT_ENGINE_PATH ".part";
 FILE *f=fopen(ORBIT_ENGINE_PATH,"rb");
 if(f){u8 block[8192];size_t off=0;bool same=true;while(off<orbit_engine_bin_size){size_t n=orbit_engine_bin_size-off;if(n>sizeof block)n=sizeof block;if(fread(block,1,n,f)!=n||memcmp(block,orbit_engine_bin+off,n)){same=false;break;}off+=n;}if(same&&fgetc(f)!=EOF)same=false;fclose(f);if(same)return true;}
 f=fopen(tmp,"wb");if(!f)return false;
 bool ok=fwrite(orbit_engine_bin,1,orbit_engine_bin_size,f)==orbit_engine_bin_size;
 if(fclose(f))ok=false;
 if(ok){f=fopen(tmp,"rb");if(!f)ok=false;else{u8 block[8192];size_t off=0;while(off<orbit_engine_bin_size){size_t n=orbit_engine_bin_size-off;if(n>sizeof block)n=sizeof block;if(fread(block,1,n,f)!=n||memcmp(block,orbit_engine_bin+off,n)){ok=false;break;}off+=n;}fclose(f);}}
 if(ok&&rename(tmp,ORBIT_ENGINE_PATH)==0)return true;
 if(ok){const char *old=ORBIT_ENGINE_PATH ".previous";if(access(old,F_OK)!=0&&rename(ORBIT_ENGINE_PATH,old)==0){if(rename(tmp,ORBIT_ENGINE_PATH)==0){remove(old);return true;}rename(old,ORBIT_ENGINE_PATH);}}
 remove(tmp);
#endif
 return false;
}
typedef void (*EngineStageCallback)(int,const char*);
static bool engine_handoff_staged(EngineRequest *r,EngineStageCallback stage){
 EngineRequest request=*r;r=&request;
 r->version=ORBIT_ENGINE_ABI;
 if(strlen(g_self_nro_path)>=sizeof r->menu)return false;
 strcpy(r->menu,g_self_nro_path);
 if(stage)stage(1,"Validating game options");
 if(!engine_request_valid(r))return false;
 if(stage)stage(2,"Verifying internal loader");
 if(!engine_install())return false;
 if(stage)stage(3,"Writing handoff");
 if(!engine_request_write(ORBIT_ENGINE_REQUEST,r))return false;
 if(stage)stage(4,"Launching");
 if(R_SUCCEEDED(envSetNextLoad(ORBIT_ENGINE_PATH,"\"" ORBIT_ENGINE_PATH "\""))){g_quit=true;return true;}
 remove(ORBIT_ENGINE_REQUEST);return false;
}
static bool engine_handoff(EngineRequest*r){return engine_handoff_staged(r,NULL);}
/* Recovery occurs before catalog, networking or any transfer threads. */
static bool engine_needs_recovery(void){return access(ORBIT_ENGINE_OWNER,F_OK)==0;}
static bool engine_recover(void){
 if(!engine_needs_recovery())return false;
 EngineRequest r={0};r.mode=ENGINE_RESTORE;return engine_handoff(&r);
}
static const char*engine_mode_label(unsigned m){switch(m){case ENGINE_DIRECT2:return "Direct / Switch 2";case ENGINE_DIRECT1:return "Direct / Switch 1";case ENGINE_LAYERED:return "LayeredFS";default:return "Automatic";}}
static EngineRequest game_engine_options;
static void engine_options_load(const char *path){
 if(!strcmp(game_engine_options.game,path))return;
 memset(&game_engine_options,0,sizeof game_engine_options);
 game_engine_options.version=ORBIT_ENGINE_ABI;
 snprintf(game_engine_options.game,sizeof game_engine_options.game,"%s",path);
 snprintf(game_engine_options.menu,sizeof game_engine_options.menu,"%s",g_self_nro_path);
 /* Per-game preferences are keyed by path; verify the complete path on read. */
 uint64_t key=1469598103934665603ull;for(const unsigned char*p=(const unsigned char*)path;*p;p++)key=(key^*p)*1099511628211ull;
 char file[128];snprintf(file,sizeof file,ORBIT_ENGINE_ROOT "/%016llx.cfg",(unsigned long long)key);
 EngineRequest saved;char prev[144];snprintf(prev,sizeof prev,"%s.previous",file);
 bool valid=engine_request_read(file,&saved);
 if(!valid&&access(file,F_OK)!=0&&engine_request_read(prev,&saved)&&!strcmp(saved.game,path)&&saved.mode<ENGINE_RESTORE){valid=true;rename(prev,file);}
 if(valid&&!strcmp(saved.game,path)&&saved.mode<ENGINE_RESTORE)game_engine_options=saved;
 snprintf(game_engine_options.menu,sizeof game_engine_options.menu,"%s",g_self_nro_path);
}
static bool engine_options_save(void){
 uint64_t key=1469598103934665603ull;for(const unsigned char*p=(const unsigned char*)game_engine_options.game;*p;p++)key=(key^*p)*1099511628211ull;
 char file[128];snprintf(file,sizeof file,ORBIT_ENGINE_ROOT "/%016llx.cfg",(unsigned long long)key);
 return path_mkdirs(ORBIT_ENGINE_ROOT)==0&&engine_request_write(file,&game_engine_options);
}
static void engine_options_edit(const char *path){
 engine_options_load(path);EngineRequest old=game_engine_options;
 EngineRequest *r=&game_engine_options;char buf[512],initial[32];
 snprintf(initial,sizeof initial,"%u",r->mode);
 if(!prompt_text("Game launch mode","0 Auto / 1 Direct SW2 / 2 Direct SW1 / 3 LayeredFS",initial,buf,sizeof buf))return;
 if(strlen(buf)!=1||buf[0]<'0'||buf[0]>'3'){set_status("Invalid mode");return;}
 r->mode=(uint32_t)(buf[0]-'0');
 if(r->mode==ENGINE_DIRECT2||r->mode==ENGINE_AUTO){snprintf(initial,sizeof initial,"%u",r->loader_mb);if(prompt_text("Loader memory","0 automatic, 128 to 2048 MB",initial,buf,sizeof buf)){char*e;unsigned long v=strtoul(buf,&e,10);if(!*buf||*e||v>2048||(v&&v<128))goto invalid;r->loader_mb=v;}}
 if(prompt_text("Game language","Empty = system default, e.g. en-US",r->language,buf,sizeof buf)){if(strlen(buf)>=sizeof r->language)goto invalid;strcpy(r->language,buf);}
 if(r->mode==ENGINE_LAYERED){
  snprintf(initial,sizeof initial,"%016llx",(unsigned long long)r->donor);
  if(prompt_text("LayeredFS donor title ID","16 hexadecimal digits, zero = automatic",initial,buf,sizeof buf)){if(strlen(buf)!=16)goto invalid;char*e;unsigned long long v=strtoull(buf,&e,16);if(*e)goto invalid;r->donor=v;}
  snprintf(initial,sizeof initial,"%u",r->gpu_mb);
  if(prompt_text("Graphics memory","0 = game default, 32 to 512 MB",initial,buf,sizeof buf)){char*e;unsigned long v=strtoul(buf,&e,10);if(!*buf||*e||v>512||(v&&v<32))goto invalid;r->gpu_mb=v;}
  if(prompt_text("Optional update","Local update path, empty = none",r->update,buf,sizeof buf))strcpy(r->update,buf);
  for(int i=0;i<4;i++){char h[32];snprintf(h,sizeof h,"Optional DLC %d",i+1);if(!prompt_text(h,"Local DLC path, empty = none",r->dlc[i],buf,sizeof buf))break;strcpy(r->dlc[i],buf);if(!buf[0])break;}
 }
 if(!engine_request_valid(r)||!engine_options_save())goto invalid;
 set_status("Game options saved: %s",engine_mode_label(r->mode));return;
invalid:
 game_engine_options=old;set_status("Invalid game option or cannot save");
}
