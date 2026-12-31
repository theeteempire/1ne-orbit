// SPDX-License-Identifier: MIT
// Read-only metadata inspection; no game code, cryptographic keys or saves are touched.
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include "game_library.h"
#include "game_metadata.h"
#include <dirent.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <errno.h>
#include <inttypes.h>
#include <ctype.h>

static int suffix(const char *n,const char *s){size_t a=strlen(n),b=strlen(s);return a>=b&&!strcasecmp(n+a-b,s);}
bool games_path_valid(const char *p){return p&&*p&&strlen(p)<GAME_PATH-1&&!strstr(p,"..")&&!strchr(p,'\\')&&!strchr(p,'"')&&!strchr(p,'\n')&&!strchr(p,'\r');}
static int cmp(const void *a,const void *b){return strcasecmp(((const GameEntry*)a)->title,((const GameEntry*)b)->title);}
static uint32_t le32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static uint64_t le64(const unsigned char *p){return le32(p)|((uint64_t)le32(p+4)<<32);}
static bool bounds(uint64_t a,uint64_t n,uint64_t max){return a<=max&&n<=max-a;}

/* The logical file may span a FAT32 directory of numeric pieces 00,01,... .
 * Reopen only the pieces touched by small metadata reads, never concatenate. */
typedef struct {const char *name; uint64_t total, sizes[1000]; unsigned count; bool split;} Reader;
static bool part_path(char *out,size_t cap,const char *name,unsigned i){
 int n=snprintf(out,cap,"%s/%02u",name,i);return n>0&&(size_t)n<cap;
}
static bool reader_open(Reader *r,const char *p){
 memset(r,0,sizeof *r);r->name=p;struct stat st;
 if(lstat(p,&st))return false;
 if(S_ISREG(st.st_mode)){if(st.st_size<=0)return false;r->total=(uint64_t)st.st_size;r->count=1;r->sizes[0]=r->total;return true;}
 if(!S_ISDIR(st.st_mode))return false;
 r->split=true;
 for(unsigned i=0;i<1000;i++){char part[GAME_PATH];if(!part_path(part,sizeof part,p,i))return false;
  if(lstat(part,&st)){if(errno!=ENOENT)return false;break;}
  if(!S_ISREG(st.st_mode)||st.st_size<=0||UINT64_MAX-r->total<(uint64_t)st.st_size)return false;
  r->sizes[i]=(uint64_t)st.st_size;r->total+=r->sizes[i];r->count++;
 }
 return r->count!=0;
}
static bool read_at(const Reader *r,uint64_t offset,void *buf,size_t len){
 if(!bounds(offset,len,r->total))return false;
 unsigned char *out=buf;
 for(unsigned i=0;i<r->count&&len;i++){
  if(offset>=r->sizes[i]){offset-=r->sizes[i];continue;}
  char part[GAME_PATH];const char *p=r->name;if(r->split){if(!part_path(part,sizeof part,p,i))return false;p=part;}
  uint64_t avail=r->sizes[i]-offset;size_t n=avail<len?(size_t)avail:len;
  FILE *f=fopen(p,"rb");if(!f)return false;
  bool ok=offset<=INT64_MAX&&!fseeko(f,(off_t)offset,SEEK_SET)&&fread(out,1,n,f)==n;
  fclose(f);if(!ok)return false;out+=n;len-=n;offset=0;
 }
 return len==0;
}
static void title_text(GameEntry*g,const unsigned char *p,size_t n){
 size_t k=0;while(k<n&&p[k]&&p[k]>=32&&p[k]!=127)k++;
 if(k>0){if(k>=sizeof g->title)k=sizeof g->title-1;memcpy(g->title,p,k);g->title[k]=0;}
}
static bool image_at(const Reader*r,uint64_t pos,uint64_t len,GameEntry*g){
 unsigned char magic[8]; if(len<8||len>GAME_ART_MAX||!read_at(r,pos,magic,sizeof magic)||!bounds(pos,len,r->total))return false;
 if(!(magic[0]==255&&magic[1]==216)&&memcmp(magic,"\x89PNG\r\n\x1a\n",8))return false;
 g->art_offset=pos;g->art_size=(uint32_t)len;return true;
}
static void nro_metadata(const Reader*r,GameEntry*g){
 unsigned char h[32],aset[56];if(!read_at(r,0,h,sizeof h)||(memcmp(h+16,"NRO0",4)&&memcmp(h+16,"OUN0",4)))return;
 uint64_t base=le32(h+24);if(!read_at(r,base,aset,sizeof aset)||memcmp(aset,"ASET",4))return;
 uint64_t off=le64(aset+8),len=le64(aset+16);
 if(off<=r->total-base)image_at(r,base+off,len,g);
 off=le64(aset+24);len=le64(aset+32);
 if(len>=0x300&&off<=r->total-base&&bounds(base+off,len,r->total)){
  unsigned char language[0x300];
  for(unsigned i=0;i<16&&len>=i*0x300+sizeof language;i++)if(read_at(r,base+off+i*0x300,language,sizeof language)&&language[0]){title_text(g,language,0x200);snprintf(g->author,sizeof g->author,"%.*s",(int)sizeof g->author-1,(char*)language+0x200);break;}
  if(len>=0x3070){unsigned char v[16];if(read_at(r,base+off+0x3060,v,sizeof v))snprintf(g->version,sizeof g->version,"%.*s",16,(char*)v);}
 }
}
bool games_read_nro(const char *path,GameEntry *g){
 if(!g||!games_path_valid(path)||!suffix(path,".nro"))return false;
 Reader r;unsigned char h[32];if(!reader_open(&r,path)||r.split||!read_at(&r,0,h,sizeof h)||(memcmp(h+16,"NRO0",4)&&memcmp(h+16,"OUN0",4)))return false;
 memset(g,0,sizeof *g);g->type=1;snprintf(g->path,sizeof g->path,"%s",path);const char *name=strrchr(path,'/');name=name?name+1:path;snprintf(g->title,sizeof g->title,"%.*s",(int)(strlen(name)-4),name);nro_metadata(&r,g);return true;
}
/* NUP metadata format: header points at table of contents, followed by typed
 * length-delimited metadata. Inspect only base package (no update/DLC launch).
 * Format reference: nx2-flow's public NUP metadata documentation/source. */
