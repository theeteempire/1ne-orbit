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
assert "g_usb_meter.history" in connections and "cm_wifi.hist_up" in connections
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
assert 'touch_add(10,12,70,72,TCH_PRIMARY,0)' in shell
assert 'actions[]={0,1,2,4,3,10}' in shell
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
