// SPDX-License-Identifier: MIT
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ui.h"

#define TS_MAX_JOBS 24

typedef struct {
    char name[128];
    char path[512];
    unsigned long long bytes_done;
    unsigned long long bytes_total;
    unsigned long long bps;
    int direction; /* 0=download(from switch), 1=upload(to switch) */
    int active;
    int done;
    int failed;
} TransferJobInfo;

#define TS_HIST 60  /* 60 seconds, like SW2Transfer */

typedef struct {
    bool running;
    bool listening;
    uint16_t port;
    char bind_ip[64];
    char pair_code[17];
    char last_error[128];

    /* transfer stats (updated by server thread) */
    volatile uint64_t bytes_sent;
    volatile uint64_t bytes_recv;
    volatile uint64_t speed_bps;
    volatile int active_transfers;

    int job_count;
    TransferJobInfo jobs[TS_MAX_JOBS];

    /* speed history (bytes/sec), oldest..newest */
    unsigned int hist_down[TS_HIST];
    unsigned int hist_up[TS_HIST];
    int hist_count;
} TransferServerStatus;

typedef struct {
    char name[128];
    char source[16];
    uint64_t received, total, bps;
    int state; /* 0 idle, 1 active, 2 complete, 3 failed */
} InternetDownloadStatus;
typedef struct TransferServer TransferServer;
void transfer_server_internet_status(TransferServer* s, InternetDownloadStatus* out);

int transfer_server_start(TransferServer** out, uint16_t port, bool guest, char* err, size_t err_size);
void transfer_server_stop(TransferServer* server);
uint64_t transfer_server_payload_total(TransferServer* server);
void transfer_server_get_status(TransferServer* server, TransferServerStatus* out);
void transfer_server_capture_frame(TransferServer* server, const unsigned int* pixels, unsigned int stride_pixels);
bool transfer_server_remote_wanted(TransferServer* server);

bool transfer_server_remote_needs_frame(TransferServer* server);

/* Queue a remote input event (consumed by main loop). Returns false if full. */
bool transfer_server_poll_input(TransferServer* server, uint64_t* buttons_down,
                                int* touch_x, int* touch_y, bool* touch_tap);


bool transfer_server_pause_for_store(TransferServer* s);
void transfer_server_resume(TransferServer* s);

/* Volatile paired-LAN import, never writes credentials to the SD. */
bool transfer_server_take_cover_key(TransferServer* s,char out[33]);

bool transfer_server_visual_wanted(TransferServer*server);
void transfer_server_visual_capture(TransferServer*server,const uint32_t*rgba,unsigned stride,unsigned fps10,unsigned frame_us,unsigned boot_ms);