static void nup_metadata(const Reader*r,GameEntry*g){
 unsigned char h[128],toc[48],record[64];
 if(!read_at(r,0,h,sizeof h)||memcmp(h,"NUP\1",4))return;
 uint64_t at=le64(h+8),sz=le64(h+16);uint32_t count=le32(h+72);
 if(!count||count>256||sz<48+(uint64_t)count*64||!bounds(at,sz,r->total)||!read_at(r,at,toc,sizeof toc)||memcmp(toc,"TOC\1",4))return;
 uint64_t mpos=0,mid=0;uint32_t mlen=0;int rank=-1;
 for(uint32_t i=0;i<count;i++){
  if(!read_at(r,at+48+(uint64_t)i*64,record,sizeof record))return;
  if(record[24]>1)continue;
  uint64_t id=le64(record),pos=le64(record+32);uint32_t len=le32(record+40);
  if(!id||!len||len>8u*1024u*1024u||!bounds(pos,len,r->total))continue;
  int p=(record[24]==0?64:0)+((id>>56)==4?16:0)+(int)(id&15);
  if(p>rank){rank=p;mid=id;mpos=pos;mlen=len;}
 }
 if(rank<0)return;
 g->title_id=mid;g->role=GAME_BASE;
 /* Accept known numbering only; record starts with NPDM tagged META, if present.
  * For containers without NPDM choose the explicit JPEG/PNG signature only
  * on the two known icon fact numbers. Never scan arbitrary game data. */
 uint64_t pos=mpos,end=mpos+mlen,loc[8]={0};uint32_t lens[8]={0};int origin=-1;
 for(unsigned records=0;records<4096&&bounds(pos,8,end);records++){
  unsigned char f[8],sig[4];if(!read_at(r,pos,f,sizeof f))return;
  unsigned kind=(unsigned)f[0]|((unsigned)f[1]<<8);uint32_t len=le32(f+4);pos+=8;
  if(!bounds(pos,len,end))return;
  if(kind<8&&!lens[kind]){loc[kind]=pos;lens[kind]=len;}
  if(kind<=1&&len>=4&&read_at(r,pos,sig,4)&&!memcmp(sig,"META",4))origin=(int)kind;
  pos+=len;
 }
 if(origin<0){if(lens[2]&&image_at(r,loc[2],lens[2],g))origin=0;else if(lens[3]&&image_at(r,loc[3],lens[3],g))origin=1;else return;}
 if(lens[origin+2])image_at(r,loc[origin+2],lens[origin+2],g);
 if(lens[origin+4]){unsigned char title[256];size_t n=lens[origin+4]<sizeof title?lens[origin+4]:sizeof title;if(read_at(r,loc[origin+4],title,n))title_text(g,title,n);}
 else if(lens[origin+1]>=0x300){unsigned char language[0x300];for(unsigned i=0;i<16&&lens[origin+1]>=i*0x300+sizeof language;i++)if(read_at(r,loc[origin+1]+i*0x300,language,sizeof language)&&language[0]){title_text(g,language,0x200);snprintf(g->author,sizeof g->author,"%.*s",(int)sizeof g->author-1,(char*)language+0x200);break;}}
}
/* Only strip recognized technical tags. Preserve meaningful numbers, subtitles
 * and brackets that belong to the title. No substring-only add-on matching. */
