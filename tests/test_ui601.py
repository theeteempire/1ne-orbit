from pathlib import Path
import re
main=Path("source/main.c").read_text()
gallery=Path("source/orbit_library.inc").read_text()
connections=Path("source/orbit_connections.inc").read_text()
for symbol in ("draw_sidebar","draw_sidebar_item","draw_sidebar_action","draw_list_row","draw_card","draw_footer_chips","draw_usb_tab","draw_transfer_tabs"):
    assert not re.search(r"\b"+symbol+r"\s*\(",main),symbol
assert "if(g_show_transfer_panel){cm_draw(ui);return;}" in main
assert "if(g_sidebar_focus)nav_draw601(ui);" in main
assert "if(library_list6())" in gallery and "details601(u,visible_package(g_selected))" in gallery
assert "if(cm_busy()){cm_pending=target;cm_interrupt_wifi=target==1&&g_transfer_server;cm_confirm=true;return;}" in connections
assert "Switch to USB and interrupt the Wi-Fi transfer?" in connections
assert connections.index("transfer_server_stop(g_transfer_server);g_transfer_server=NULL;",connections.index("static void cm_accept_change")) < connections.index("cm_switch(1);return;",connections.index("static void cm_accept_change"))
assert "cm_confirm=false;if(action==31)cm_accept_change();" in main
assert "own_store_identity" in main and "if(own_store_identity(package))return APP_VERSION;" in main
transport=Path("source/usbmtp/usb_transport.c").read_text()
assert "g_cold_retry_pending = false; /* never reset an established session */" in transport
assert "!g_rd_posted && !g_wr_posted" in transport
assert "now - g_cold_detached_ms >= 4000 && !tp_is_configured()" in transport
assert "g_reopen_at_ms = status_now_ms() + 500;" in transport
assert "transfer_server_pause_for_store" in connections
assert "g_usb_meter.history" in connections and "wifi_graph_at(&cm_wifi_graph" in connections
assert "cm_scroll[2][4]" in connections and "cm_archive" in connections
print("PASS: single native library/connection renderer, no legacy views, exclusive-switch guard and per-mode scroll state")

settings=Path("source/settings.c").read_text()
files=Path("source/orbit_files.inc").read_text()
assert "navigationLayout" in settings
prefs=Path("source/orbit_settings.inc").read_text()
downloads=Path("source/orbit_downloads.inc").read_text()
shell=Path("source/orbit_shell.inc").read_text()
for i,(page,code) in enumerate([("Library",gallery),("Connections",connections),("File manager",files),
                                 ("Downloads",downloads),("Settings",prefs),("Diagnostics",downloads)]):
    assert f'orbit_shell(u,{i},"{page}"' in code,page
    for old in ("primary_header(","primary_tabs(","primary_popup(","ds_home("):
        assert old not in code+main,old
assert 'touch_add(10,12,70,72,TCH_PRIMARY,g_settings.launcher_enabled?7:0)' in shell
assert 'actions[]={7,0,6,1,2,4,3}' in shell
assert 'orbit_battery(u,1042,39,true)' in shell
assert 'section_open(4)' not in main
assert 'if(touch_region&&handle_primary_touch(touch_region))' in main
assert 'TCH_LAYOUT,.index=1' in main and 'TCH_NAV_PICK' in gallery
assert 'orbit_panel(u,124,168,1118,213' in connections
assert 'orbit_panel(u,124,153,1118,490' in files
assert 'orbit_panel(u,124,104,1118,201' in downloads
assert 'orbit_panel(u,124,110,1118,516' in downloads
assert 'ui_orbit_art(u,503,104,739,157' in prefs
assert "g_touch_moved && drag_dy" in main
assert "!touch_tap && !g_touch_down && !g_scroll_settling" in main
assert "now_tick>=g_tap_suppress_until_tick" in main
assert "wifi_boot_retry" in main and "if(g_settings.wifi_auto && !g_settings.usb_auto)" in main
for label in ("File history","Diagnostics","USB log","Activity log"):
    assert f'"{label}"' in connections
