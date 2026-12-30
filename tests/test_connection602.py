"""Compile and exercise actual connection-manager logic with fake service transitions."""
from pathlib import Path
import tempfile, subprocess
source=Path("source/orbit_connections.inc").read_text()
logic=source[source.index("static void cm_save_wifi"):source.index("static void cm_tick")]
program=r'''
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#define TS_MAX_JOBS 24
#define ST_TRANSFER 4
typedef struct {int active,done,failed;} TransferJobInfo;
typedef struct {int active_transfers,job_count;TransferJobInfo jobs[24];} TransferServerStatus;
static TransferServerStatus cm_wifi, actual;
static TransferJobInfo cm_archive[24];
static int cm_archive_count,cm_pending=-1,cm_wait=-1,g_transfer_tab;
static bool cm_confirm,cm_interrupt_wifi,wifi_pending,wifi_boot_retry,startup_handled,g_wifi_paused_for_usb,g_transfer_enabled;
static bool usb,sync,paused;
static int wifi_obj,*g_transfer_server,stops,starts;
static struct {int direction,state;} g_mtp_status;
static bool catalog_sync_active(void){return sync;}
static void transfer_server_get_status(int *s,TransferServerStatus *out){assert(s);*out=actual;}
static bool mtp_server_running(void){return usb;}
static void mtp_server_get_status(void *out){(void)out;}
static bool transfer_server_pause_for_store(int *s){if(!s)return true; if(actual.active_transfers)return false;paused=true;return true;}
static void transfer_server_resume(int *s){if(s)paused=false;}
static void transfer_server_stop(int *s){assert(s);stops++;paused=false;}
static void toggle_usb_mode(void);
static void toggle_transfer_server(void){assert(!usb);if(g_transfer_server){transfer_server_stop(g_transfer_server);g_transfer_server=0;}else g_transfer_server=&wifi_obj;}
#define set_status(...) ((void)0)
#define log_event(...) ((void)0)
static void cm_save_wifi(void);
static void toggle_usb_mode(void){if(usb){usb=false;return;}if(g_transfer_server){assert(paused);cm_save_wifi();transfer_server_stop(g_transfer_server);g_transfer_server=0;}assert(!g_transfer_server);usb=true;starts++;}
''' +logic+r'''
int main(void){
    g_transfer_server=&wifi_obj;g_transfer_enabled=true;
    cm_request(1);assert(usb && !g_transfer_server && starts==1 && stops==1 && g_transfer_tab==1&&!cm_confirm);
    cm_request(0);assert(!usb&&g_transfer_server&&g_transfer_tab==0);
    actual.active_transfers=1;actual.job_count=1;actual.jobs[0].active=1;
    cm_request(1);assert(cm_confirm&&cm_interrupt_wifi&&g_transfer_server&&!usb&&stops==1);
    cm_confirm=false; /* B/Keep Wi-Fi */
    assert(g_transfer_server&&!usb&&stops==1);
    cm_request(1);assert(cm_confirm);
    cm_confirm=false;cm_accept_change();
    assert(usb&&!g_transfer_server&&stops==2&&starts==2&&cm_archive[0].failed&&!cm_archive[0].active);
    cm_request(1);assert(usb&&starts==2); /* repeated press never toggles off */
    g_mtp_status.direction=2;cm_request(0);assert(cm_confirm&&!cm_interrupt_wifi&&usb);
    puts("PASS: idle single press, cancel preserves Wi-Fi, confirmed stop before USB, repeated USB selection, USB active guard");
}
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'connection.c';p.write_text(program)
    exe=Path(d)/'connection'
    subprocess.run(['cc','-std=c11','-Wall','-Wextra',str(p),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