static bool tech_tag(const char *tag,size_t n,int *role,uint64_t *id){
 char t[128];if(!n||n>=sizeof t)return false;
 memcpy(t,tag,n);t[n]=0;
 if(n==16&&(!strncasecmp(t,"01",2)||!strncasecmp(t,"04",2))){
  bool hex=true;for(size_t i=0;i<n;i++)if(!isxdigit((unsigned char)t[i]))hex=false;
  if(hex){*id=strtoull(t,NULL,16);return true;}
 }
 if(!strcasecmp(t,"update")||!strncasecmp(t,"update ",7)||!strcasecmp(t,"upd")||!strcasecmp(t,"patch")){*role=GAME_UPDATE;return true;}
 if(!strcasecmp(t,"dlc")||!strncasecmp(t,"dlc ",4)||!strcasecmp(t,"add-on")||!strcasecmp(t,"addon")){*role=GAME_DLC;return true;}
 if(!strcasecmp(t,"base")||!strcasecmp(t,"USA")||!strcasecmp(t,"EUR")||!strcasecmp(t,"JPN")||!strcasecmp(t,"WORLD")||!strcasecmp(t,"NSP")||!strcasecmp(t,"XCI")||!strcasecmp(t,"NSZ")||!strcasecmp(t,"NUP")||!strcasecmp(t,"eshop"))return true;
 if(!strcasecmp(t,"MULTI")||!strcasecmp(t,"MULTI LANGUAGE")||!strcasecmp(t,"NSW")||!strcasecmp(t,"SWITCH")||!strcasecmp(t,"SWITCH 2")||!strcasecmp(t,"REPACK")||!strcasecmp(t,"DUMP")||!strcasecmp(t,"EUROPE")||!strcasecmp(t,"JAPAN")||!strcasecmp(t,"ASIA"))return true;
 if(!strncasecmp(t,"MULTI",5)&&isdigit((unsigned char)t[5])){bool numeric=true;for(size_t i=5;i<n;i++)if(!isdigit((unsigned char)t[i]))numeric=false;if(numeric)return true;}
 if((t[0]=='v'||t[0]=='V')&&isdigit((unsigned char)t[1])){for(size_t i=1;i<n;i++)if(!isdigit((unsigned char)t[i])&&t[i]!='.')return false;return true;}
 return false;
}
void games_clean_title(const char*filename,char*out,size_t cap,int*role,uint64_t*id){
 if(!cap)return;
 *role=GAME_BASE;*id=0;
 const char*name=strrchr(filename,'/');name=name?name+1:filename;
 size_t n=strlen(name);const char*dot=strrchr(name,'.');
 if(dot&&(suffix(dot,".nro")||suffix(dot,".nup")||suffix(dot,".nsp")||suffix(dot,".xci")||suffix(dot,".nsz")))n=(size_t)(dot-name);
 size_t w=0;
 for(size_t i=0;i<n&&w+1<cap;i++){
  char c=name[i];if(c=='['||c=='('||c=='{'){
   char close=c=='['?']':c=='('?')':'}';size_t j=i+1;while(j<n&&name[j]!=close)j++;
   if(j<n&&tech_tag(name+i+1,j-i-1,role,id)){i=j;continue;}
  }
  if((i==0||!isalnum((unsigned char)name[i-1]))&&i+16<=n&&
    (i+16==n||!isalnum((unsigned char)name[i+16]))&&
    (!strncasecmp(name+i,"01",2)||!strncasecmp(name+i,"04",2))){
    int r=*role;uint64_t parsed=0;
    if(tech_tag(name+i,16,&r,&parsed)&&parsed){*id=parsed;i+=15;continue;}
  }
  if(c=='_'||c=='\t')c=' ';
  if(c==' '&&(!w||out[w-1]==' '))continue;
  out[w++]=c;
 }
 while(w&&(out[w-1]==' '||out[w-1]=='-'||out[w-1]=='_'))w--;
 out[w]=0;
 const char*ends[]={" - Update"," - DLC"," - UPD"};
 for(unsigned i=0;i<sizeof ends/sizeof ends[0];i++)if(suffix(out,ends[i])){
  out[strlen(out)-strlen(ends[i])]=0;*role=i==1?GAME_DLC:GAME_UPDATE;break;
 }
 /* SW1 patch IDs end in 0x800 even when the filename omits "Update". */
 if(*role==GAME_BASE&&(*id>>56)==1&&(*id&0xfff)==0x800)*role=GAME_UPDATE;
 if(!out[0])snprintf(out,cap,"%.*s",(int)n,name);
}
bool games_same_title(const char*a,const char*b){
 while(*a||*b){while(*a&&!isalnum((unsigned char)*a)&&((unsigned char)*a)<128)a++;while(*b&&!isalnum((unsigned char)*b)&&((unsigned char)*b)<128)b++;
 if(tolower((unsigned char)*a)!=tolower((unsigned char)*b))return false;
 if(!*a)return true;
 a++;b++;}return true;
}
static bool addon_matches(const GameEntry*base,const GameEntry*addon){
 if(base->type==1||base->role||!addon->role)return false;
 /* Verified SW1 ID relationships are stronger than filenames. For unknown
    IDs/platforms, require a unique normalized title, not a loose substring. */
 if(base->base_id&&addon->base_id)return base->base_id==addon->base_id;
 if(base->title_id&&addon->title_id&&base->title_id!=addon->title_id){
  if((base->title_id>>56)==1&&(addon->title_id>>56)==1){
   if(addon->role==GAME_UPDATE)return addon->title_id==base->title_id+0x800;
   return addon->title_id>base->title_id+0x1000&&addon->title_id<base->title_id+0x2000;
  }
  return false;
 }
 return games_same_title(base->title,addon->title);
}
static void group_addons(GameLibrary*lib){
 bool grouped[GAME_MAX]={0};unsigned updates[GAME_MAX]={0};
 /* Derive an unlabelled DLC only when exactly one SW1 base ID owns it. */
 for(size_t i=0;i<lib->count;i++){
  GameEntry*a=&lib->entries[i];uint64_t id=a->title_id;
  if(a->type==1||a->role||(id>>56)!=1||!(id&0xfff)||(id&0xfff)>=0x800)continue;
  unsigned matches=0;
  for(size_t j=0;j<lib->count;j++){
   GameEntry*b=&lib->entries[j];if(i==j||b->type==1||b->role||(b->title_id>>56)!=1||(b->title_id&0xfff))continue;
   if(id>b->title_id+0x1000&&id<b->title_id+0x2000)matches++;
  }
  if(matches==1)a->role=GAME_DLC;
 }
 for(size_t i=0;i<lib->count;i++){
  GameEntry*a=&lib->entries[i];if(!a->role||a->type==1)continue;
  size_t match=0,n=0;
  for(size_t b=0;b<lib->count;b++)if(addon_matches(&lib->entries[b],a)){match=b;n++;}
  if(n!=1)continue;
  GameEntry*g=&lib->entries[match];g->addon_count++;grouped[i]=true;
  if(a->role==GAME_UPDATE){
   /* If multiple updates exist, don't guess which is newest. */
   if(++updates[match]==1)memmove(g->update,a->path,strlen(a->path)+1);
   else g->update[0]=0;
  }else{
   for(int k=0;k<4;k++)if(!g->dlc[k][0]){memmove(g->dlc[k],a->path,strlen(a->path)+1);break;}
  }
 }
 size_t w=0;for(size_t i=0;i<lib->count;i++)if(!grouped[i]){if(w!=i)lib->entries[w]=lib->entries[i];w++;}lib->count=w;
}
static bool cover_file(GameEntry*g,const char*stem){
 const char*exts[]={".jpg",".jpeg",".png"};struct stat st;
 for(unsigned i=0;i<3;i++){int n=snprintf(g->cover,sizeof g->cover,"%s%s",stem,exts[i]);if(n>0&&(size_t)n<sizeof g->cover&&!lstat(g->cover,&st)&&S_ISREG(st.st_mode)&&st.st_size>0&&st.st_size<=GAME_ART_MAX)return true;}
 g->cover[0]=0;return false;
}
static bool formatted_cover(GameEntry*g,const char*folder,const char*base){
 char stem[GAME_PATH];int n=snprintf(stem,sizeof stem,"%s/%s",folder,base);return n>0&&(size_t)n<sizeof stem&&cover_file(g,stem);
}
static int scan(GameLibrary *lib,const char *root,const char *folder,unsigned depth){
 DIR *d=opendir(folder);if(!d)return -1;struct dirent *e;
 while((e=readdir(d))){if(e->d_name[0]=='.'||!games_path_valid(e->d_name)||strchr(e->d_name,':'))continue;
 char p[GAME_PATH];int n=snprintf(p,sizeof p,"%s/%s",folder,e->d_name);if(n<0||(size_t)n>=sizeof p)continue;
 struct stat st;if(lstat(p,&st))continue;
 int type=suffix(e->d_name,".nro")?1:suffix(e->d_name,".nup")?2:(suffix(e->d_name,".nsp")||suffix(e->d_name,".xci")||suffix(e->d_name,".nsz"))?3:0;
 if(S_ISDIR(st.st_mode)&&!type){if(depth<2&&strcasecmp(e->d_name,"covers"))scan(lib,root,p,depth+1);continue;}
 if(!type||(!S_ISREG(st.st_mode)&&!(S_ISDIR(st.st_mode)&&type!=1)))continue;
 if(lib->count==GAME_MAX){lib->truncated=true;break;}
 GameEntry *g=&lib->entries[lib->count++];memset(g,0,sizeof *g);g->type=type;strcpy(g->path,p);
 games_clean_title(e->d_name,g->title,sizeof g->title,&g->role,&g->title_id);if(type==1)g->role=GAME_BASE;char *dot;
 char stem[GAME_PATH];strcpy(stem,p);dot=strrchr(stem,'.');if(dot)*dot=0;
 Reader r;if((type==1||type==2)&&reader_open(&r,p)){if(type==1)nro_metadata(&r,g);else nup_metadata(&r,g);}
 if(type==3){GameMetadata meta;if(game_meta_read(p,&meta)){
   g->title_id=meta.title_id;g->base_id=meta.base_id;g->role=(int)meta.role;
   if(meta.title[0])snprintf(g->title,sizeof g->title,"%s",meta.title);
   snprintf(g->author,sizeof g->author,"%s",meta.author);
   snprintf(g->version,sizeof g->version,"%s",meta.version);
   g->art_size=meta.art_size;
 }}
 {char id[17],covers[GAME_PATH];snprintf(id,sizeof id,"%016" PRIx64,game_meta_hash(g->path));n=snprintf(covers,sizeof covers,"%s/covers/selected",root);if(n>0&&(size_t)n<sizeof covers&&formatted_cover(g,covers,id))continue;}
 if(g->title_id){char id[17],covers[GAME_PATH];snprintf(id,sizeof id,"%016" PRIx64,g->title_id);n=snprintf(covers,sizeof covers,"%s/covers/physical",root);if(n>0&&(size_t)n<sizeof covers&&formatted_cover(g,covers,id))continue;}
 if(cover_file(g,stem))continue;
 if(games_path_valid(g->title)&&!strchr(g->title,'/')&&!strchr(g->title,':')&&formatted_cover(g,folder,g->title))continue;
 {char covers[GAME_PATH];n=snprintf(covers,sizeof covers,"%s/covers",root);if(n>0&&(size_t)n<sizeof covers&&games_path_valid(g->title)&&!strchr(g->title,'/')&&!strchr(g->title,':')&&formatted_cover(g,covers,g->title))continue;}
 if(S_ISDIR(st.st_mode)&&formatted_cover(g,p,"cover"))continue;

 if(g->title_id){char id[17],covers[GAME_PATH];snprintf(id,sizeof id,"%016" PRIx64,g->title_id);n=snprintf(covers,sizeof covers,"%s/covers",root);if(n>0&&(size_t)n<sizeof covers&&formatted_cover(g,covers,id))continue;}
 }
 closedir(d);return 0;
}
int games_scan(GameLibrary *lib,const char *folder){if(!lib||!games_path_valid(folder))return -1;lib->count=0;lib->truncated=false;int rc=scan(lib,folder,folder,0);group_addons(lib);qsort(lib->entries,lib->count,sizeof lib->entries[0],cmp);return rc;}
unsigned char *games_embedded_art(const GameEntry *g,size_t *size){
 if(size)*size=0;
 if(!g||!size||!g->art_size||g->art_size>GAME_ART_MAX)return NULL;
 if(g->type==3){
  GameMetadata m;char path[128];if(!game_meta_read(g->path,&m)||m.art_size!=g->art_size||!game_meta_path(path,sizeof path,g->path,".img"))return NULL;
  FILE*f=fopen(path,"rb");if(!f)return NULL;unsigned char*data=malloc(m.art_size);
  bool ok=data&&fread(data,1,m.art_size,f)==m.art_size&&fgetc(f)==EOF&&!ferror(f);fclose(f);
  if(!ok){free(data);return NULL;}*size=m.art_size;return data;
 }
 Reader r;if(!reader_open(&r,g->path))return NULL;
 unsigned char *data=malloc(g->art_size);if(!data)return NULL;
 if(!read_at(&r,g->art_offset,data,g->art_size)){free(data);return NULL;}
 *size=g->art_size;return data;
}

int games_platform(const GameEntry*g){ if(!g||g->type==1)return 0;uint64_t prefix=g->title_id>>56;return prefix==4?2:prefix==1?1:0; }