assert "usb||cm_section==3" in connections
assert "if(a==5&&g_section_view==2){section_action(24)" in main
assert "section_open(5)" in main
assert "g_section_view==5" in main
print("PASS: persistent Orbit rail, common header/search, gesture and auto-sync guards, 4 transfer tabs, updates routing")

assert "orbit_library_header(u,total)" in gallery and "ORBIT_GRID_TOP 278" in main
assert "orbit_icon(u,1199,237,4,ORBIT_B)" in gallery
print("PASS: approved Orbit Compact grid coordinates and original action routing")

details=Path("source/orbit_details.inc").read_text()
assert 'orbit_details(ui,p,g_context_selected' in main
assert 'orbit_panel(u,702,20,556,680' in details and '"Versions"' in details
assert "touch_targets_clear();" in details and "TCH_CONTEXT_CLOSE" in details
assert "open_versions_for(p)" in main and "if(region->index==5)" in main
for obsolete in ('draw_theme_bar(', 'draw_panel_surface(', 'lisa_imai', 'progress_gif', 'TCH_TRANSFER_TAB_', 'TCH_FOOTER_INSTALL','g_workspace_view'):
    assert obsolete not in main, obsolete
assert not list(Path("assets").glob("lisa*.gif"))
print("PASS: Orbit detail drawer, actions and retired layouts/assets")

