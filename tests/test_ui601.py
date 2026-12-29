from pathlib import Path
import re
main=Path("source/main.c").read_text()
gallery=Path("source/gallery.inc").read_text()
connections=Path("source/connections601.inc").read_text()
for symbol in ("draw_sidebar","draw_sidebar_item","draw_sidebar_action","draw_list_row","draw_card","draw_footer_chips","draw_usb_tab","draw_transfer_tabs"):
    assert not re.search(r"\b"+symbol+r"\s*\(",main),symbol
assert "if(g_show_transfer_panel){cm_draw(ui);if(!cm_confirm)primary_popup(ui);return;}" in main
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
files=Path("source/workspace520.inc").read_text()
assert "navigationLayout" in settings
assert "primary_header(u,0)" in gallery and "primary_header(u,1)" in connections and "primary_header(u,2)" in files
assert "primary_tabs(u,30,658,0)" in gallery
assert "g_touch_moved && drag_dy" in main
assert "!touch_tap && !g_touch_down && !g_scroll_settling" in main
assert "now_tick>=g_tap_suppress_until_tick" in main
assert "wifi_boot_retry" in main and "if(g_settings.wifi_auto && !g_settings.usb_auto)" in main
for label in ("File history","Diagnostics","USB","Logs"):
    assert f'"{label}"' in connections
assert "usb||cm_section==3" in connections
assert "if(a==5&&g_workspace_view==2){workspace_action(24)" in main
assert "workspace_open(5)" in main
assert "g_workspace_view==5" in main
print("PASS: persisted navigation variants, common header/search, gesture and auto-sync guards, 4 transfer tabs, updates routing")

assert "orbit_library_header(u,total)" in gallery and "ORBIT_GRID_TOP 278" in main
assert "orbit_icon(u,1199,237,4,ORBIT_B)" in gallery
print("PASS: approved Orbit Compact grid coordinates and original action routing")
