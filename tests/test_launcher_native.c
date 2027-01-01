#define _GNU_SOURCE
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <errno.h>
#include <stdarg.h>
#include <assert.h>
#include "game_library.h"
#include "settings.h"
#define MAX_DISCOVERED_NROS 16
#define MAX_NRO_PATH 512
#define SETTINGS_PATH "unused"
typedef uint32_t u32;
typedef uint64_t u64;
typedef struct { int unused; } Ui;
typedef struct {char name[64],version[64],expected[512],registered[512];bool local_only,protected_entry;} HbPackage;
typedef struct {bool update;} InstalledState;
typedef struct { u32*pixels;int width,height; } CachedIcon;
typedef struct {uint32_t kind;int index;} TouchRegion;
enum {TCH_SECTION_ROW=1,TCH_SECTION_ACTION};
enum {HidNpadButton_A=1,HidNpadButton_B=2,HidNpadButton_X=4,HidNpadButton_Y=8,HidNpadButton_Left=16,HidNpadButton_Right=32,HidNpadButton_Up=64,HidNpadButton_Down=128};
static struct {HbPackage items[16];int count;}g_manifest;
static AppSettings g_settings={.launcher_columns=6};
static int g_section_selected,g_section_view=7;
static int g_nro_count,removed,installed,launches,reads;
static bool g_quit,busy,next_load=true;
static char g_nro_paths[16][512],g_self_nro_path[512],g_status[256];
static void *g_ui,*g_pad,*g_transfer_server;
static void rebuild_nro_index(void){}
static void package_install_path(const HbPackage*p,char*out,size_t n){snprintf(out,n,"%s",p->expected);}
static bool read_state(const HbPackage*p,char*v,size_t vn,char*h,size_t hn,char*out,size_t n,void*a,void*b){reads++;(void)v;(void)vn;(void)h;(void)hn;(void)a;(void)b;snprintf(out,n,"%s",p->registered);return p->registered[0];}
static const InstalledState*package_state(const HbPackage*p){(void)p;static InstalledState a={.update=true};return &a;}
static bool version_is_newer(const char*a,const char*b){return strcmp(a,b)>0;}
static const CachedIcon*icon_for(const HbPackage*p){(void)p;return NULL;}
static void set_status(const char*f,...){va_list a;va_start(a,f);vsnprintf(g_status,sizeof g_status,f,a);va_end(a);}
static bool is_protected_path(const char*p){return strstr(p,"protected.nro")!=NULL;}
static bool store_busy(void){return busy;}
static void transfer_server_resume(void*p){(void)p;}
static void invalidate_visible(void){}
static bool envHasNextLoad(void){return next_load;}
static int envSetNextLoad(const char*p,const char*a){assert(p&&a);launches++;return 0;}
#define R_SUCCEEDED(a) ((a)==0)
static void install_package(const HbPackage*p,void*a,void*b){(void)p;(void)a;(void)b;installed++;}
static bool package_delete_target(const HbPackage*p,char*out,size_t n){snprintf(out,n,"%s",p->registered[0]&&access(p->registered,F_OK)==0?p->registered:p->expected);return true;}
static void remove_package(const HbPackage*p){removed++;unlink(p->expected);}
static bool prompt_text(const char*a,const char*b,const char*c,char*d,size_t n){(void)a;(void)b;(void)c;snprintf(d,n,"App");return true;}
static void draw_shop(void*p){(void)p;}
int settings_save(const char*a,const AppSettings*b,char*c,size_t n); /* defined below */
static void touch_add(int x,int y,int w,int h,int k,int i){assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=1280&&y+h<=720);(void)k;(void)i;}
#define ORBIT_B 0
#define ORBIT_M 0
#define ORBIT_W 0
#define ORBIT_D 0
#define RGBA8(...) 0
#define ui_image_rounded(...) ((void)0)
#define ui_fill_gradient(...) ((void)0)
#define orbit_icon(...) ((void)0)
#define orbit_panel(...) ((void)0)
#define orbit_label(...) ((void)0)
#define ui_text_truncated(...) ((void)0)
#define ui_circle(...) ((void)0)
#define ui_text(...) ((void)0)
#define orbit_title(...) ((void)0)
#define orbit_shell(...) ((void)0)
#define orbit_control(...) ((void)0)
#define orbit_danger(...) ((void)0)
#define ui_rect(...) ((void)0)
#define touch_targets_clear() ((void)0)
#define ui_orbit_layout_changed() ((void)0)
static int ui_load_image_memory(const unsigned char*a,size_t n,u32**b,int*w,int*h){(void)a;(void)n;(void)b;(void)w;(void)h;return -1;}
#include "self_nro_path.h"
static bool is_self_nro_path(const char*p){return self_nro_path_matches(p,g_self_nro_path);}
#define LAUNCHER_HOST_TEST 1
static unsigned g_launcher_revision=1;
#include "orbit_launcher.inc"
int settings_save(const char*a,const AppSettings*b,char*c,size_t n){(void)a;(void)b;(void)c;(void)n;return 0;}
static void fixture(const char*p){unsigned char n[32]={0};memcpy(n+16,"NRO0",4);FILE*f=fopen(p,"wb");assert(f&&fwrite(n,1,sizeof n,f)==sizeof n&&!fclose(f));}
int main(void){
 char d[]="/tmp/launcher-native-XXXXXX";assert(mkdtemp(d));
 for(int i=0;i<12;i++){snprintf(g_nro_paths[i],sizeof g_nro_paths[i],"%s/App%02d.nro",d,i);fixture(g_nro_paths[i]);}
 snprintf(g_nro_paths[12],sizeof g_nro_paths[12],"%s/protected.nro",d);fixture(g_nro_paths[12]);g_nro_count=14;
 snprintf(g_nro_paths[13],sizeof g_nro_paths[13],"%s/AllNROStore.nro",d);fixture(g_nro_paths[13]);
 snprintf(g_self_nro_path,sizeof g_self_nro_path,"%s",g_nro_paths[13]);
 assert(is_self_nro_path("SDMC:/SWITCH/ALLNROSTORE/ALLNROSTORE.NRO"));
 assert(is_self_nro_path("sdmc:/switch/sw2store/sw2store.nro"));
 assert(!is_self_nro_path("sdmc:/switch/new/allnrostore.nro"));
 snprintf(g_manifest.items[0].name,64,"managed");snprintf(g_manifest.items[0].expected,512,"%s",g_nro_paths[0]);g_manifest.count=1;
 launcher_refresh();assert(launcher_total==13&&launcher_apps[0].update&&reads==1);
 int cached_reads=reads;launcher_enter();launcher_enter();assert(reads==cached_reads);
 for(int m=0;m<LAUNCHER_LAYOUT_COUNT;m++){launcher_set_layout(m);for(int i=0;i<launcher_total;i++){g_section_selected=i;launcher_draw(NULL);}}
 g_section_selected=0;launcher_action(112);assert(installed==1);
 busy=true;launcher_action(110);assert(!launches);busy=false;
 next_load=false;launcher_action(110);assert(!launches);next_load=true;
 launcher_action(110);assert(launches==1&&g_quit);
 g_quit=false;snprintf(g_manifest.items[0].registered,512,"%s/moved.nro",d);launcher_action(113);assert(launcher_confirm&&!launcher_yes);launcher_input(NULL,HidNpadButton_A,0,false,false);assert(!removed);
 launcher_action(113);launcher_input(NULL,0,HidNpadButton_Right,false,false);launcher_input(NULL,HidNpadButton_A,0,false,false);assert(removed==1&&launcher_total==12&&access(g_nro_paths[0],F_OK));
 g_section_selected=0;launcher_action(113);launcher_input(NULL,0,HidNpadButton_Right,false,false);launcher_input(NULL,HidNpadButton_A,0,false,false);assert(launcher_total==11&&access(g_nro_paths[1],F_OK));
 g_section_selected=launcher_total-1;launcher_action(113);assert(!launcher_confirm&&strstr(g_status,"protected"));
 for(int i=0;i<g_nro_count;i++)unlink(g_nro_paths[i]);rmdir(d);launcher_clear_art();puts("Native launcher host harness: layouts, update, launch guards, confirmation, managed and unmanaged delete PASS");
}
