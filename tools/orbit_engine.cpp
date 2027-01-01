// SPDX-License-Identifier: GPL-2.0-or-later
// Private AllNROStore boot component, linked with the pinned N Launcher engine.
// No upstream menu, updater or library scanning is executed.
#include <switch.h>
#include "engine_request.h"
#include "game_metadata.h"
#include "gui.hpp"
#include "nx2link/frame_acquire.hpp"
#include "nx2link/input.hpp"
#include "nx2link/program.hpp"
#include "nx2link/cache.hpp"
#include "nx2link/crypto.hpp"
#include "nx2link/sw1_container.hpp"
#include "nx2link/profile.hpp"
#include "lfs/lfs_run.h"
#include "lfs/standin_nso.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <unistd.h>
extern "C" {
struct CpuWindow; CpuWindow* cpuwinGet(NWindow*);
Result cpuwinWaitImage(CpuWindow*,u32);
Result cpuwinPresentImage(CpuWindow*,u32);
u32 cpuwinPixelOffset(u32,u32,u32);
#include "compat_core.h"
void sha_begin(Sha* s){sha256ContextCreate(reinterpret_cast<Sha256Context*>(s->opaque));}
void sha_add(Sha* s,const void* p,size_t n){sha256ContextUpdate(reinterpret_cast<Sha256Context*>(s->opaque),p,n);}
void sha_end(Sha* s,u8 out[32]){sha256ContextGetHash(reinterpret_cast<Sha256Context*>(s->opaque),out);}
extern const unsigned char nl_runtime_begin[],nl_runtime_end[],nl_sw1_runtime_begin[],nl_sw1_runtime_end[];
}
static_assert(sizeof(Sha256Context)<=sizeof(Sha::opaque));
namespace fs=std::filesystem;
using namespace nx2link;
using namespace SwitchFrontend::Ui;
static constexpr const char *root=ORBIT_ENGINE_ROOT;
static EngineRequest req{};
static PadState pad;
static Framebuffer fb{};
static Canvas canvas;
static Font font;
static bool display_ready;
static u64 last_update{};
static bool exists_file(const char*p){return access(p,F_OK)==0;}
static bool foreign_state(){return exists_file(ORBIT_ENGINE_FOREIGN)||exists_file(ORBIT_ENGINE_FOREIGN2);}
static void paint(const std::string& heading,const std::string& detail,double fraction=-1,const char* footer="B  Cancel"){
 if(!display_ready)return;
 /* Match AllNROStore's standard progress panel and bar geometry so the
  * external "Preparing" screen is visually consistent with install/download
  * progress inside the app. */
 const auto bg=MakeColor(9,17,32),panel=MakeColor(18,34,55),white=MakeColor(245,249,255),cyan=MakeColor(104,208,255),muted=MakeColor(162,181,209),track=MakeColor(39,59,86);
 canvas.Clear(bg);
 canvas.FillRoundRect(124,104,1118,201,18,panel);
 canvas.FillRoundRect(154,134,58,58,15,MakeColor(15,48,85));
 canvas.FillRoundRect(168,150,10,26,4,MakeColor(59,223,235));
 canvas.FillRoundRect(181,142,10,42,4,MakeColor(73,154,250));
 canvas.FillRoundRect(194,135,10,56,4,MakeColor(138,121,253));
 font.Draw(canvas,233,135,heading,26,white);
 int y=174;for(size_t i=0;i<detail.size()&&y<212;){size_t e=std::min(i+76,detail.size());size_t nl=detail.find('\n',i);if(nl<e)e=nl;else if(e<detail.size()){size_t sp=detail.rfind(' ',e);if(sp!=std::string::npos&&sp>i)e=sp;}font.Draw(canvas,155,y,detail.substr(i,e-i),18,muted);y+=24;i=e;while(i<detail.size()&&(detail[i]==' '||detail[i]=='\n'))++i;}
 if(fraction>=0){canvas.FillRoundRect(155,224,1050,8,4,track);int w=int(1050*std::clamp(fraction,0.0,1.0));if(w>0)canvas.FillRoundRect(155,224,w,8,w<8?w/2:4,cyan);}
 char pct[16];std::snprintf(pct,sizeof pct,"%d%%",int(100*std::clamp(fraction,0.0,1.0)));
 font.Draw(canvas,1146,251,pct,23,cyan);
 font.Draw(canvas,155,265,footer,18,muted);
 void* image=nullptr;auto* win=cpuwinGet(fb.win);
 auto rc=acquire_cpu_frame(fb,image,[&](u32 slot)->Result{return win?cpuwinWaitImage(win,slot):MAKERESULT(Module_Libnx,LibnxError_NotInitialized);});
 if(R_SUCCEEDED(rc)){copy_frame(image,canvas.Data(),1280,720,[](u32 x,u32 y){return cpuwinPixelOffset(1280,x,y);});armDCacheFlush(image,fb.fb_size);cpuwinPresentImage(win,u32(fb.win->cur_slot));}
}
static bool screen_init(){
 padConfigureInput(1,HidNpadStyleSet_NpadStandard);padInitializeDefault(&pad);
 canvas.Resize(1280,720);
 display_ready=R_SUCCEEDED(framebufferCreate(&fb,nwindowGetDefault(),1280,720,PIXEL_FORMAT_RGBA_8888,2));
 return display_ready;
}
static void check_cancel(){
 if(!appletMainLoop())throw std::runtime_error("Canceled. Original game preserved.");
 padUpdate(&pad);if(padGetButtonsDown(&pad)&HidNpadButton_B)throw std::runtime_error("Canceled. Original game preserved.");
}
static void progress(const std::string& msg,double f){
 std::string label=msg;for(const auto& term:std::vector<std::pair<std::string,std::string>>{{"Preparando cache","Preparing cache"},{"Preparando","Preparing"},{"Verificando","Checking"},{"Carregando","Loading"}}){size_t at=0;while((at=label.find(term.first,at))!=std::string::npos){label.replace(at,term.first.size(),term.second);at+=term.second.size();}}
 check_cancel();u64 now=armTicksToNs(armGetSystemTick());
 if(now-last_update>=100000000ull){paint("Preparing game",label,f);last_update=now;}
}
static bool confirm(const std::string& title,const std::string& question){
 if(!display_ready)return false;
 padUpdate(&pad);while(appletMainLoop()&&(padGetButtons(&pad)&(HidNpadButton_A|HidNpadButton_B))){padUpdate(&pad);svcSleepThread(16000000);}
 paint(title,question,-1,"A  Continue      B  Cancel");
 while(appletMainLoop()){padUpdate(&pad);u64 b=padGetButtonsDown(&pad);if(b&HidNpadButton_B)return false;if(b&HidNpadButton_A)return true;svcSleepThread(16000000);}
 return false;
}
static void result(const std::string& msg){std::ofstream f(ORBIT_ENGINE_RESULT,std::ios::trunc);f<<msg.substr(0,180)<<"\n";}
static bool handoff(const std::string& loader,const std::string& args){return R_SUCCEEDED(envSetNextLoad(loader.c_str(),args.c_str()));}
static void return_menu(const std::string& msg){
 result(msg);if(!handoff(req.menu,std::string("\"")+req.menu+"\""))paint("Return failed","Open AllNROStore again.",-1,"Close application");
}
static std::string hexid(uint64_t id){char b[17];std::snprintf(b,sizeof b,"%016llx",(unsigned long long)id);return b;}
static void install_blob(const std::string& file,const unsigned char*b,const unsigned char*e){
 size_t n=reinterpret_cast<uintptr_t>(e)-reinterpret_cast<uintptr_t>(b);
 if(!n)throw std::runtime_error("Embedded loader missing");
 fs::create_directories(fs::path(file).parent_path());
 std::error_code ec;
 if(fs::file_size(file,ec)==n&&!ec){std::ifstream in(file,std::ios::binary);std::vector<uint8_t> v(n);in.read(reinterpret_cast<char*>(v.data()),n);if(in&&digest256(v.data(),v.size())==digest256(b,n))return;}
 const std::string tmp=file+".part";
 {std::ofstream out(tmp,std::ios::binary|std::ios::trunc);out.write(reinterpret_cast<const char*>(b),n);out.close();if(!out)throw std::runtime_error("Cannot write loader");}
 {std::ifstream in(tmp,std::ios::binary);std::vector<uint8_t> v(n);in.read(reinterpret_cast<char*>(v.data()),n);if(!in||digest256(v.data(),v.size())!=digest256(b,n))throw std::runtime_error("Loader integrity check failed");}
 fs::remove(file,ec);fs::rename(tmp,file);
}
static uint64_t base_nup(Input& input){
 auto inv=inspect(input);uint64_t id=0;auto rank=[](uint64_t t){return ((t>>56)==4?16u:0u)|unsigned(t&15);};
 for(auto& p:inv.packages)if(p.kind==0&&p.title&&(!id||rank(p.title)>rank(id)))id=p.title;
 // Upstream supports self-contained NUPs whose CNMT kind is Update.
 // Preparation still validates actual program files; a partial patch is not
 // allowed to launch merely because a title ID is present.
 if(!id)for(auto&p:inv.packages)if(p.kind==1&&p.title&&(!id||rank(p.title)>rank(id)))id=p.title;
 if(!id)throw std::runtime_error("No base or self-contained update in NUP");return id;
}
static KeySet local_keys(){
 KeySet keys;std::string err;
 const char* canonical="sdmc:/switch/prod.keys";
 const char* fallback="sdmc:/switch/orbit-engine/prod.keys";
 const char* path=exists_file(canonical)?canonical:fallback;
 if(!load_prod_keys(fs::path(path),keys,err))
  throw std::runtime_error(std::string("Local prod.keys unavailable or invalid at ")+path+". "+err+" Check your own console's local key file.");
 return keys;
}
static bool read_owner(std::string& home){
 std::ifstream f(ORBIT_ENGINE_OWNER);return bool(std::getline(f,home))&&home.rfind(std::string(root)+"/",0)==0&&home.size()<256&&engine_sd_path(home.c_str(),home.size()+1,0);
}
static bool state_owned(const std::string& home){
 std::ifstream f(ORBIT_ENGINE_STATE);std::string l;bool match=false,save=false;while(std::getline(f,l)){if(!l.empty()&&l.back()=='\r')l.pop_back();if(l=="home\t"+home)match=true;if(l=="saves\t0")save=true;}return match&&save;
}
static bool restore(){
 if(foreign_state())throw std::runtime_error("Another LayeredFS session is pending. Nothing restored.");
 std::string home;if(!read_owner(home))throw std::runtime_error("Invalid recovery marker; files preserved.");
 if(exists_file(ORBIT_ENGINE_STATE)){
  if(!state_owned(home))throw std::runtime_error("Recovery ownership unclear. Files preserved.");
  paint("Restoring game","Recovering the previous LayeredFS session.",-1,"Please wait");
  char msg[512]{};if(lfs_put_back(msg,sizeof msg)||lfs_in_place())throw std::runtime_error(msg[0]?msg:"Recovery incomplete. Files preserved.");
 }
 if(remove(ORBIT_ENGINE_OWNER)!=0)throw std::runtime_error("Unable to clear recovery marker");
 return true;
}
static void owner(const std::string& home){
 if(foreign_state()||lfs_in_place()||exists_file(ORBIT_ENGINE_OWNER))throw std::runtime_error("Previous LayeredFS session pending");
 const auto tmp=std::string(ORBIT_ENGINE_OWNER)+".part";
 std::ofstream f(tmp,std::ios::trunc);f<<home<<"\n";f.close();if(!f||std::rename(tmp.c_str(),ORBIT_ENGINE_OWNER))throw std::runtime_error("Cannot create recovery marker");
}
static void direct2(Input& input,uint64_t id){
 if((id>>56)!=4)throw std::runtime_error("Direct Switch 2 requires a native Switch 2 NUP");
 if(req.update[0]||req.dlc[0][0])throw std::runtime_error("Separate update/DLC paths require LayeredFS; use a prepared NUP for Direct.");
 prepare_program(input,[](const std::string& line){progress(line,-1);});
 prepare_cache(input,std::string(root)+"/content",progress);
 std::string loader=std::string(root)+"/.runtime/n-launcher-game.nro";
 install_blob(loader,nl_runtime_begin,nl_runtime_end);check_cancel();
 if(!handoff(loader,launch_arguments(loader,req.game,req.menu,req.loader_mb,req.language)))throw std::runtime_error("Direct Switch 2 handoff rejected");
}
static bool complete_compat(const std::string&dir){
 for(int i=0;i<COMPAT_MODULES;i++){
  const auto p=dir+"/compat"+std::to_string(i)+".nso.zst";
  std::error_code ec;auto n=fs::file_size(p,ec);
  if(ec||n<4||n>256ull*1024*1024)return false;
  std::ifstream in(p,std::ios::binary);unsigned char magic[4]{};
  in.read(reinterpret_cast<char*>(magic),4);
  if(!in||memcmp(magic,"\x28\xb5\x2f\xfd",4))return false;
 }
 return true;
}
static bool compat_ready(){return complete_compat(std::string(root)+"/compat");}
// std::filesystem::copy_file may call unsupported copy/metadata syscalls
// on libounce. Copy only verified local modules with ordinary SD file I/O.
static void copy_compat_stream(const std::string& src,const std::string& dst){
 struct FileCloser{void operator()(FILE*f)const{if(f)fclose(f);}};
 std::unique_ptr<FILE,FileCloser> in(fopen(src.c_str(),"rb")),out(fopen(dst.c_str(),"wb"));
 if(!in||!out)throw std::runtime_error("Cannot open local compatibility module");
 std::vector<unsigned char> buffer(256*1024);
 uint64_t copied=0;size_t n;
 while((n=fread(buffer.data(),1,buffer.size(),in.get()))!=0){
  check_cancel();
  if(fwrite(buffer.data(),1,n,out.get())!=n)throw std::runtime_error("Cannot write compatibility module (check SD free space)");
  copied+=n;
 }
 if(ferror(in.get())||copied<4||fflush(out.get())!=0)throw std::runtime_error("Compatibility module copy incomplete");
 if(fclose(out.release())!=0)throw std::runtime_error("Cannot finish compatibility module copy");
 if(fseek(in.get(),0,SEEK_SET)!=0)throw std::runtime_error("Cannot verify compatibility source");
 std::unique_ptr<FILE,FileCloser> verify(fopen(dst.c_str(),"rb"));
 if(!verify)throw std::runtime_error("Cannot verify compatibility destination");
 std::vector<unsigned char> check(buffer.size());
 while((n=fread(buffer.data(),1,buffer.size(),in.get()))!=0){
  check_cancel();
  if(fread(check.data(),1,n,verify.get())!=n||memcmp(buffer.data(),check.data(),n)!=0)
   throw std::runtime_error("Compatibility module checksum mismatch");
 }
 if(ferror(in.get())||fgetc(verify.get())!=EOF||ferror(verify.get()))throw std::runtime_error("Compatibility module verification failed");
}
static bool import_local_compat(){
 const std::string dir=std::string(root)+"/compat",stage=dir+".import";
 // Only actual local files previously prepared from this user's console.
 // No external launcher executable or network download is used.
 const char* sources[]={"sdmc:/switch/n-launcher/compat","sdmc:/nx2-flow/compat"};
 for(const char*src:sources){
  if(!complete_compat(src))continue;
  if(fs::exists(stage))throw std::runtime_error("Compatibility import staging folder already exists");
  if(fs::exists(dir)&&fs::exists(dir+".previous"))throw std::runtime_error("Previous compatibility backup exists");
  fs::create_directories(stage);
  try{
   for(int k=0;k<COMPAT_MODULES;k++){check_cancel();auto name="compat"+std::to_string(k)+".nso.zst";paint("Preparing Switch 1","Importing local module "+std::to_string(k+1)+" of "+std::to_string(COMPAT_MODULES),double(k)/COMPAT_MODULES);copy_compat_stream(std::string(src)+"/"+name,stage+"/"+name);}
   if(!complete_compat(stage))throw std::runtime_error("Local compatibility import incomplete");
   if(fs::exists(dir))fs::rename(dir,dir+".previous");
   try{fs::rename(stage,dir);}catch(...){if(!fs::exists(dir)&&fs::exists(dir+".previous"))fs::rename(dir+".previous",dir);throw;}
   return true;
  }catch(...){std::error_code ec;fs::remove_all(stage,ec);throw;}
 }
 return false;
}
static void local_compat(){
 if(compat_ready()||import_local_compat())return;
 // The source-based upstream compatibility setup is local and opt-in.
 // Never bundle or send the host's proprietary modules elsewhere.
 if(!confirm("Switch 1 Direct setup","One-time preparation from the currently running compatible Switch 1 host. No modules are sent over the network. Continue?"))throw std::runtime_error("Compatibility setup canceled");
 static Piece pieces[256];u32 count=0;u64 at=0;
 for(int rounds=0;rounds<100000;++rounds){MemoryInfo mi{};u32 pi=0;
  if(R_FAILED(svcQueryMemory(&mi,&pi,at)))break;u32 type=mi.type&0xFFu;
  if((type==MemType_CodeStatic||type==MemType_CodeMutable)&&count<256)pieces[count++]=Piece{reinterpret_cast<const u8*>(mi.addr),mi.addr,mi.size,mi.perm&7u,type};
  u64 next=mi.addr+mi.size;if(next<=at)break;at=next;
 }
 Module modules[COMPAT_MODULES]{};char why[300]{};
 if(compat_find(pieces,count,modules,why,sizeof why)!=COMPAT_MODULES)throw std::runtime_error("SW1 compatibility cache missing. Open homebrew over a compatible installed Switch 1 game once to prepare local modules, then retry. Existing locally prepared compatibility files are reused automatically.");
 for(const auto&m:modules)if(m.relocated)throw std::runtime_error("Current host already relocated its modules. Reopen AllNROStore from a fresh compatible SW1 host.");
 std::string dir=std::string(root)+"/compat",stage=dir+".part";std::error_code ec;
 fs::create_directories(stage);
 for(int k=0;k<COMPAT_MODULES;k++){
  check_cancel();std::string path=stage+"/compat"+std::to_string(k)+".nso.zst";
  paint("Preparing Switch 1","Preparing module "+std::to_string(k+1)+" of "+std::to_string(COMPAT_MODULES),double(k)/COMPAT_MODULES);
  if(compat_write(&modules[k],path.c_str(),9,nullptr,nullptr,why,sizeof why))throw std::runtime_error(why[0]?why:"Compatibility setup failed");
  if(fs::file_size(path)==0)throw std::runtime_error("Empty compatibility module");
 }
 if(fs::exists(dir)){std::string backup=dir+".previous";if(fs::exists(backup))throw std::runtime_error("Previous compatibility backup exists");fs::rename(dir,backup);}
 fs::rename(stage,dir);
}
static void direct1(const Sw1Metadata& m){
 if(m.platform!=PlatformKind::Switch1||m.is_update||m.is_dlc)throw std::runtime_error("Direct Switch 1 requires a base Switch 1 NSP/XCI");
 if(req.update[0]||req.dlc[0][0])throw std::runtime_error("Separate update/DLC paths require LayeredFS.");
 local_compat();
 {std::ofstream f(std::string(root)+"/menu.cfg",std::ios::trunc);f<<"game_language="<<req.language<<"\n";f.close();if(!f)throw std::runtime_error("Cannot save game language");}
 std::string loader=std::string(root)+"/.runtime/n-launcher-sw1.nro";
 install_blob(loader,nl_sw1_runtime_begin,nl_sw1_runtime_end);check_cancel();
 /* SW1 runtime has its own argument protocol, unlike the SW2 loader. */
 auto q=[](const std::string& arg){return "\""+arg+"\"";};
 const auto args=q(loader)+" "+q(req.game)+" "+q(std::string("menu=")+req.menu)+" "+q("by=AllNROStore");
 if(!handoff(loader,args))throw std::runtime_error("Direct Switch 1 handoff rejected");
}
static bool no_foreign(){return !foreign_state()&&!lfs_in_place()&&!exists_file(ORBIT_ENGINE_OWNER);}
static void layered(Input& input,ContainerKind kind,uint64_t id,const KeySet* keys){
 if(!no_foreign())throw std::runtime_error("Previous LayeredFS session pending.");
 LfsSupport support{};lfs_support(&support);
 if(!support.usable)throw std::runtime_error(support.why);
 std::string data=std::string(root)+"/"+hexid(id),home=data+"/game",saves=data+"/lfs-save",mods=data+"/mods",aoc=data+"/aoc";
 fs::create_directories(data);fs::create_directories(saves);
 Sw1ExtractInfo info;std::string err;
 if(kind==ContainerKind::Nup){
  if(req.update[0]||req.dlc[0][0])throw std::runtime_error("Separate update/DLC paths are supported for NSP/XCI/NSZ, not NUP.");
  if(!extract_nup_for_layered(input,home,info,progress,err,false))throw std::runtime_error(err);
 }else{
  std::unique_ptr<Input> update;
  if(req.update[0]){update=std::make_unique<Input>(fs::path(req.update));Sw1Metadata meta;if(!read_sw1_metadata(*update,*keys,meta,err)||!meta.is_update||meta.base_title_id!=id)throw std::runtime_error("Update does not match selected base game");}
  if(!extract_sw1_for_layered(input,*keys,home,info,progress,err,update.get(),update!=nullptr))throw std::runtime_error(err);
  for(auto& path:req.dlc)if(path[0]){Input d{fs::path(path)};uint32_t index=0;if(!extract_aoc_for_layered(d,*keys,aoc,id,index,progress,err))throw std::runtime_error(err);}
 }
 if(info.kind==4)throw std::runtime_error("32-bit LayeredFS requires a save strategy not enabled in this beta.");
 lfs_ensure_standin_nso();
 LfsGame g{};g.home=home.c_str();g.data=data.c_str();g.saves=saves.c_str();g.mods=fs::is_directory(mods)?mods.c_str():nullptr;g.aoc=aoc.c_str();g.name=info.title.empty()?req.game:info.title.c_str();g.title=info.title_id;g.kind=info.kind;g.aspace=info.aspace;g.save=info.save_size;g.journal=info.journal_size;g.mode=req.donor?3:0;g.chosen=req.donor;g.whole=1;g.standin=1;g.sdsaves=1;g.gpu_mb=req.gpu_mb;g.lang=req.language;
 LfsPreview preview{};if(lfs_preview(&g,&preview))throw std::runtime_error(preview.why);
 if(preview.small||preview.bits_unknown||preview.services[0]||preview.card_out)throw std::runtime_error("Donor or SD-save safety check failed. Choose another installed title.");
 if(!confirm("LayeredFS confirmation",std::string("Use installed title: ")+preview.name+" ("+hexid(preview.donor)+"). Game saves remain on SD. Return to AllNROStore after closing the game to restore the previous state."))throw std::runtime_error("Canceled");
 g.mode=3;g.chosen=preview.donor;owner(home);
 char msg[512]{};paint("Starting game","Preparing LayeredFS. Please wait.",-1,"Do not interrupt");
 int rc=lfs_launch(&g,msg,sizeof msg);
 if(rc==0){if(display_ready)framebufferClose(&fb);svcExitProcess();}
 // No deferred/manual donor launch in this beta: restore immediately on a failed handoff.
 restore();throw std::runtime_error(msg[0]?msg:"LayeredFS launch failed");
}
static bool cache_sw_metadata(const std::string&path,const Sw1Metadata&meta){
 if(path.size()>=sizeof(GameMetadata::path)||!meta.title_id)return false;
 GameMetadata m{};m.magic=GAME_META_MAGIC;m.stamp=game_meta_stamp(path.c_str());
 m.title_id=meta.title_id;m.base_id=meta.base_title_id;m.role=meta.is_dlc?2:meta.is_update?1:0;
 std::snprintf(m.path,sizeof m.path,"%s",path.c_str());
 std::snprintf(m.title,sizeof m.title,"%s",meta.title.c_str());
 std::snprintf(m.author,sizeof m.author,"%s",meta.publisher.c_str());
 std::snprintf(m.version,sizeof m.version,"%s",meta.display_version.c_str());
 if(meta.icon.size()>=8&&meta.icon.size()<=GAME_META_ICON_MAX&&
    ((meta.icon[0]==255&&meta.icon[1]==216)||!memcmp(meta.icon.data(),"\x89PNG\r\n\x1a\n",8)))m.art_size=meta.icon.size();
 fs::create_directories(GAME_META_ROOT);
 return game_meta_write(&m,meta.icon.data())!=0;
}
static void scan_metadata(){
 std::vector<std::string> paths;
 auto gather=[&](auto&&self,const fs::path&path,int depth)->void{
  if(paths.size()>=256||depth>3)return;
  auto kind=detect_container_kind(path.string());
  if(kind==ContainerKind::Nsp||kind==ContainerKind::Xci||kind==ContainerKind::Nsz){paths.push_back(path.string());return;}
  if(kind==ContainerKind::Nup)return;
  std::error_code ec;if(!fs::is_directory(path,ec)||fs::is_symlink(path,ec))return;
  for(const auto&e:fs::directory_iterator(path)){
   const auto name=e.path().filename().string();if(name.empty()||name[0]=='.'||name=="covers")continue;
   if(paths.size()>=256)break;self(self,e.path(),depth+1);
  }
 };
 gather(gather,fs::path(req.game),0);
 if(paths.empty()){return_menu("No NSP, XCI or NSZ files found");return;}
 unsigned saved=0,cached=0,failed=0;KeySet keys;bool keys_loaded=false;
 for(size_t k=0;k<paths.size();k++){
  check_cancel();
  paint("Local game metadata","Inspecting "+std::to_string(k+1)+" / "+std::to_string(paths.size()),double(k)/paths.size());
  GameMetadata existing;if(game_meta_read(paths[k].c_str(),&existing)){cached++;continue;}
  if(!keys_loaded){keys=local_keys();keys_loaded=true;}
  try{Input input{fs::path(paths[k])};Sw1Metadata meta;std::string err;
   if(read_sw1_metadata(input,keys,meta,err)&&cache_sw_metadata(paths[k],meta))saved++;else failed++;
  }catch(const std::exception&){failed++;}
 }
 return_menu("Local metadata: "+std::to_string(saved)+" saved, "+std::to_string(cached)+" cached, "+std::to_string(failed)+" unreadable");
}
int main(){
 if(!engine_request_read(ORBIT_ENGINE_REQUEST,&req))return 1;
 if(remove(ORBIT_ENGINE_REQUEST)!=0)return 1;
 try {
  if(!screen_init())throw std::runtime_error("Internal engine display unavailable");
  if(req.mode==ENGINE_RESTORE){restore();return_menu("Previous LayeredFS session restored");}
  else if(req.mode==ENGINE_INSPECT){std::ofstream marker(std::string(root)+"/return-games");marker.close();scan_metadata();}
  else{
   if(!no_foreign())throw std::runtime_error("Previous LayeredFS session pending");
   paint("Preparing game","Reading local metadata.",0);
   ContainerKind kind=detect_container_kind(req.game);
   Input input{fs::path(req.game)};uint64_t id=0;Sw1Metadata meta;KeySet keys;
   if(kind==ContainerKind::Nup)id=base_nup(input);
   else if(kind==ContainerKind::Nsp||kind==ContainerKind::Nsz||kind==ContainerKind::Xci){
    keys=local_keys();std::string err;if(!read_sw1_metadata(input,keys,meta,err)||!meta.base_title_id||meta.is_update||meta.is_dlc)throw std::runtime_error("Invalid base game: "+err);id=meta.base_title_id;
    try{cache_sw_metadata(req.game,meta);}catch(const std::exception&){}
   }else throw std::runtime_error("Unsupported container");
   unsigned mode=req.mode;
   if(!envHasNextLoad()||smGetServiceOverride(smEncodeName("ldr:ro"))==INVALID_HANDLE)
     throw std::runtime_error("This session does not allow native game launch. Reopen AllNROStore in an active compatible homebrew session.");
   if(mode==ENGINE_AUTO){
     if(kind==ContainerKind::Nup&&(id>>56)==4)mode=ENGINE_DIRECT2;
     else if((kind==ContainerKind::Nsp||kind==ContainerKind::Xci)&&meta.platform==PlatformKind::Switch1)mode=ENGINE_DIRECT1;
     else throw std::runtime_error("Direct is unavailable for this format. Open game Options with Y and choose a supported mode.");
   }
   if(mode==ENGINE_DIRECT2){if(kind!=ContainerKind::Nup)throw std::runtime_error("Direct Switch 2 supports NUP");direct2(input,id);}
   else if(mode==ENGINE_DIRECT1){if(kind!=ContainerKind::Nsp&&kind!=ContainerKind::Xci)throw std::runtime_error("Direct Switch 1 supports NSP/XCI");direct1(meta);}
   else layered(input,kind,id,kind==ContainerKind::Nup?nullptr:&keys);
  }
 }catch(const std::exception& e){
  result(e.what());
  if(display_ready)confirm("Operation stopped",e.what());
  if(!exists_file(ORBIT_ENGINE_OWNER)&&req.mode!=ENGINE_RESTORE)return_menu(e.what());
  // Recovery failures do not return into the main app and start its transfer services.
 }
 if(display_ready)framebufferClose(&fb);
 return 0;
}