# Compile the production dispatcher with service and drawing boundaries stubbed.
# Exercise every origin/destination pair, including secondary screen state.
import subprocess
import tempfile
route = main[main.index('static bool handle_primary_touch('):main.index('static void section_input(')]
connect = connections[connections.index('static void cm_open('):connections.index('static void cm_button(')]
test = r"""
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include "orbit_navigation.h"
enum { TCH_PRIMARY=1, CAT_ALL=0, FILTER_ALL=0 };
typedef struct { int kind,index; } TouchRegion;
static int g_section_view, g_transfer_tab, g_setting_row, g_selected, g_scroll_page;
static int ds_section,cm_section,g_category,g_filter,g_scroll_pixels,g_scroll_velocity;
static int request, action, search;
static struct {bool games_enabled,launcher_enabled;int library_layout;} g_settings;
static bool g_settings_screen,g_show_transfer_panel,g_log_screen,g_versions_screen,g_repo_manager;
static bool ds_inside,cm_expanded,gallery_details,ds_theme_picker,g_sidebar_focus,g_scroll_settling;
static char g_search[4];
static void *g_ui,*g_transfer_server;
static void orbit_focus_clear(void){}
static void invalidate_visible(void){}
static void clamp_selection(void){}
static void section_action(int n){action=n;}
static void section_open(int n){g_section_view=n;g_show_transfer_panel=false;}
static void edit_search(void){search++;}
static void launcher_search(void){search+=10;}
static void cm_request(int n){(void)n;request++;}
static bool mtp_server_running(void){return false;}
static void draw_shop(void*u){(void)u;}
static void draw_settings(void*u){(void)u;}
""" + connect + route + r"""
static void go(int id){
    TouchRegion r={TCH_PRIMARY,id};
    assert(handle_primary_touch(&r));
    assert(!g_log_screen&&!g_repo_manager&&!g_versions_screen&&!cm_expanded);
    assert(g_settings_screen==(id==3));
    assert(g_show_transfer_panel==(id==1));
    assert(g_section_view==(id==2?2:id==4?5:id==10?3:id==6?6:id==7?7:0));
    assert(!request);
}
int main(void){
    g_settings.launcher_enabled=true;const int pages[]={7,0,1,2,4,3};
    for(int i=0;i<6;i++) for(int j=0;j<6;j++){
        go(pages[i]);
        g_repo_manager=g_versions_screen=g_log_screen=cm_expanded=true;
        go(pages[j]);
    }
    TouchRegion games={TCH_PRIMARY,6};assert(!handle_primary_touch(&games));
    g_settings.games_enabled=true;go(6);go(0);assert(orbit_next_page_enabled(0,1,1)==6);assert(orbit_next_page_enabled(6,1,1)==1);
    go(7);TouchRegion lf={TCH_PRIMARY,5};assert(handle_primary_touch(&lf)&&search==10);search=0;
    go(2);
    TouchRegion find={TCH_PRIMARY,5};
    assert(handle_primary_touch(&find)&&action==24&&!search);
    g_selected=g_filter=g_category=5;g_search[0]='X';
    go(0);assert(!g_selected&&!g_category&&!g_filter&&!g_search[0]);
    assert(handle_primary_touch(&find)&&search==1);
    for(int i=0;i<12;i++){
        assert(orbit_filter_move(orbit_filter_move(i,1,0),-1,0)==i);
        assert(orbit_filter_move(orbit_filter_move(i,0,1),0,-1)==i);
    }
    return 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/"routes.c"
    path.write_text(test)
    binary=path.with_suffix("")
    subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror","-Isource",str(path),"-o",str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
print("PASS: 36 native page routes, logo reset, search, 12 filters and no transfer start on navigation")

launcher=Path("source/orbit_launcher.inc").read_text()
assert "games_read_nro" in launcher and "unlink(path)" in launcher and "envSetNextLoad" in launcher
assert "launcher_protected(a)" in launcher and "transfer_server_resume" in launcher
layouts=Path("source/orbit_layouts.h").read_text()
assert all(name in layouts for name in ("Orbit Compact","Orbit Shelf","Orbit Flow","Orbit Focus","Orbit Rows","Orbit Poster Wall","Orbit Split","Cover Strip","Poster Grid"))
print("PASS: native Launcher routing and safety boundaries")

# Performance routes: revisiting Launcher/Games uses the current snapshots.
assert 'if(view==7){if(!launcher_ready)launcher_cache_load();launcher_enter();}' in main and 'if(view==6) game_enter();' in main
assert 'launcher_build(&launcher_snapshot)' in launcher and 'launcher_image_worker' in launcher
assert 'ds_draw_launcher_layouts' in prefs and 'ds_launcher_picker' in main
games=Path("source/orbit_games.inc").read_text()
assert 'game_scan_worker' in games and 'game_image_worker' in games
assert 'game_picker_input' in games and 'game_suggestions_input' in games
assert 'Start selected game?' not in games
print("PASS: cached tab navigation, settings layout picker, game metadata and artwork routes")

assert 'launcher_cache_load();' in main and 'launcher_cache_save();' in launcher
assert 'launcher_drop_missing();' in main and 'transfer_server_resume(g_transfer_server);' in launcher
assert 'launcher_plugins=!launcher_plugins' in main and 'sdmc:/kaihen' in launcher
assert 'os_drag(&browse,delta,dt)' in main and 'g_touch_drag_dx' in main
assert 'game_cover_box_preview' in games and 'if(!game_suggestions.count)return;' in games
assert 'game_picker_start(g);return;' in games
assert 'if(a<0||a>7)return false;' in main
print("PASS: Beta 7 cache, uninstall refresh, plugin subview, touch gesture, visible artwork and update picker routes")

# Cinema layout switch is not a theme switch; each real tab retains its action map.
assert 'cycle_library_layout();ui_orbit_layout_changed();' in main
assert 'ui_orbit_layout_changed();section_action(60+(g_settings.file_layout+1)%4)' in main
assert 'ui_orbit_layout_changed();section_open(marked?5:1)' in main
assert 'ds_section=(ds_section+1)%8' in main
assert 'ui_orbit_layout_changed();launcher_set_layout' in launcher
assert 'ui_orbit_layout_changed();int old=g_settings.games_view' in games
ui=Path('source/ui.c').read_text()
assert 'orbit_gpu_present(NULL,ease' in ui and 'orbit_cpu_ribbons' in ui
assert 'transfer_server_remote_wanted(g_transfer_server)' in main
print("PASS: Cinema Y routes, cached frame animation and Remote View suppression")
