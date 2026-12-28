from pathlib import Path
import re
main=Path("source/main.c").read_text()
gallery=Path("source/gallery.inc").read_text()
connections=Path("source/connections601.inc").read_text()
for symbol in ("draw_sidebar","draw_sidebar_item","draw_sidebar_action","draw_list_row","draw_card","draw_footer_chips","draw_usb_tab","draw_transfer_tabs"):
    assert not re.search(r"\b"+symbol+r"\s*\(",main),symbol
assert "if(g_show_transfer_panel){cm_draw(ui);return;}" in main
assert "if(g_sidebar_focus)nav_draw601(ui);" in main
assert "if(library_list6())" in gallery and "details601(u,visible_package(g_selected))" in gallery
assert "if(cm_busy()){cm_pending=target;cm_confirm=true;return;}" in connections
assert "transfer_server_pause_for_store" in connections
assert "g_usb_meter.history" in connections and "cm_wifi.hist_up" in connections
assert "cm_scroll[2][3]" in connections and "cm_archive" in connections
print("PASS: single native library/connection renderer, no legacy views, exclusive-switch guard and per-mode scroll state")
