#include "http_torbox_errors.h"
// SPDX-License-Identifier: MIT
#include "transfer_server.h"
#include "web_guard.h"
#include "transfer_limits.h"
#include "diagnostics_cmd.h"

#include <switch.h>

#include <arpa/inet.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <unistd.h>
#include <netinet/tcp.h>
#include <sys/statvfs.h>
#include <zlib.h>
#include "remote_png.h"
#include "http.h"
#include "public_download.h"
#include "torbox.h"
#include <inttypes.h>

#define TS_MAX_CLIENTS 4
#define TS_MAX_CONN 24
#define TS_MAX_UPLOADS 8
#define TS_RECV_BUF 524288  /* 512KB: fewer syscalls, better SD/WiFi throughput */
#define TS_MAX_PATH 768
#define TS_MAX_HDR 8192

typedef struct {
    uint64_t buttons;
    int touch_x;
    int touch_y;
    bool touch_tap;
    bool valid;
} InputEvent;

typedef struct {
    char name[128];
    char path[512];
    char session[48]; /* client transfer id (x=...); a new id = new transfer */
    uint64_t bytes_done;
    uint64_t bytes_total;
    uint64_t bps;
    uint64_t window_bytes;
    u64 window_tick;
    int direction; /* 0=download, 1=upload */
    int active;
    int done;
    int failed;
    int inflight; /* concurrent HTTP requests currently serving this job */
    bool guest_owned; /* guest may only write a new file created in this session */
    u64 completed_tick;
} Job;

/* One open file shared by every chunk request of the same upload.
 * sdmc/FAT does not grow a file when a chunk is written past its end
 * (fseek+fwrite silently stays at the old position), so the file must be
 * sized once up front and all chunks written inside that size. Sharing the
 * handle also avoids concurrent fopen() of the same path, which failed on
 * the device, and keeps the many chunk requests of one upload cheap. */
typedef struct {
    int used;
    char path[TS_MAX_PATH];
    FILE* f;
    int refs;
    uint64_t total;
    uint64_t pos;   /* current stream position (skip needless seeks) */
    Mutex lock;     /* serialises fseek+fwrite on this file */
} UlFile;

struct TransferServer {
    bool guest; /* open mode, restricted to the console local subnet */
    uint32_t lan_addr, lan_mask;
    _Atomic bool running;
    _Atomic bool listening;
    uint16_t port;
    int listen_fd;
    Thread thread;
    bool thread_started;
    Mutex lock;

    char bind_ip[64];
    char pair_code[17];
    char session_token[33];
    char cover_key[33];
    char torbox_key[TORBOX_KEY_CAP];
    bool cover_key_pending;
    char last_error[128];

    volatile uint64_t bytes_sent;
    volatile uint64_t bytes_recv;
    volatile uint64_t speed_bps;
    _Atomic int active_transfers;
    bool store_paused; /* protected by lock */
    bool internet_active; /* exclusive SD writer, protected by lock */
    InternetDownloadStatus internet;
    u64 internet_last_tick;
    uint64_t internet_last_bytes;
    uint64_t speed_window_bytes;
    u64 speed_window_tick;

    /* speed history (MB/s * 100 for precision not needed; store bytes/sec) */
    unsigned int hist_down[TS_HIST];
    unsigned int hist_up[TS_HIST];
    int hist_count;
    uint64_t down_window_bytes;
    uint64_t up_window_bytes;
    u64 hist_last_tick;
    uint64_t down_bps;
    uint64_t up_bps;
    _Atomic u64 remote_wanted_until;
    _Atomic bool remote_visual;
    unsigned qa_fps10,qa_frame_us,qa_boot_ms;
    _Atomic u64 remote_quiet_until;
    _Atomic int remote_file_requests;
    char remote_client[33];
    uint32_t frame_id,frame_hash;

    /* latest frame (BMP-ready RGBA copy) */
    Mutex frame_lock;
    unsigned char* frame;
    bool frame_valid;
    bool frame_sending;

    /* remote input queue */
    Mutex input_lock;
    InputEvent input[32];
    int input_head;
    int input_tail;

    Mutex jobs_lock;
    Job jobs[TS_MAX_JOBS];
    int job_count;

    /* one worker thread per client connection so parallel chunked transfers
     * (and several files at once) really run in parallel */
    Thread conn_threads[TS_MAX_CONN];
    int conn_fd[TS_MAX_CONN];
    int conn_started[TS_MAX_CONN];
    _Atomic int conn_busy[TS_MAX_CONN];

    /* shared upload file handles (see UlFile) */
    Mutex ul_lock;
    UlFile uls[TS_MAX_UPLOADS];
};

static void set_err(char* err, size_t err_size, const char* fmt, ...) {
    if (!err || !err_size) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, err_size, fmt, ap);
    va_end(ap);
}

static void ts_log(const char* fmt, ...) {
    (void)fmt;
}

static void status_set_error(TransferServer* s, const char* fmt, ...) {
    if (!s) return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s->last_error, sizeof(s->last_error), fmt, ap);
    va_end(ap);
}

static volatile uint64_t g_ts_bytes_total = 0;
static uint64_t g_ts_recv_total,g_ts_sent_total;
static volatile uint64_t g_ts_bytes_window = 0;
static volatile uint64_t g_ts_bps = 0;
static volatile uint64_t g_ts_last_tick = 0;
static volatile uint64_t g_ts_down_window = 0;
static volatile uint64_t g_ts_up_window = 0;
static volatile uint64_t g_ts_down_bps = 0;
static volatile uint64_t g_ts_up_bps = 0;

/* Connections are handled by several threads now, so the counters need a lock. */
static Mutex g_ts_lock;
static bool g_ts_lock_ready = false;

static void ts_lock_init(void) {
    if (!g_ts_lock_ready) { mutexInit(&g_ts_lock); g_ts_lock_ready = true; }
}

/* dir: 0 = both/other, 1 = upload (client -> Switch), 2 = download (Switch -> client) */
static void ts_bump(size_t n, int dir) {
    mutexLock(&g_ts_lock);
    g_ts_bytes_total += (uint64_t)n;
    g_ts_bytes_window += (uint64_t)n;
    if (dir == 1) {g_ts_up_window += (uint64_t)n;g_ts_recv_total+=n;}
    else if (dir == 2) {g_ts_down_window += (uint64_t)n;g_ts_sent_total+=n;}
    else { g_ts_down_window += (uint64_t)n; g_ts_up_window += (uint64_t)n; }
    u64 now = armGetSystemTick();
    u64 freq = armGetSystemTickFreq();
    if (!g_ts_last_tick) {
        g_ts_last_tick = now;
    } else {
        u64 dt = now - g_ts_last_tick;
        if (dt >= freq) {
            g_ts_bps = (g_ts_bytes_window * freq) / dt;
            g_ts_down_bps = (g_ts_down_window * freq) / dt;
            g_ts_up_bps = (g_ts_up_window * freq) / dt;
            g_ts_bytes_window = 0;
            g_ts_down_window = 0;
            g_ts_up_window = 0;
            g_ts_last_tick = now;
        }
    }
    mutexUnlock(&g_ts_lock);
}

static void ts_account_up(size_t n) { ts_bump(n, 1); }
static void ts_account_down(size_t n) { ts_bump(n, 2); }

static void job_update(Job* j, size_t n) {
    j->bytes_done += (uint64_t)n;
    j->window_bytes += (uint64_t)n;
    u64 now = armGetSystemTick();
    u64 freq = armGetSystemTickFreq();
    if (!j->window_tick) { j->window_tick = now; return; }
    u64 dt = now - j->window_tick;
    if (dt >= freq) {
        j->bps = (j->window_bytes * freq) / dt;
        j->window_bytes = 0;
        j->window_tick = now;
    }
}

static void job_reset(Job* j) {
    j->bytes_done = 0;
    j->bytes_total = 0;
    j->bps = 0;
    j->window_bytes = 0;
    j->window_tick = 0;
    j->done = 0;
    j->failed = 0;
    j->inflight = 0;
    j->guest_owned = false;
    j->completed_tick = 0;
}

/* Starts (or joins) a transfer job. A job is identified by path+direction and
 * belongs to one client transfer "session" (the x= id the web page sends).
 * A different session means a genuinely new transfer, so progress restarts.
 * Parallel chunks of the same transfer share the session and are summed.
 * Without a session id we still join an in-flight job (same transfer), but a
 * stale job with no in-flight requests starts fresh so progress never resumes
 * from an old interrupted run. */
static void job_begin(TransferServer* s, const char* path, int direction, const char* session) {
    int have_session = (session && session[0] != 0);
    mutexLock(&s->jobs_lock);
    /* reuse existing job for same path+direction (chunked transfers create many requests) */
    for (int i = 0; i < s->job_count; i++) {
        if (strcmp(s->jobs[i].path, path) == 0 && s->jobs[i].direction == direction) {
            Job* j = &s->jobs[i];
            int new_run = 0;
            if (have_session) {
                if (strcmp(j->session, session) != 0) new_run = 1;
            } else if (j->done || j->failed || j->inflight <= 0) {
                /* no session id: only continue a job that is still actively serving */
                new_run = 1;
            }
            if (new_run) {
                job_reset(j);
                snprintf(j->session, sizeof(j->session), "%s", have_session ? session : "");
            }
            j->active = 1;
            j->failed = 0; /* a request for this job means it is alive again */
            j->inflight++;
            mutexUnlock(&s->jobs_lock);
            return;
        }
    }
    /* reuse slot: remove oldest done if full */
    if (s->job_count >= TS_MAX_JOBS) {
        int idx = -1;
        for (int i = 0; i < s->job_count; i++) { if (!s->jobs[i].active && s->jobs[i].inflight <= 0) { idx = i; break; } }
        if (idx < 0) idx = 0;
        memmove(&s->jobs[idx], &s->jobs[idx+1], (size_t)(s->job_count - idx - 1) * sizeof(Job));
        s->job_count--;
    }
    Job* j = &s->jobs[s->job_count++];
    memset(j, 0, sizeof(*j));
    const char* name = strrchr(path, '/'); name = name ? name + 1 : path;
    snprintf(j->name, sizeof(j->name), "%s", name);
    snprintf(j->path, sizeof(j->path), "%s", path);
    snprintf(j->session, sizeof(j->session), "%s", have_session ? session : "");
    j->direction = direction;
    j->active = 1;
    j->inflight = 1;
    mutexUnlock(&s->jobs_lock);
}

/* Sets/raises the total size of a job (file size or growing chunk end). */
static void job_set_total(TransferServer* s, const char* path, int direction, uint64_t total) {
    if (total == 0) return;
    mutexLock(&s->jobs_lock);
    for (int i = s->job_count - 1; i >= 0; i--) {
        if (strcmp(s->jobs[i].path, path) == 0 && s->jobs[i].direction == direction) {
            if (total > s->jobs[i].bytes_total) s->jobs[i].bytes_total = total;
            break;
        }
    }
    mutexUnlock(&s->jobs_lock);
}

static void job_finish(TransferServer* s, const char* path, int direction, int failed) {
    mutexLock(&s->jobs_lock);
    for (int i = s->job_count - 1; i >= 0; i--) {
        if (s->jobs[i].direction == direction && strcmp(s->jobs[i].path, path) == 0) {
            Job* j = &s->jobs[i];
            if (j->inflight > 0) j->inflight--;
            if (failed) {
                /* one chunk failed; keep the job alive while other chunks still run.
                 * mark failed only when this was the last in-flight request, so a
                 * parallel transfer isn't declared failed/dead prematurely. */
                if (j->inflight <= 0) {
                    j->failed = 1;
                    j->done = 0;
                    j->active = 0;
                } else {
                    j->failed = 0;
                    j->active = 1;
                }
            } else if (j->bytes_total > 0 && j->bytes_done >= j->bytes_total) {
                /* all bytes of the file arrived */
                j->active = 0;
                j->done = 1;
                j->failed = 0;
                j->inflight = 0;
                j->completed_tick = armGetSystemTick();
            } else if (j->inflight <= 0) {
                /* no more requests and bytes are incomplete => interrupted */
                j->active = 0;
                j->done = 0;
                j->failed = 1;
            } else {
                /* a chunk finished, more requests for this transfer are coming */
                j->active = 1;
            }
            if (j->bps == 0 && j->bytes_done > 0) j->bps = g_ts_bps;
            break;
        }
    }
    mutexUnlock(&s->jobs_lock);
}

static void job_add_bytes(TransferServer* s, const char* path, size_t n, int direction) {
    mutexLock(&s->jobs_lock);
    for (int i = s->job_count - 1; i >= 0; i--) {
        if (strcmp(s->jobs[i].path, path) == 0 && s->jobs[i].direction == direction) {
            uint64_t add = (uint64_t)n;
            if (s->jobs[i].bytes_total > 0 && s->jobs[i].bytes_done + add > s->jobs[i].bytes_total)
                add = s->jobs[i].bytes_total - s->jobs[i].bytes_done;
            job_update(&s->jobs[i], (size_t)add);
            /* keep bps moving even when capped (retry) */
            if (add == 0 && n > 0) { s->jobs[i].window_bytes += (uint64_t)n; }
            break;
        }
    }
    mutexUnlock(&s->jobs_lock);
}

/* ---- shared upload file handles -------------------------------------- */

static uint64_t ul_file_size(FILE* f) {
    struct stat st;
    if (fstat(fileno(f), &st) == 0) return (uint64_t)st.st_size;
    return 0;
}

static int ul_close(UlFile* e) {
    if (!e->used) return 0;
    int rc = 0;
    mutexLock(&e->lock);
    if (e->f) rc = fclose(e->f);
    e->f = NULL;
    e->pos = 0;
    e->total = 0;
    e->path[0] = 0;
    e->used = 0;
    e->refs = 0;
    mutexUnlock(&e->lock);
    return rc;
}

/* Size the file to the final length. Returns 0 when the size is right. */
static int ul_size_to(UlFile* e, uint64_t total) {
    if (!e || total == 0) return -1;
    int rc = 0;
    mutexLock(&e->lock);
    if (!e->used || !e->f) rc = -1;
    else if (ul_file_size(e->f) != total) {
        if (total > INT64_MAX || fflush(e->f) != 0 || ftruncate(fileno(e->f), (off_t)total) != 0) rc = -1;
        else e->pos = (uint64_t)-1; /* stream position is undefined after truncate */
    }
    if (rc == 0) e->total = total;
    mutexUnlock(&e->lock);
    return rc;
}

/* Returns a handle for this path (refs incremented) or NULL if none is free. */
static UlFile* ul_acquire(TransferServer* s, const char* fs, uint64_t total) {
    UlFile* e = NULL;
    mutexLock(&s->ul_lock);
    for (int i = 0; i < TS_MAX_UPLOADS; i++) {
        if (s->uls[i].used && strcmp(s->uls[i].path, fs) == 0) { e = &s->uls[i]; break; }
    }
    if (!e) {
        for (int i = 0; i < TS_MAX_UPLOADS; i++) {
            if (!s->uls[i].used) { e = &s->uls[i]; break; }
        }
        if (!e) {
            for (int i = 0; i < TS_MAX_UPLOADS; i++) {
                if (s->uls[i].refs == 0) { ul_close(&s->uls[i]); e = &s->uls[i]; break; }
            }
        }
        if (!e) { mutexUnlock(&s->ul_lock); return NULL; }
        memset(e, 0, sizeof(*e));
        mutexInit(&e->lock);
        FILE* f = fopen(fs, "r+b");
        if (!f) {
            struct stat st;
            if (stat(fs, &st) != 0) f = fopen(fs, "wb");
        }
        if (!f) { e->used = 0; mutexUnlock(&s->ul_lock); return NULL; }
        e->used = 1;
        e->f = f;
        snprintf(e->path, sizeof(e->path), "%s", fs);
        e->pos = (uint64_t)-1;
        e->total = total;
        if (total > 0) {
            /* a chunk request that arrives without /api/create still size it */
            if (ul_size_to(e, total) != 0) {
                ul_close(e); mutexUnlock(&s->ul_lock); return NULL;
            }
        }
    } else if (total > e->total) {
        if (ul_size_to(e, total) != 0) { mutexUnlock(&s->ul_lock); return NULL; }
    }
    e->refs++;
    mutexUnlock(&s->ul_lock);
    return e;
}

/* Writes len bytes at an absolute offset. Returns 0 on success. Never writes
 * at a wrong position: if the seek does not land exactly there it fails. */
static int ul_write(UlFile* e, uint64_t off, const void* buf, size_t len) {
    if (!e || len == 0) return len == 0 ? 0 : -1;
    int rc = 0;
    mutexLock(&e->lock);
    if (!e->used || !e->f) rc = -1;
    else if (e->total > 0 && off + len > e->total) rc = -1;
    if (rc == 0 && e->pos != off) {
        if (off > INT64_MAX || fseeko(e->f, (off_t)off, SEEK_SET) != 0) rc = -1;
        else if ((uint64_t)ftello(e->f) != off) rc = -1;
        e->pos = rc == 0 ? off : (uint64_t)-1;
    }
    if (rc == 0) {
        size_t n = fwrite(buf, 1, len, e->f);
        e->pos = off + n;
        if (n != len) rc = -1;
    }
    mutexUnlock(&e->lock);
    return rc;
}

static int ul_release(TransferServer* s, UlFile* e) {
    if (!e) return -1;
    int rc = 0;
    mutexLock(&s->ul_lock);
    if (e->used && e->refs > 0) {
        e->refs--;
        /* keep it open while other chunks are in flight, then let go so a
         * finished upload does not keep a file handle on the SD card */
        if (e->refs == 0) rc = ul_close(e);
        else {
            mutexLock(&e->lock);
            if (e->f && ferror(e->f)) rc = -1;
            mutexUnlock(&e->lock);
        }
    }
    mutexUnlock(&s->ul_lock);
    return rc;
}

/* Drops a cached handle (used before truncating the file). In-flight chunk
 * requests then fail cleanly instead of writing into the recreated file. */
static void ul_forget(TransferServer* s, const char* fs) {
    mutexLock(&s->ul_lock);
    for (int i = 0; i < TS_MAX_UPLOADS; i++) {
        if (s->uls[i].used && strcmp(s->uls[i].path, fs) == 0)
            ul_close(&s->uls[i]);
    }
    mutexUnlock(&s->ul_lock);
}

static void ul_close_all(TransferServer* s) {
    mutexLock(&s->ul_lock);
    for (int i = 0; i < TS_MAX_UPLOADS; i++) {
        if (s->uls[i].used) ul_close(&s->uls[i]);
    }
    mutexUnlock(&s->ul_lock);
}

static int send_all(int fd, const void* buf, size_t len) {
    const unsigned char* p = (const unsigned char*)buf;
    while (len > 0) {
        #ifdef MSG_NOSIGNAL
        ssize_t n = send(fd, p, len, MSG_NOSIGNAL);
#else
        ssize_t n = send(fd, p, len, 0);
#endif
        if (n < 0) {
            if (errno == EINTR) continue;
            return -1;
        }
        if (n == 0) return -1;
        p += (size_t)n;
        len -= (size_t)n;
        /* Speed/bytes are accounted by the transfer handlers themselves
         * (headers, thumbnails and the remote view must not inflate them). */
    }
    return 0;
}

static int send_fmt(int fd, const char* fmt, ...) {
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n < 0) return -1;
    if ((size_t)n >= sizeof(buf)) n = (int)sizeof(buf) - 1;
    return send_all(fd, buf, (size_t)n);
}

static const char* guess_type(const char* path) {
    const char* ext = strrchr(path, '.');
    if (!ext) return "application/octet-stream";
    if (strcasecmp(ext, ".html") == 0) return "text/html; charset=utf-8";
    if (strcasecmp(ext, ".js") == 0) return "application/javascript";
    if (strcasecmp(ext, ".css") == 0) return "text/css";
    if (strcasecmp(ext, ".json") == 0) return "application/json";
    if (strcasecmp(ext, ".png") == 0) return "image/png";
    if (strcasecmp(ext, ".jpg") == 0 || strcasecmp(ext, ".jpeg") == 0) return "image/jpeg";
    if (strcasecmp(ext, ".bmp") == 0) return "image/bmp";
    if (strcasecmp(ext, ".txt") == 0) return "text/plain; charset=utf-8";
    return "application/octet-stream";
}

static void url_decode(const char* in, char* out, size_t out_size) {
    size_t oi = 0;
    for (size_t i = 0; in[i] && oi + 1 < out_size; i++) {
        if (in[i] == '%' && in[i + 1] && in[i + 2]) {
            char hex[3] = {in[i + 1], in[i + 2], 0};
            out[oi++] = (char)strtol(hex, NULL, 16);
            i += 2;
        } else if (in[i] == '+') {
            out[oi++] = ' ';
        } else {
            out[oi++] = in[i];
        }
    }
    out[oi] = '\0';
}

static const char* query_get(const char* query, const char* key, char* out, size_t out_size) {
    if (!query || !key) { if (out_size) out[0] = 0; return NULL; }
    size_t klen = strlen(key);
    const char* p = query;
    while (*p) {
        const char* eq = strchr(p, '=');
        const char* amp = strchr(p, '&');
        size_t nlen = eq ? (size_t)(eq - p) : strlen(p);
        if (nlen == klen && strncmp(p, key, klen) == 0) {
            const char* v = eq ? eq + 1 : "";
            size_t vlen = amp ? (size_t)(amp - v) : strlen(v);
            char tmp[1024];
            if (vlen >= sizeof(tmp)) vlen = sizeof(tmp) - 1;
            memcpy(tmp, v, vlen);
            tmp[vlen] = 0;
            url_decode(tmp, out, out_size);
            return out;
        }
        if (!amp) break;
        p = amp + 1;
    }
    if (out_size) out[0] = 0;
    return NULL;
}

static void send_simple(int fd, int code, const char* status, const char* type, const char* body) {
    size_t len = body ? strlen(body) : 0;
    send_fmt(fd, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
             code, status, type, len);
    if (len) send_all(fd, body, len);
}

static void send_json_error(int fd, int code, const char* msg) {
    char body[512];
    snprintf(body, sizeof(body), "{\"ok\":false,\"error\":\"%s\"}", msg ? msg : "error");
    send_simple(fd, code, code == 404 ? "Not Found" : "Error", "application/json", body);
}

static bool safe_path(const char* in, char* out, size_t out_size) {
    if (!in || !in[0]) in = "/";
    if (strstr(in, "..")) return false;
    for (const char* q = in; *q; q++) {
        if ((unsigned char)*q < 32 || *q == '\\' || (*q == ':' && !(q == in + 4 && !strncmp(in, "sdmc:/", 6)))) return false;
    }
    if (strlen(in) + 7 >= out_size) return false;
    if (strncmp(in, "sdmc:/", 6) == 0) {
        snprintf(out, out_size, "%s", in);
    } else if (in[0] == '/') {
        snprintf(out, out_size, "sdmc:%s", in);
    } else {
        snprintf(out, out_size, "sdmc:/%s", in);
    }
    size_t n = strlen(out);
    while (n > 6 && out[n - 1] == '/') { out[n - 1] = 0; n--; }
    return true;
}

static void json_escape(const char* in, char* out, size_t out_size) {
    size_t o = 0;
    for (size_t i = 0; in && in[i] && o + 6 < out_size; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == '"' || c == '\\') { out[o++] = '\\'; out[o++] = (char)c; }
        else if (c == '\n') { out[o++] = '\\'; out[o++] = 'n'; }
        else if (c == '\r') { out[o++] = '\\'; out[o++] = 'r'; }
        else if (c < 32) { o += (size_t)snprintf(out + o, out_size - o, "\\u%04x", c); }
        else out[o++] = (char)c;
    }
    if (out_size) out[o < out_size ? o : out_size - 1] = 0;
}

static void handle_api_list(int fd, const char* query) {
    char req_path[TS_MAX_PATH] = {0};
    char fs_path[TS_MAX_PATH] = {0};
    query_get(query, "path", req_path, sizeof(req_path));
    if (!req_path[0]) strcpy(req_path, "/");
    if (!safe_path(req_path, fs_path, sizeof(fs_path))) { send_json_error(fd, 400, "bad path"); return; }
    DIR* dir = opendir(fs_path);
    if (!dir) { send_json_error(fd, 404, "not found"); return; }

    char* body = (char*)malloc(256 * 1024);
    if (!body) { closedir(dir); send_json_error(fd, 500, "oom"); return; }
    size_t cap = 256 * 1024;
    size_t off = 0;
    off += (size_t)snprintf(body + off, cap - off, "{\"ok\":true,\"path\":\"");
    {
        char esc[TS_MAX_PATH * 2];
        json_escape(req_path, esc, sizeof(esc));
        off += (size_t)snprintf(body + off, cap - off, "%s\",\"entries\":[", esc);
    }
    bool first = true;
    struct dirent* ent;
    while ((ent = readdir(dir)) != NULL && off + 1024 < cap) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
        char child[TS_MAX_PATH];
        snprintf(child, sizeof(child), "%s/%s", fs_path, ent->d_name);
        struct stat st;
        if (stat(child, &st) != 0) continue;
        char name_esc[512];
        json_escape(ent->d_name, name_esc, sizeof(name_esc));
        off += (size_t)snprintf(body + off, cap - off,
            "%s{\"name\":\"%s\",\"dir\":%s,\"size\":%llu,\"created\":%llu,\"modified\":%llu}",
            first ? "" : ",", name_esc, S_ISDIR(st.st_mode) ? "true" : "false",
            (unsigned long long)(S_ISDIR(st.st_mode) ? 0 : st.st_size),
            (unsigned long long)st.st_ctime, (unsigned long long)st.st_mtime);
        first = false;
    }
    closedir(dir);
    off += (size_t)snprintf(body + off, cap - off, "]}");
    send_simple(fd, 200, "OK", "application/json", body);
    free(body);
}

static void handle_api_mkdir(int fd, const char* query) {
    char req[TS_MAX_PATH] = {0}, fs[TS_MAX_PATH] = {0};
    query_get(query, "path", req, sizeof(req));
    if (!req[0] || !safe_path(req, fs, sizeof(fs))) { send_json_error(fd, 400, "bad path"); return; }
    /* mkdir -p style for single level */
    char tmp[TS_MAX_PATH];
    snprintf(tmp, sizeof(tmp), "%s", fs);
    for (char* p = tmp + 6; *p; p++) {
        if (*p == '/') { *p = 0; mkdir(tmp, 0777); *p = '/'; }
    }
    if (mkdir(fs, 0777) != 0 && errno != EEXIST) { send_json_error(fd, 500, "mkdir failed"); return; }
    send_simple(fd, 200, "OK", "application/json", "{\"ok\":true}");
}

static void handle_api_delete(int fd, const char* query) {
    char req[TS_MAX_PATH] = {0}, fs[TS_MAX_PATH] = {0};
    query_get(query, "path", req, sizeof(req));
    if (!req[0] || !safe_path(req, fs, sizeof(fs))) { send_json_error(fd, 400, "bad path"); return; }
    if (strcmp(fs, "sdmc:/") == 0 || strcmp(fs, "sdmc:/switch") == 0) { send_json_error(fd, 403, "refused"); return; }
    struct stat st;
    if (stat(fs, &st) != 0) { send_json_error(fd, 404, "not found"); return; }
    int rc = 0;
    if (S_ISDIR(st.st_mode)) {
        /* shallow recursive delete */
        DIR* d = opendir(fs);
        if (d) {
            struct dirent* e;
            while ((e = readdir(d)) != NULL) {
                if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
                char child[TS_MAX_PATH]; snprintf(child, sizeof(child), "%s/%s", fs, e->d_name);
                struct stat cs; if (stat(child, &cs) == 0 && S_ISDIR(cs.st_mode)) {
                    /* one level deeper best-effort */
                    DIR* d2 = opendir(child); if (d2) { struct dirent* e2; while ((e2 = readdir(d2))) { if (!strcmp(e2->d_name, ".")||!strcmp(e2->d_name,"..")) continue; char c2[TS_MAX_PATH]; snprintf(c2,sizeof(c2),"%s/%s",child,e2->d_name); remove(c2);} closedir(d2);} rmdir(child);
                } else remove(child);
            }
            closedir(d);
        }
        rc = rmdir(fs);
    } else {
        rc = remove(fs);
    }
    if (rc != 0) { send_json_error(fd, 500, "delete failed"); return; }
    send_simple(fd, 200, "OK", "application/json", "{\"ok\":true}");
}

static void handle_api_rename(int fd, const char* query) {
    char from[TS_MAX_PATH] = {0}, to[TS_MAX_PATH] = {0}, fs_from[TS_MAX_PATH] = {0}, fs_to[TS_MAX_PATH] = {0};
    query_get(query, "from", from, sizeof(from));
    query_get(query, "to", to, sizeof(to));
    if (!from[0] || !to[0] || !safe_path(from, fs_from, sizeof(fs_from)) || !safe_path(to, fs_to, sizeof(fs_to))) {
        send_json_error(fd, 400, "bad path"); return;
    }
    struct stat st;
    if (stat(fs_to, &st) == 0) { send_json_error(fd, 409, "already exists"); return; }
    if (rename(fs_from, fs_to) != 0) { send_json_error(fd, 500, "rename failed"); return; }
    send_simple(fd, 200, "OK", "application/json", "{\"ok\":true}");
}

static void handle_api_move(int fd, const char* query) { handle_api_rename(fd, query); }

static bool guest_upload_ok(TransferServer* s, const char* fs, const char* session, uint64_t total) {
    bool ok=false;
    if (!session[0]) return false;
    mutexLock(&s->jobs_lock);
    for (int i=0;i<s->job_count;++i) {
        Job* j=&s->jobs[i];
        if (j->direction==1 && j->guest_owned && !j->done &&
            !strcmp(j->path,fs) && !strcmp(j->session,session) && j->bytes_total==total) { ok=true; break; }
    }
    mutexUnlock(&s->jobs_lock);
    return ok;
}
static void handle_api_create(TransferServer* s, int fd, const char* query, bool guest) {
    char req[TS_MAX_PATH] = {0}, fs[TS_MAX_PATH] = {0};
    char sz[32] = {0};
    query_get(query, "path", req, sizeof(req));
    query_get(query, "size", sz, sizeof(sz));
    if (!req[0] || !safe_path(req, fs, sizeof(fs))) { send_json_error(fd, 400, "bad path"); return; }
    /* ensure parent */
    char tmp[TS_MAX_PATH]; snprintf(tmp, sizeof(tmp), "%s", fs);
    char* slash = strrchr(tmp, '/'); if (slash && slash > tmp + 5) { *slash = 0; for (char* p = tmp + 6; *p; p++) { if (*p=='/') { *p=0; mkdir(tmp,0777); *p='/'; } } mkdir(tmp,0777); }
    uint64_t want = 0;
    if (sz[0] && !transfer_u63(sz,&want)) { send_json_error(fd,400,"invalid file size"); return; }
    char xsess[48] = {0};
    query_get(query, "x", xsess, sizeof(xsess));
    FILE* f = NULL;
    if (guest) {
        if (!xsess[0]) { send_json_error(fd,400,"upload session required"); return; }
        if (guest_upload_ok(s,fs,xsess,want)) { send_simple(fd,200,"OK","application/json","{\"ok\":true}"); return; }
        int filefd = open(fs,O_WRONLY|O_CREAT|O_EXCL,0666);
        if (filefd < 0) { send_json_error(fd,409,"cannot create new guest file; existing files require pairing"); return; }
        f = fdopen(filefd,"wb");
        if (!f) { close(filefd); unlink(fs); }
    } else {
        ul_forget(s, fs);
        f = fopen(fs,"wb");
    }
    if (!f) { send_json_error(fd, 500, "create failed"); return; }
    /* Give the file its final size now: chunks are written at arbitrary
     * offsets and this filesystem cannot extend a file by seeking past EOF. */
    int sized = 1;
    if (want > 0) sized = (ftruncate(fileno(f), (off_t)want) == 0);
    if (fclose(f) != 0) sized=0;
    if (!sized) { if(guest)unlink(fs); send_json_error(fd, 507, "cannot size file"); return; }
    if (guest) {
        job_begin(s,fs,1,xsess);
        mutexLock(&s->jobs_lock);
        for(int i=0;i<s->job_count;++i) {
            Job* j=&s->jobs[i];
            if(j->direction==1 && !strcmp(j->path,fs) && !strcmp(j->session,xsess)){
                j->guest_owned=true; j->inflight=0; j->bytes_total=want; j->done=want==0; break;
            }
        }
        mutexUnlock(&s->jobs_lock);
        send_simple(fd,200,"OK","application/json","{\"ok\":true}");
        return;
    }
    /* reset job so progress starts clean for a new upload session */
    mutexLock(&s->jobs_lock);
    for (int i = 0; i < s->job_count; i++) {
        if (strcmp(s->jobs[i].path, fs) == 0 && s->jobs[i].direction == 1) {
            s->jobs[i].guest_owned = false;
            s->jobs[i].bytes_done = 0;
            s->jobs[i].bytes_total = sz[0] ? (uint64_t)strtoull(sz,NULL,10) : s->jobs[i].bytes_total;
            s->jobs[i].done = 0; s->jobs[i].failed = 0; s->jobs[i].active = 1;
            s->jobs[i].bps = 0; s->jobs[i].window_bytes = 0; s->jobs[i].window_tick = 0;
            s->jobs[i].completed_tick = 0;
            snprintf(s->jobs[i].session, sizeof(s->jobs[i].session), "%s", xsess);
            break;
        }
    }
    mutexUnlock(&s->jobs_lock);
    send_simple(fd, 200, "OK", "application/json", "{\"ok\":true}");
}

static int recv_headers(int fd, char* buf, size_t buf_size, size_t* out_len, char** body_start) {
    size_t len = 0;
    while (len + 1 < buf_size) {
        ssize_t n = recv(fd, buf + len, buf_size - 1 - len, 0);
        if (n <= 0) return -1;
        len += (size_t)n;
        buf[len] = 0;
        char* end = strstr(buf, "\r\n\r\n");
        if (end) { *body_start = end + 4; *out_len = len; return 0; }
    }
    return -1;
}

static const char* ci_find(const char* hay, const char* needle) {
    size_t nlen = strlen(needle);
    if (!nlen) return hay;
    for (const char* p = hay; *p; p++) {
        size_t i = 0;
        while (needle[i] && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) i++;
        if (i == nlen) return p;
    }
    return NULL;
}

static int64_t header_content_length(const char* headers) {
    char value[32]; uint64_t n;
    return web_header_value(headers,"Content-Length",value,sizeof value)==1 &&
        transfer_u63(value,&n) ? (int64_t)n : -1;
}

static void handle_ul(TransferServer* s, int fd, const char* url_path, char* headers, size_t hdr_len, char* body_start, bool guest) {
    /* /ul/<path>?offset=N */
    const char* p = url_path + 3; /* skip /ul */
    char path_enc[TS_MAX_PATH] = {0};
    const char* q = strchr(p, '?');
    size_t plen = q ? (size_t)(q - p) : strlen(p);
    if (plen >= sizeof(path_enc)) plen = sizeof(path_enc) - 1;
    memcpy(path_enc, p, plen); path_enc[plen] = 0;
    char path_dec[TS_MAX_PATH] = {0};
    url_decode(path_enc, path_dec, sizeof(path_dec));
    char fs[TS_MAX_PATH] = {0};
    /* path_dec comes as /switch/... (no sdmc:) */
    if (!safe_path(path_dec, fs, sizeof(fs))) { send_json_error(fd, 400, "bad path"); return; }

    uint64_t offset=0, known_total=0;
    if (q) {
        char off[32]={0}, sz[32]={0};
        query_get(q+1,"offset",off,sizeof off); query_get(q+1,"size",sz,sizeof sz);
        if(!sz[0])query_get(q+1,"total",sz,sizeof sz);
        if((off[0]&&!transfer_u63(off,&offset)) || (sz[0]&&!transfer_u63(sz,&known_total))){
            send_json_error(fd,400,"invalid offset or total"); return;
        }
    }
    int64_t clen=header_content_length(headers);
    if(clen<0 || (uint64_t)clen>INT64_MAX-offset){
        send_json_error(fd,400,"invalid length"); return;
    }
    uint64_t chunk_end=offset+(uint64_t)clen;
    /* Writing past a file's end does not extend it on this filesystem, so a
     * chunked upload needs the final size up front (sent as total=). */
    if (known_total == 0) known_total = chunk_end;
    if (chunk_end > known_total) { send_json_error(fd, 400, "chunk past end"); return; }

    char xsess[48] = {0};
    if (q) query_get(q + 1, "x", xsess, sizeof(xsess));

    if (guest && !guest_upload_ok(s,fs,xsess,known_total)) { send_json_error(fd,403,"create a new upload session first"); return; }
    UlFile* uf = ul_acquire(s, fs, known_total);
    if (!uf) { send_json_error(fd, 503, "upload busy"); return; }
    job_begin(s, fs, 1, xsess);
    job_set_total(s, fs, 1, known_total);

    size_t already = hdr_len - (size_t)(body_start - headers);
    int64_t remaining = clen;
    uint64_t woff = (uint64_t)offset;
    size_t pending = 0;
    int failed = 0;
    char* buf = (char*)malloc(TS_RECV_BUF);
    if (!buf) { ul_release(s, uf); job_finish(s, fs, 1, 1); send_json_error(fd, 500, "oom"); return; }
    /* Coalesce small socket reads into the existing 512 KiB buffer before
     * acquiring the SD file lock. Parallel chunks no longer force a seek
     * and a tiny write for every TCP packet. No new buffers or offsets. */
    size_t filled=0;
    if (already > 0) {
        size_t take = already > (size_t)remaining ? (size_t)remaining : already;
        remaining -= (int64_t)take;
        memcpy(buf,body_start,take);filled=take;
    }
    while (remaining > 0 || filled > 0) {
        if (filled && (filled==TS_RECV_BUF || remaining==0)) {
            if (!failed && ul_write(uf,woff,buf,filled)!=0) failed=1;
            if (!failed) {woff+=filled;pending+=filled;}
            filled=0;
            if (pending>=1048576){ts_account_up(pending);job_add_bytes(s,fs,pending,1);pending=0;}
        }
        if (remaining==0) break;
        size_t room=TS_RECV_BUF-filled;
        size_t want=remaining>(int64_t)room?room:(size_t)remaining;
        ssize_t n=recv(fd,buf+filled,want,0);
        if(n<0 && errno==EINTR)continue;
        if(n<=0){failed=1;break;}
        remaining-=(int64_t)n;
        if(!failed)filled+=(size_t)n;
    }
    if (pending > 0) { ts_account_up(pending); job_add_bytes(s, fs, pending, 1); pending = 0; }
    free(buf);
    if (ul_release(s, uf) != 0) failed=1;
    if (failed || remaining != 0) {
        job_finish(s, fs, 1, 1);
        send_json_error(fd, 500, failed ? "write failed" : "incomplete");
        return;
    }
    /* Complete only when every byte of the file arrived (chunked uploads send many requests). */
    job_finish(s, fs, 1, 0);
    char resp[128];
    snprintf(resp, sizeof(resp), "{\"ok\":true,\"written\":%lld}", (long long)clen);
    send_simple(fd, 200, "OK", "application/json", resp);
}

static void handle_dl(TransferServer* s, int fd, const char* url_path, const char* headers, int head_only) {
    const char* p = url_path + 3; /* /dl */
    char path_enc[TS_MAX_PATH] = {0};
    const char* q = strchr(p, '?');
    size_t plen = q ? (size_t)(q - p) : strlen(p);
    if (plen >= sizeof(path_enc)) plen = sizeof(path_enc) - 1;
    memcpy(path_enc, p, plen); path_enc[plen] = 0;
    char path_dec[TS_MAX_PATH] = {0};
    url_decode(path_enc, path_dec, sizeof(path_dec));
    char fs[TS_MAX_PATH] = {0};
    if (!safe_path(path_dec, fs, sizeof(fs))) { send_json_error(fd, 400, "bad path"); return; }
    struct stat st;
    if (stat(fs, &st) != 0 || S_ISDIR(st.st_mode)) { send_json_error(fd, 404, "not found"); return; }
    FILE* f = fopen(fs, "rb");
    if (!f) { send_json_error(fd, 500, "open failed"); return; }
    const char* name = strrchr(fs, '/'); name = name ? name + 1 : fs;

    /* HTTP Range: the web page downloads big files in parallel chunks
     * (one request per chunk). Without this the whole file was sent for
     * every chunk request, which duplicated traffic and broke progress. */
    uint64_t file_size = (uint64_t)st.st_size;
    uint64_t start = 0, len = file_size;
    int partial = 0;
    const char* rng = ci_find(headers, "\r\nRange:");
    if (rng) {
        const char* eq = strchr(rng, '=');
        unsigned long long a = 0, b = 0;
        if (eq && sscanf(eq + 1, "%llu-%llu", &a, &b) == 2 &&
            b >= a && a < file_size) {
            if (b >= file_size) b = file_size - 1;
            start = (uint64_t)a;
            len = (uint64_t)(b - a + 1);
            partial = 1;
        }
    }
    if (head_only) {
        send_fmt(fd, "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %llu\r\nAccept-Ranges: bytes\r\nConnection: close\r\n\r\n",
                 (unsigned long long)file_size);
        fclose(f);
        return;
    }
    if (partial) {
        send_fmt(fd, "HTTP/1.1 206 Partial Content\r\nContent-Type: application/octet-stream\r\nContent-Length: %llu\r\nContent-Range: bytes %llu-%llu/%llu\r\nAccept-Ranges: bytes\r\nContent-Disposition: attachment; filename=\"%s\"\r\nConnection: close\r\n\r\n",
                 (unsigned long long)len,
                 (unsigned long long)start, (unsigned long long)(start + len - 1),
                 (unsigned long long)file_size, name);
    } else {
        send_fmt(fd, "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %llu\r\nAccept-Ranges: bytes\r\nContent-Disposition: attachment; filename=\"%s\"\r\nConnection: close\r\n\r\n",
                 (unsigned long long)file_size, name);
    }

    char xsess[48] = {0};
    if (q) query_get(q + 1, "x", xsess, sizeof(xsess));
    job_begin(s, fs, 0, xsess);
    job_set_total(s, fs, 0, file_size);
    setvbuf(f, NULL, _IOFBF, TS_RECV_BUF);
    if (start > 0) fseek(f, (long)start, SEEK_SET);

    char* buf = (char*)malloc(TS_RECV_BUF);
    if (!buf) { fclose(f); job_finish(s, fs, 0, 1); send_json_error(fd, 500, "oom"); return; }
    uint64_t left = len;
    size_t pending = 0;
    int failed = 0;
    while (left > 0) {
        size_t want = left > TS_RECV_BUF ? TS_RECV_BUF : (size_t)left;
        size_t n = fread(buf, 1, want, f);
        if (n == 0) { failed = 1; break; }
        if (send_all(fd, buf, n) != 0) { failed = 1; break; }
        left -= (uint64_t)n;
        pending += n;
        if (pending >= 1048576) { ts_account_down(pending); job_add_bytes(s, fs, pending, 0); pending = 0; }
    }
    if (pending > 0) { ts_account_down(pending); job_add_bytes(s, fs, pending, 0); }
    job_finish(s, fs, 0, failed);
    free(buf);
    fclose(f);
}

/* A browser must explicitly acquire a short lease. A stale/hidden tab cannot
 * renew it after Stop; file transfers always have scheduling priority. */
#define REMOTE_LEASE_NS 10000000000ULL
#define REMOTE_QUIET_NS 2000000000ULL
static bool remote_busy(TransferServer* s) {
    return s->remote_file_requests > 0 || armGetSystemTick() < s->remote_quiet_until;
}
static bool remote_owner_locked(TransferServer* s, const char* client) {
    return client[0] && !strcmp(client,s->remote_client) &&
        armGetSystemTick() < s->remote_wanted_until;
}
static void remote_clear_locked(TransferServer* s) {
    s->remote_wanted_until=0;
    s->remote_visual=false;
    s->remote_client[0]=0;
    s->frame_valid=false;
    free(s->frame); s->frame=NULL;
    mutexLock(&s->input_lock);
    s->input_head=s->input_tail=0;
    mutexUnlock(&s->input_lock);
}
static bool remote_client_id(const char* query,char client[33]) {
    char raw[64]={0}; query_get(query,"client",raw,sizeof raw);
    if(strlen(raw)!=32) return false;
    for(int i=0;i<32;i++)if(!isxdigit((unsigned char)raw[i]))return false;
    memcpy(client,raw,33);return true;
}
static void handle_remote_control(TransferServer* s,int fd,const char* query,bool start) {
    char client[33]={0};
    if(!remote_client_id(query,client)){send_json_error(fd,400,"Invalid or expired remote session; reload page");return;}
    mutexLock(&s->frame_lock);
    if(start){
        if(s->remote_wanted_until && armGetSystemTick()<s->remote_wanted_until && !remote_owner_locked(s,client)){
            mutexUnlock(&s->frame_lock);send_json_error(fd,409,"Remote already open in another tab");return;
        }
        remote_clear_locked(s);
        memcpy(s->remote_client,client,33);
        char visual[8]={0};query_get(query,"visual",visual,sizeof visual);s->remote_visual=!strcmp(visual,"1");
        s->remote_wanted_until=armGetSystemTick()+armNsToTicks(REMOTE_LEASE_NS);
    }else if(!strcmp(client,s->remote_client))remote_clear_locked(s);
    mutexUnlock(&s->frame_lock);
    send_simple(fd,200,"OK","application/json","{\"ok\":true}");
}
static void remote_empty(int fd,const char* state) {
    send_fmt(fd,"HTTP/1.1 204 No Content\r\nX-Remote-State: %s\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",state);
}
static void handle_screen(TransferServer* s,int fd,const char* query) {
    char client[33]={0},since[24]={0};
    if(!remote_client_id(query,client)){send_json_error(fd,403,"Invalid or expired remote session; reload page");return;}
    query_get(query,"since",since,sizeof since);
    mutexLock(&s->frame_lock);
    if(!remote_owner_locked(s,client)){mutexUnlock(&s->frame_lock);send_json_error(fd,403,"Invalid or expired remote session; reload page");return;}
    s->remote_wanted_until=armGetSystemTick()+armNsToTicks(REMOTE_LEASE_NS);
    if(remote_busy(s)){s->frame_valid=false;mutexUnlock(&s->frame_lock);remote_empty(fd,"transfer");return;}
    if(!s->frame_valid || !s->frame){mutexUnlock(&s->frame_lock);remote_empty(fd,"waiting");return;}
    uint32_t id=s->frame_id;
    unsigned fps=s->qa_fps10,frame_us=s->qa_frame_us,boot=s->qa_boot_ms;bool visual=s->remote_visual;
    if(s->frame_sending || id==strtoul(since,NULL,10)){mutexUnlock(&s->frame_lock);remote_empty(fd,"unchanged");return;}
    unsigned char* snapshot=malloc(REMOTE_RGB_SIZE);
    if(!snapshot){mutexUnlock(&s->frame_lock);send_json_error(fd,503,"frame memory");return;}
    memcpy(snapshot,s->frame,REMOTE_RGB_SIZE);s->frame_sending=true;
    mutexUnlock(&s->frame_lock);
    size_t size=0;unsigned char* png=remote_png_encode(snapshot,&size);
    free(snapshot);
    mutexLock(&s->frame_lock);
    bool allowed=remote_owner_locked(s,client) && !remote_busy(s);
    mutexUnlock(&s->frame_lock);
    if(!allowed)remote_empty(fd,"transfer");
    else if(!png)send_json_error(fd,503,"encode failed");
    else {
        /* A slow screen client must not hold a worker/socket for ten seconds. */
        struct timeval short_timeout={.tv_sec=1,.tv_usec=0};
        setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&short_timeout,sizeof short_timeout);
        if(send_fmt(fd,"HTTP/1.1 200 OK\r\nContent-Type: image/png\r\nContent-Length: %zu\r\nX-Frame-Id: %u\r\nX-Remote-State: live\r\nX-Visual-QA: %u\r\nX-Present-Fps10: %u\r\nX-Frame-Us: %u\r\nX-Boot-Ms: %u\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",size,id,(unsigned)visual,fps,frame_us,boot)==0)send_all(fd,png,size);
    }
    free(png);mutexLock(&s->frame_lock);s->frame_sending=false;mutexUnlock(&s->frame_lock);
}
#include "transfer_page.h"
#include "remote_page.inc"
static void handle_remote(TransferServer* s,int fd) { (void)s; send_simple(fd,200,"OK","text/html; charset=utf-8",REMOTE_HTML); }

static void handle_index(int fd) {
    /* Insert a small first-party diagnostic link into the existing web manager,
     * without modifying its upload / download implementation. */
    static const char link[] = "<a href='/diagnostics/windows.cmd' download style='display:inline-flex;align-items:center;color:#8dc4ff;padding:9px 14px;text-decoration:none;font-weight:700'>USB Diagnostics (Windows)</a>";
    static const char old_version[] = "v4.0.2";
    #ifdef APP_VERSION
    static const char new_version[] = "v" APP_VERSION;
#else
    static const char new_version[] = "v6.2.0-beta.2";
#endif
    const unsigned char* data = transfer_page_html;
    size_t len = transfer_page_html_size, offset = 0, version = len;
    const char* marker = "<span class=\"meta\" id=\"free\">";
    size_t marker_len = strlen(marker);
    for (size_t i = 0; i + marker_len <= len; ++i)
        if (!memcmp(data+i, marker, marker_len)) { offset=i; break; }
    for (size_t i = 0; i + sizeof(old_version)-1 <= len; ++i)
        if (!memcmp(data+i,old_version,sizeof(old_version)-1)) {version=i;break;}
    if (!offset) offset=len;
    send_fmt(fd, "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n", len+sizeof(link)-1+(version<offset?sizeof(new_version)-sizeof(old_version):0));
    if(version<offset) {
        send_all(fd,data,version);
        send_all(fd,new_version,sizeof(new_version)-1);
        send_all(fd,data+version+sizeof(old_version)-1,offset-version-(sizeof(old_version)-1));
    } else send_all(fd,data,offset);
    send_all(fd,link,sizeof(link)-1);
    send_all(fd,data+offset,len-offset);
}

static void handle_windows_diagnostics(int fd) {
    send_fmt(fd, "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Disposition: attachment; filename=AllNROStore-USB-ETW.cmd\r\nX-Content-Type-Options: nosniff\r\nCache-Control: no-store\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n", sizeof(diagnostics_cmd)-1);
    send_all(fd,diagnostics_cmd,sizeof(diagnostics_cmd)-1);
}


static bool remote_queue_input(TransferServer* s,const char* client,uint64_t mask,int x,int y,bool tap){
    bool ok=false;mutexLock(&s->frame_lock);
    if(remote_owner_locked(s,client)&&!remote_busy(s)){
        mutexLock(&s->input_lock);
        int next=(s->input_tail+1)%32;
        if(next!=s->input_head){s->input[s->input_tail]=(InputEvent){.buttons=mask,.touch_x=x,.touch_y=y,.touch_tap=tap,.valid=true};s->input_tail=next;ok=true;}
        mutexUnlock(&s->input_lock);
    }
    mutexUnlock(&s->frame_lock);return ok;
}
static void handle_input(TransferServer* s, int fd, const char* query) {
    char btn[64] = {0};
    query_get(query, "button", btn, sizeof(btn));
    uint64_t mask = 0;
    if (strcasecmp(btn, "A")==0) mask = HidNpadButton_A;
    else if (strcasecmp(btn, "B")==0) mask = HidNpadButton_B;
    else if (strcasecmp(btn, "X")==0) mask = HidNpadButton_X;
    else if (strcasecmp(btn, "Y")==0) mask = HidNpadButton_Y;
    else if (strcasecmp(btn, "L")==0) mask = HidNpadButton_L;
    else if (strcasecmp(btn, "R")==0) mask = HidNpadButton_R;
    else if (strcasecmp(btn, "ZL")==0) mask = HidNpadButton_ZL;
    else if (strcasecmp(btn, "ZR")==0) mask = HidNpadButton_ZR;
    else if (strcasecmp(btn, "Plus")==0 || strcmp(btn,"+")==0) mask = HidNpadButton_Plus;
    else if (strcasecmp(btn, "Minus")==0 || strcmp(btn,"-")==0) mask = HidNpadButton_Minus;
    else if (strcasecmp(btn, "Up")==0) mask = HidNpadButton_Up;
    else if (strcasecmp(btn, "Down")==0) mask = HidNpadButton_Down;
    else if (strcasecmp(btn, "Left")==0) mask = HidNpadButton_Left;
    else if (strcasecmp(btn, "Right")==0) mask = HidNpadButton_Right;
    else { send_json_error(fd, 400, "unknown button"); return; }
    char client[33]={0};
    if(!remote_client_id(query,client)){send_json_error(fd,400,"Invalid or expired remote session; reload page");return;}
    if(!remote_queue_input(s,client,mask,0,0,false)) {send_json_error(fd,409,"Remote inactive, paused or queue full");return;}
    send_simple(fd, 200, "OK", "application/json", "{\"ok\":true}");
}

static void handle_api_log(int fd, const char* query) {
    /* Plain-text tail of the app log (default) or the USB bring-up log, so a
     * device that misbehaves can be diagnosed from the same PC session that is
     * already talking to port 7777. Read-only, size-capped. */
    char which[16] = {0};
    query_get(query, "file", which, sizeof(which));
    const char* fs_path = "sdmc:/allnrostore/allnrostore.log";
    if (strcasecmp(which, "usb") == 0)
        fs_path = "sdmc:/allnrostore/usb.log";
    else if (strcasecmp(which, "catalog") == 0)
        fs_path = "sdmc:/allnrostore/allnrostore.log";

    FILE* f = fopen(fs_path, "rb");
    if (!f) {
        send_simple(fd, 200, "OK", "text/plain; charset=utf-8",
                    "no log file yet\n");
        return;
    }
    uint64_t size = 0;
    if (fseek(f, 0, SEEK_END) == 0) {
        const long end = ftell(f);
        if (end > 0)
            size = (uint64_t)end;
    }
    const uint64_t cap = 200 * 1024;
    uint64_t start = size > cap ? size - cap : 0;
    if (fseek(f, (long)start, SEEK_SET) != 0) {
        fclose(f);
        send_json_error(fd, 500, "seek failed");
        return;
    }
    send_fmt(fd, "HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\n"
                 "Content-Length: %llu\r\nCache-Control: no-store\r\n"
                 "Connection: close\r\n\r\n",
             (unsigned long long)(size - start));
    char buf[4096];
    uint64_t left = size - start;
    while (left > 0) {
        const size_t want = left > sizeof(buf) ? sizeof(buf) : (size_t)left;
        const size_t got = fread(buf, 1, want, f);
        if (got == 0)
            break;
        if (send_all(fd, buf, got) != 0)
            break;
        left -= got;
    }
    fclose(f);
}

static void random_hex(char* out, size_t bytes) {
    unsigned char buf[16];
    static const char hex[] = "0123456789abcdef";
    randomGet(buf, bytes);
    for (size_t i = 0; i < bytes; ++i) {
        out[i*2] = hex[buf[i] >> 4];
        out[i*2+1] = hex[buf[i] & 15];
    }
    out[bytes*2] = 0;
}

static bool paired_request(TransferServer* s, const char* headers) {
    char cookie[1024], code[64];
    int c = web_header_value(headers, "Cookie", cookie, sizeof(cookie));
    int p = web_header_value(headers, "X-SW2-Password", code, sizeof(code));
    if (c < 0 || p < 0) return false;
    mutexLock(&s->lock);
    bool allowed = (c == 1 && web_cookie_matches(cookie, s->session_token)) ||
                   (p == 1 && web_secret_equal(code, s->pair_code));
    mutexUnlock(&s->lock);
    return allowed;
}

static void handle_pairing(TransferServer* s, int fd, const char* headers) {
    if (s->guest) { send_simple(fd, 200, "OK", "application/json", "{\"ok\":true}"); return; }
    char code[64], token[33];
    if (web_header_value(headers, "X-SW2-Password", code, sizeof(code)) != 1 ||
        !web_secret_equal(code, s->pair_code)) {
        send_json_error(fd, 401, "wrong password");
        return;
    }
    mutexLock(&s->lock);
    snprintf(token, sizeof(token), "%s", s->session_token);
    mutexUnlock(&s->lock);
    const char* body = "{\"ok\":true}";
    send_fmt(fd, "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nCache-Control: no-store\r\nSet-Cookie: allnro_session=%s; Path=/; HttpOnly; SameSite=Strict\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n", token, strlen(body));
    send_all(fd, body, strlen(body));
}

bool transfer_server_pause_for_store(TransferServer* s) {
    if (!s) return true;
    mutexLock(&s->lock);
    bool idle = s->active_transfers == 0;
    if (idle) s->store_paused = true;
    mutexUnlock(&s->lock);
    return idle;
}

void transfer_server_resume(TransferServer* s) {
    if (!s) return;
    mutexLock(&s->lock);
    s->store_paused = false;
    mutexUnlock(&s->lock);
}

bool transfer_server_take_cover_key(TransferServer*s,char out[33]){
    if(!s||!out)return false;mutexLock(&s->lock);
    bool ready=s->cover_key_pending;
    if(ready){memcpy(out,s->cover_key,33);memset(s->cover_key,0,33);s->cover_key_pending=false;}
    mutexUnlock(&s->lock);return ready;
}
static void handle_cover_key(TransferServer*s,int fd,const char*headers){
    if(!s->guest&&!paired_request(s,headers)){send_json_error(fd,403,"Enable pairing and sign in first");return;}
    char key[64]={0};if(web_header_value(headers,"X-Cover-Key",key,sizeof key)!=1){send_json_error(fd,400,"Missing key");return;}
    bool clear=!strcmp(key,"clear"),valid=strlen(key)==32;
    if(valid)for(const char*p=key;*p;p++)if(!isxdigit((unsigned char)*p)){valid=false;break;}
    if(!valid&&!clear){memset(key,0,sizeof key);send_json_error(fd,400,"Expected 32 hexadecimal characters");return;}
    mutexLock(&s->lock);memset(s->cover_key,0,33);if(!clear)memcpy(s->cover_key,key,32);s->cover_key_pending=true;mutexUnlock(&s->lock);
    memset(key,0,sizeof key);send_simple(fd,200,"OK","application/json","{\"ok\":true}");
}

void transfer_server_internet_status(TransferServer*s,InternetDownloadStatus*out){
    memset(out,0,sizeof *out);if(!s)return;
    mutexLock(&s->lock);*out=s->internet;
    if(out->state==1 && armGetSystemTick()-s->internet_last_tick>armNsToTicks(2500000000ULL))out->bps=0;
    mutexUnlock(&s->lock);
}
static void internet_status_json(TransferServer*s,int fd){
    InternetDownloadStatus st;transfer_server_internet_status(s,&st);
    char name[800],json[1200];json_escape(st.name,name,sizeof name);
    snprintf(json,sizeof json,"{\"ok\":true,\"state\":%d,\"source\":\"%s\",\"name\":\"%s\",\"received\":%" PRIu64 ",\"total\":%" PRIu64 ",\"bps\":%" PRIu64 "}",st.state,st.source,name,st.received,st.total,st.bps);
    send_simple(fd,200,"OK","application/json",json);
}
typedef struct { TransferServer*s; const char*path; uint64_t last; } InternetJob;
static void internet_progress(unsigned long long received,unsigned long long total,void*user){
    InternetJob*j=user;
    mutexLock(&j->s->lock);
    InternetDownloadStatus*st=&j->s->internet;
    st->received=received;if(total)st->total=total;
    u64 now=armGetSystemTick(),elapsed=now-j->s->internet_last_tick;
    if(received>=j->s->internet_last_bytes&&elapsed>=armNsToTicks(500000000ULL)){
        st->bps=(uint64_t)((double)(received-j->s->internet_last_bytes)*armGetSystemTickFreq()/elapsed);
        j->s->internet_last_bytes=received;j->s->internet_last_tick=now;
    }
    mutexUnlock(&j->s->lock);
    job_set_total(j->s,j->path,1,total);
    if(received>j->last){uint64_t delta=received-j->last;ts_account_up(delta);job_add_bytes(j->s,j->path,delta,1);j->last=received;}
}
static bool internet_cancel(void*user){return !((TransferServer*)user)->running;}
static void internet_save(TransferServer*s,int fd,const char*query,const char*url,const char*source){
    char req[512]={0},fs[TS_MAX_PATH]={0};
    query_get(query,"path",req,sizeof req);
    if(!req[0]||strlen(req)>=500||!safe_path(req,fs,sizeof fs)||strlen(fs)>=500||strlen(fs)<=6){
        send_json_error(fd,400,"Invalid destination path");return;
    }
    char*name=strrchr(fs,'/');
    if(!name||!name[1]||name[1]=='.'){send_json_error(fd,400,"Invalid file name");return;}
    mutexLock(&s->lock);
    bool idle=s->active_transfers==1&&!s->internet_active&&!s->store_paused;
    if(idle){
        s->internet_active=true;memset(&s->internet,0,sizeof s->internet);
        s->internet.state=1;snprintf(s->internet.name,sizeof s->internet.name,"%s",name+1);
        snprintf(s->internet.source,sizeof s->internet.source,"%s",source);
        s->internet_last_bytes=0;s->internet_last_tick=armGetSystemTick();
    }
    mutexUnlock(&s->lock);
    if(!idle){send_json_error(fd,409,"Wait for other SD operations to finish");return;}
    struct stat st;int rc=-1;
    if(!lstat(fs,&st)||errno!=ENOENT){
        send_json_error(fd,409,"Destination already exists or is inaccessible");
    }else{
        job_begin(s,fs,1,NULL);
        InternetJob j={s,fs,0};char err[128]={0};
        rc=http_public_download(url,fs,err,sizeof err,internet_progress,&j,internet_cancel,s);
        if(!rc)job_set_total(s,fs,1,j.last);
        job_finish(s,fs,1,rc!=0);
        if(rc)send_json_error(fd,502,"Download failed; check URL, free space and filesystem limits");
        else send_simple(fd,200,"OK","application/json","{\"ok\":true}");
    }
    mutexLock(&s->lock);s->internet_active=false;s->internet.state=rc?3:2;if(!rc)s->internet.total=s->internet.received;s->internet.bps=0;mutexUnlock(&s->lock);
}
static void handle_internet(TransferServer*s,int fd,const char*query,const char*headers){
    if(!s->guest&&!paired_request(s,headers)){send_json_error(fd,403,"Enable pairing and sign in first");return;}
    char url[1024]={0};
    if(web_header_value(headers,"X-Download-URL",url,sizeof url)!=1||!public_https_url(url)){
        send_json_error(fd,400,"Use a public HTTPS file URL");return;
    }
    internet_save(s,fd,query,url,"HTTPS");memset(url,0,sizeof url);
}
static void tb_error(int fd,int rc,const char*op,int kind){
    char msg[128];snprintf(msg,sizeof msg,"%s",tb_message(rc));
    if(rc>0&&!strcmp(tb_reason(rc),"http")&&rc!=400&&rc!=401&&rc!=403&&rc!=404&&rc!=429&&rc!=503)snprintf(msg,sizeof msg,"TorBox HTTP %d",rc);
    fprintf(stderr,"TorBox op=%s kind=%d rc=%d reason=%s\n",op,kind,rc,tb_reason(rc));
    send_json_error(fd,rc==429?429:rc==401||rc==403?403:502,msg);
}
static bool tb_num(const char*query,const char*field,uint64_t*out){
    char value[32]={0};query_get(query,field,value,sizeof value);if(!value[0])return false;
    for(char*p=value;*p;p++)if(*p<'0'||*p>'9')return false;
    errno=0;char*e;*out=strtoull(value,&e,10);return !errno&&!*e;
}
static void tb_response(int fd,const char*json){
    send_fmt(fd,"HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nCache-Control: no-store\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",strlen(json));send_all(fd,json,strlen(json));
}
static void handle_torbox(TransferServer*s,int fd,const char*method,const char*path,const char*query,const char*headers){
    if(!s->guest&&!paired_request(s,headers)){send_json_error(fd,403,"Enable pairing and sign in first");return;}
    bool post=!strcmp(method,"POST");char key[TORBOX_KEY_CAP]={0};
    if(post&&!strcmp(path,"/api/torbox/key")){
        if(web_header_value(headers,"X-TorBox-Key",key,sizeof key)!=1){send_json_error(fd,400,"Missing key");return;}
        if(!strcmp(key,"clear")){mutexLock(&s->lock);memset(s->torbox_key,0,sizeof s->torbox_key);mutexUnlock(&s->lock);tb_response(fd,"{\"ok\":true}");return;}
        if(!torbox_key_valid(key)){memset(key,0,sizeof key);send_json_error(fd,400,"Invalid key format");return;}
        int rc=torbox_verify(key);
        if(!rc){mutexLock(&s->lock);memcpy(s->torbox_key,key,sizeof key);mutexUnlock(&s->lock);}
        memset(key,0,sizeof key);
        if(rc)tb_error(fd,rc,"verify",-1);else tb_response(fd,"{\"ok\":true}");
        return;
    }
    mutexLock(&s->lock);memcpy(key,s->torbox_key,sizeof key);mutexUnlock(&s->lock);
    if(!strcmp(method,"GET")&&!strcmp(path,"/api/torbox/status")){tb_response(fd,key[0]?"{\"ok\":true,\"configured\":true}":"{\"ok\":true,\"configured\":false}");goto finish;}
    if(!key[0]){send_json_error(fd,403,"Configure a TorBox API key in Settings");goto finish;}
    /* Account metadata is independent of SD writes. internet_save still enforces exclusive access. */
    char kind_name[16]={0};query_get(query,"kind",kind_name,sizeof kind_name);
    TorBoxKind kind=TB_WEB;
    if(!strcmp(kind_name,"torrent"))kind=TB_TORRENT;else if(!strcmp(kind_name,"usenet"))kind=TB_USENET;else if(kind_name[0]&&strcmp(kind_name,"web")){send_json_error(fd,400,"Unknown TorBox download type");goto finish;}
    if(post&&!strcmp(path,"/api/torbox/create")){
        char url[1024]={0},pw[128]={0};
        if(web_header_value(headers,"X-Download-URL",url,sizeof url)!=1||web_header_value(headers,"X-Link-Password",pw,sizeof pw)<0){
            send_json_error(fd,400,"Invalid link or password");goto finish;
        }
        uint64_t id=0;int rc=torbox_create_kind(key,kind,url,pw,&id);memset(url,0,sizeof url);memset(pw,0,sizeof pw);
        if(rc)tb_error(fd,rc,"create",kind);else {char json[100];snprintf(json,sizeof json,"{\"ok\":true,\"id\":\"%" PRIu64 "\"}",id);tb_response(fd,json);}
    }else if(!strcmp(method,"GET")&&!strcmp(path,"/api/torbox/list")){
        uint64_t offset=0;tb_num(query,"offset",&offset);
        if(offset>100000){send_json_error(fd,400,"Invalid offset");goto finish;}
        TorBoxItem*items=calloc(TORBOX_MAX_ITEMS,sizeof *items);char*json=malloc(65536);
        if(!items||!json){free(items);free(json);send_json_error(fd,500,"Out of memory");goto finish;}
        size_t count=0;int rc=torbox_list_kind(key,kind,(unsigned)offset,items,&count);
        if(rc)tb_error(fd,rc,"list",kind);else{
            size_t n=(size_t)snprintf(json,65536,"{\"ok\":true,\"items\":[");
            for(size_t i=0;i<count;i++){char name[1200],state[400];json_escape(items[i].name,name,sizeof name);json_escape(items[i].state,state,sizeof state);
                n+=(size_t)snprintf(json+n,65536-n,"%s{\"id\":\"%" PRIu64 "\",\"name\":\"%s\",\"state\":\"%s\",\"size\":%" PRIu64 ",\"progress\":%.4f}",i?",":"",items[i].id,name,state,items[i].size,items[i].progress);
            }snprintf(json+n,65536-n,"]}");tb_response(fd,json);
        }free(items);free(json);
    }else if(!strcmp(method,"GET")&&!strcmp(path,"/api/torbox/files")){
        uint64_t id;if(!tb_num(query,"id",&id)||!id){send_json_error(fd,400,"Invalid download ID");goto finish;}
        TorBoxFile*files=calloc(TORBOX_MAX_FILES,sizeof *files);char*json=malloc(262144);
        if(!files||!json){free(files);free(json);send_json_error(fd,500,"Out of memory");goto finish;}
        size_t count=0;bool ready=false;int rc=torbox_files_kind(key,kind,id,files,&count,&ready);
        if(rc)tb_error(fd,rc,"files",kind);else{
            size_t n=(size_t)snprintf(json,262144,"{\"ok\":true,\"ready\":%s,\"files\":[",ready?"true":"false");
            for(size_t i=0;i<count;i++){char name[1600];json_escape(files[i].name,name,sizeof name);
                n+=(size_t)snprintf(json+n,262144-n,"%s{\"id\":\"%" PRIu64 "\",\"name\":\"%s\",\"size\":%" PRIu64 "}",i?",":"",files[i].id,name,files[i].size);
            }snprintf(json+n,262144-n,"]}");tb_response(fd,json);
        }free(files);free(json);
    }else if(post&&!strcmp(path,"/api/torbox/download")){
        uint64_t id,file;if(!tb_num(query,"id",&id)||!id||!tb_num(query,"file",&file)){send_json_error(fd,400,"Invalid file or download ID");goto finish;}
        char url[1024]={0};int rc=torbox_link_kind(key,kind,id,file,url,sizeof url);
        if(rc)tb_error(fd,rc,"download",kind);else internet_save(s,fd,query,url,"TorBox");
        memset(url,0,sizeof url);
    }else if(post&&!strcmp(path,"/api/torbox/control")){
        uint64_t id;char op[20]={0};query_get(query,"operation",op,sizeof op);
        if(!tb_num(query,"id",&id)||!id||!op[0]){send_json_error(fd,400,"Invalid action");goto finish;}
        int rc=torbox_control(key,kind,id,op);if(rc)tb_error(fd,rc,"control",kind);else tb_response(fd,"{\"ok\":true}");
    }else send_json_error(fd,404,"Unknown TorBox action");
finish:
    memset(key,0,sizeof key);
}

static void dispatch_request(TransferServer* s, int fd, char* buf, size_t hdr_len, char* body) {
    /* parse request line */
    char method[16] = {0}, url[1024] = {0};
    sscanf(buf, "%15s %1023s", method, url);
    char* qmark = strchr(url, '?');
    char path[1024] = {0};
    char query[1024] = {0};
    if (qmark) { size_t l=(size_t)(qmark-url); if(l>=sizeof(path))l=sizeof(path)-1; memcpy(path,url,l); path[l]=0; snprintf(query,sizeof(query),"%s",qmark+1); }
    else snprintf(path,sizeof(path),"%s",url);

    if (!web_request_allowed(buf, s->port)) {
        send_json_error(fd, 403, "Use the console IPv4 address directly; cross-origin requests denied.");
        return;
    }
    if (strcmp(method, "OPTIONS") == 0) {
        send_json_error(fd, 405, "cross-origin preflight disabled");
        return;
    }

    if (strcmp(method, "GET") == 0 && strcmp(path, "/") == 0) { handle_index(fd); return; }
    if (strcmp(method, "GET") == 0 && strcmp(path, "/diagnostics/windows.cmd") == 0) { handle_windows_diagnostics(fd); return; }
    if (strcmp(path, "/api/login") == 0 && strcmp(method, "POST") == 0) {
        handle_pairing(s, fd, buf); return;
    }
    /* Open mode has no pairing prompts for any same-origin LAN operation.
     * The listener restricts it to the private IPv4 subnet of the console. */
    bool guest_request = false;
    bool paired = s->guest || paired_request(s, buf);
    if (!paired) {
        if (strcmp(path, "/remote") == 0 || strcmp(path, "/remote/") == 0)
            send_simple(fd, 401, "Unauthorized", "text/html", "<p>Pair with the console first. <a href='/'>Open All NRO Store</a></p>");
        else send_json_error(fd, 401, "password required");
        return;
    }
    if (strcmp(path, "/api/logout") == 0 && strcmp(method, "POST") == 0) {
        mutexLock(&s->lock);
        random_hex(s->session_token, 16);
        memset(s->torbox_key,0,sizeof s->torbox_key);
        mutexUnlock(&s->lock);
        const char* body = "{\"ok\":true}";
        send_fmt(fd, "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nSet-Cookie: allnro_session=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n", strlen(body));
        send_all(fd, body, strlen(body)); return;
    }

    if (strcmp(method, "GET") == 0 && (strcmp(path, "/remote") == 0 || strcmp(path, "/remote/") == 0)) { handle_remote(s, fd); return; }
    if (!strncmp(path,"/api/torbox/",12)){handle_torbox(s,fd,method,path,query,buf);return;}
    if (!strcmp(method,"GET") && !strcmp(path,"/api/internet-progress")) {internet_status_json(s,fd);return;}
    if (!strcmp(method,"POST") && !strcmp(path,"/api/internet-download")) {handle_internet(s,fd,query,buf);return;}
    if (!strcmp(method,"POST") && !strcmp(path,"/api/cover-key")) {handle_cover_key(s,fd,buf);return;}
    if (!strcmp(method,"POST") && !strcmp(path,"/api/remote/start")) {handle_remote_control(s,fd,query,true);return;}
    if (!strcmp(method,"POST") && !strcmp(path,"/api/remote/stop")) {handle_remote_control(s,fd,query,false);return;}
    if (!strcmp(method,"GET") && !strcmp(path,"/api/remote/frame.png")) {handle_screen(s,fd,query);return;}
    if (!strcmp(method,"GET") && !strcmp(path,"/api/screen.bmp")) {send_json_error(fd,410,"Open the new Remote View");return;}
    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/list") == 0) { handle_api_list(fd, query); return; }
    if (strcmp(method, "GET") == 0 && (strcmp(path, "/api/log") == 0 || strcmp(path, "/api/usb.log") == 0)) {
        if (strcmp(path, "/api/usb.log") == 0)
            handle_api_log(fd, "file=usb");
        else
            handle_api_log(fd, query);
        return;
    }
    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/stat") == 0) {
        char req[TS_MAX_PATH]={0}, fs[TS_MAX_PATH]={0}; query_get(query, "path", req, sizeof(req));
        if (!req[0] || !safe_path(req, fs, sizeof(fs))) { send_json_error(fd,400,"bad path"); return; }
        struct stat st; if (stat(fs,&st)!=0) { send_simple(fd,200,"OK","application/json","{\"ok\":true,\"exists\":false}"); return; }
        char b[256]; snprintf(b,sizeof(b),"{\"ok\":true,\"exists\":true,\"size\":%llu,\"dir\":%s}",(unsigned long long)st.st_size,S_ISDIR(st.st_mode)?"true":"false");
        send_simple(fd,200,"OK","application/json",b); return;
    }
    if ((strcmp(method, "POST") == 0) && strcmp(path, "/api/mkdir") == 0) { handle_api_mkdir(fd, query); return; }
    if ((strcmp(method, "POST") == 0) && strcmp(path, "/api/delete") == 0) { handle_api_delete(fd, query); return; }
    if ((strcmp(method, "POST") == 0) && strcmp(path, "/api/rename") == 0) { handle_api_rename(fd, query); return; }
    if ((strcmp(method, "POST") == 0) && strcmp(path, "/api/move") == 0) { handle_api_move(fd, query); return; }
    if ((strcmp(method, "POST") == 0) && strcmp(path, "/api/create") == 0) { handle_api_create(s, fd, query, guest_request); return; }
    if ((strcmp(method, "POST") == 0) && strcmp(path, "/api/input") == 0) { handle_input(s, fd, query); return; }
    if ((strcmp(method, "POST") == 0) && strcmp(path, "/api/touch") == 0) {
        char xs[16]={0}, ys[16]={0}; query_get(query, "x", xs, sizeof(xs)); query_get(query, "y", ys, sizeof(ys));
        int x = atoi(xs), y = atoi(ys);
        if (x < 0) x = 0; if (x >= 1280) x = 1279; if (y < 0) y = 0; if (y >= 720) y = 719;
        char client[33]={0};
        if(!remote_client_id(query,client)){send_json_error(fd,400,"Invalid or expired remote session; reload page");return;}
        if(!xs[0] || !ys[0] || !remote_queue_input(s,client,0,x,y,true)){send_json_error(fd,409,"Remote inactive, paused or queue full");return;}
        send_simple(fd, 200, "OK", "application/json", "{\"ok\":true}");
        return;
    }
    if (strncmp(path, "/dl/", 4) == 0 && (strcmp(method, "GET") == 0 || strcmp(method, "HEAD") == 0)) {
        /* path above has the query stripped; handle_dl and handle_ul parse their
         * own options (?offset=, ?total=, ?x=) from the URL, so hand them a copy
         * that still has it. Without this every upload chunk was written at
         * offset 0 and sized to the chunk length, corrupting the file. */
        char with_q[2048];
        snprintf(with_q, sizeof(with_q), "%s%s%s", path, query[0] ? "?" : "", query);
        handle_dl(s, fd, with_q, buf, strcmp(method, "HEAD") == 0);
        return;
    }
    if (strncmp(path, "/ul/", 4) == 0 && strcmp(method, "PUT") == 0) {
        char with_q[2048];
        snprintf(with_q, sizeof(with_q), "%s%s%s", path, query[0] ? "?" : "", query);
        handle_ul(s, fd, with_q, buf, hdr_len, body, guest_request);
        return;
    }
    if (strcmp(path, "/api/status") == 0 || strcmp(path, "/api/info") == 0) {
        uint64_t free_bytes = 0;
        struct statvfs vfs;
        if (statvfs("sdmc:/", &vfs) == 0) {
            free_bytes = (uint64_t)vfs.f_bavail * (uint64_t)vfs.f_frsize;
        }
        char b[384];
#ifndef APP_VERSION
#define APP_VERSION "dev"
#endif
        snprintf(b, sizeof(b),
                 "{\"ok\":true,\"running\":true,\"auth\":%s,\"port\":%u,\"bytes_total\":%llu,\"bps\":%llu,\"active\":%d,\"free\":%llu,\"name\":\"All NRO Store\",\"version\":\"" APP_VERSION "\"}",
                 s->guest ? "false" : "true", (unsigned)s->port,
                 (unsigned long long)g_ts_bytes_total,
                 (unsigned long long)g_ts_bps,
                 s->active_transfers,
                 (unsigned long long)free_bytes);
        send_simple(fd, 200, "OK", "application/json", b); return;
    }
    if (strcmp(path, "/api/jobs") == 0) {
        send_simple(fd, 200, "OK", "application/json", "{\"ok\":true,\"jobs\":[]}"); return;
    }
    if (strcmp(path, "/api/cancel") == 0) {
        send_simple(fd, 200, "OK", "application/json", "{\"ok\":true}"); return;
    }
    if (strcmp(path, "/api/copy") == 0) {
        send_simple(fd, 200, "OK", "application/json", "{\"ok\":false,\"error\":\"copy not supported yet\"}"); return;
    }

    send_json_error(fd, 404, "no such endpoint");
}

typedef struct {
    TransferServer* s;
    int fd;
    int slot;
} ConnArg;

static void handle_client(TransferServer* s, int fd) {
    char buf[TS_MAX_HDR];
    size_t hdr_len = 0;
    char* body = NULL;
    if (recv_headers(fd, buf, sizeof(buf), &hdr_len, &body) != 0) return;
    /* Read-only telemetry never acquires the exclusive SD writer or wakes Remote View. */
    if(!strncmp(buf,"GET /api/internet-progress HTTP/",32)){
        dispatch_request(s,fd,buf,hdr_len,body);return;
    }
    /* Browser preconnects without headers do not own the SD card. */
    mutexLock(&s->lock);
    bool paused = s->store_paused || s->internet_active;
    if (!paused) s->active_transfers++;
    mutexUnlock(&s->lock);
    if (paused) {
        send_json_error(fd, 503, "Store busy, retry shortly");
        return;
    }
    bool file_request=!strncmp(buf,"GET /dl/",8)||!strncmp(buf,"PUT /ul/",8)||!strncmp(buf,"POST /api/create?",17)||!strncmp(buf,"POST /api/internet-download?",28)||!strncmp(buf,"POST /api/torbox/download?",26);
    if(file_request){s->remote_file_requests++;s->remote_quiet_until=armGetSystemTick()+armNsToTicks(REMOTE_QUIET_NS);}
    dispatch_request(s, fd, buf, hdr_len, body);
    if(file_request){s->remote_quiet_until=armGetSystemTick()+armNsToTicks(REMOTE_QUIET_NS);s->remote_file_requests--;}
    mutexLock(&s->lock);
    s->active_transfers--;
    mutexUnlock(&s->lock);
}

static void conn_worker(void* arg) {
    ConnArg* a = (ConnArg*)arg;
    TransferServer* s = a->s;
    int fd = a->fd;
    int slot = a->slot;
    free(a);
    handle_client(s, fd);
    mutexLock(&s->lock);
    s->conn_fd[slot] = -1;
    close(fd);
    s->conn_busy[slot] = 0;
    mutexUnlock(&s->lock);
}

static bool private_ipv4(uint32_t net_addr) {
    uint32_t ip = ntohl(net_addr);
    return (ip>>24)==10 || (ip>>20)==0xac1 || (ip>>16)==0xc0a8;
}

static bool trusted_lan_peer(uint32_t peer, uint32_t local, uint32_t mask) {
    uint32_t inverse = ~ntohl(mask);
    return mask && (inverse & (inverse+1u))==0 &&
           private_ipv4(local) && private_ipv4(peer) && !((peer ^ local) & mask);
}

static void server_thread(void* arg) {
    TransferServer* s = (TransferServer*)arg;
    while (s->running) {
        fd_set read_set;
        FD_ZERO(&read_set);
        FD_SET(s->listen_fd, &read_set);
        struct timeval wait = { .tv_sec = 0, .tv_usec = 200000 };
        if (select(s->listen_fd + 1, &read_set, NULL, NULL, &wait) <= 0) continue;
        if (!s->running) break;
        struct sockaddr_in addr;
        socklen_t alen = sizeof(addr);
        int cfd = accept(s->listen_fd, (struct sockaddr*)&addr, &alen);
        if (cfd < 0) {
            if (!s->running) break;
            svcSleepThread(10000000ULL);
            continue;
        }
        {
            uint32_t ip = addr.sin_addr.s_addr;
            if (!private_ipv4(ip) || (s->guest && !trusted_lan_peer(ip, s->lan_addr, s->lan_mask))) {
                close(cfd); continue;
            }
        }
        struct timeval tv; tv.tv_sec = 10; tv.tv_usec = 0;
        setsockopt(cfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(cfd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
        int one = 1; setsockopt(cfd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
        int sb = 1024 * 1024;
        setsockopt(cfd, SOL_SOCKET, SO_SNDBUF, &sb, sizeof(sb));
        setsockopt(cfd, SOL_SOCKET, SO_RCVBUF, &sb, sizeof(sb));

        /* Give the connection its own thread so parallel chunked transfers
         * actually run at the same time instead of being handled one by one. */
        int slot = -1;
        for (int i = 0; i < TS_MAX_CONN; i++) {
            if (s->conn_busy[i]) continue;
            if (s->conn_started[i]) {
                threadWaitForExit(&s->conn_threads[i]);
                threadClose(&s->conn_threads[i]);
                s->conn_started[i] = 0;
            }
            slot = i;
            break;
        }
        if (slot < 0) {
            /* too many simultaneous connections: answer instead of dropping the
             * connection, so the browser can retry instead of "Failed to fetch" */
            send_json_error(cfd, 503, "busy");
            close(cfd);
            continue;
        }

        ConnArg* a = (ConnArg*)malloc(sizeof(*a));
        if (!a) { send_json_error(cfd, 503, "busy"); close(cfd); continue; }
        a->s = s; a->fd = cfd; a->slot = slot;
        s->conn_fd[slot] = cfd;
        s->conn_busy[slot] = 1;
        Result rc = threadCreate(&s->conn_threads[slot], conn_worker, a, NULL, 0x10000, 0x2B, -2);
        if (R_FAILED(rc)) {
            s->conn_fd[slot] = -1;
            s->conn_busy[slot] = 0;
            free(a);
            send_json_error(cfd,503,"Connection worker unavailable; retry shortly");
            close(cfd);
            continue;
        }
        s->conn_started[slot] = 1;
        rc = threadStart(&s->conn_threads[slot]);
        if (R_FAILED(rc)) {
            threadClose(&s->conn_threads[slot]);
            s->conn_started[slot] = 0;
            s->conn_fd[slot] = -1;
            s->conn_busy[slot] = 0;
            free(a);
            close(cfd);
        }
    }
}

int transfer_server_start(TransferServer** out, uint16_t port, bool guest, char* err, size_t err_size) {
    if (!out) return -1;
    *out = NULL;
    TransferServer* s = (TransferServer*)calloc(1, sizeof(TransferServer));
    if (!s) { set_err(err, err_size, "oom"); return -1; }
    mutexInit(&s->lock);
    mutexInit(&s->frame_lock);
    mutexInit(&s->input_lock);
    mutexInit(&s->jobs_lock);
    mutexInit(&s->ul_lock);
    ts_lock_init();
    for (int i = 0; i < TS_MAX_CONN; i++) { s->conn_fd[i] = -1; s->conn_busy[i] = 0; s->conn_started[i] = 0; }
    s->guest = guest;
    s->port = port ? port : 8181;
    if (!guest) random_hex(s->pair_code, 8);
    random_hex(s->session_token, 16);
    if (guest) {
        uint32_t gateway=0, dns1=0, dns2=0;
        if (R_FAILED(nifmGetCurrentIpConfigInfo(&s->lan_addr, &s->lan_mask, &gateway, &dns1, &dns2)) ||
            !trusted_lan_peer(s->lan_addr, s->lan_addr, s->lan_mask)) {
            set_err(err, err_size, "Open LAN requires a private IPv4 address and subnet");
            free(s); return -1;
        }
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { set_err(err, err_size, "socket failed (errno %d)", errno); free(s); return -1; }
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = guest ? s->lan_addr : htonl(INADDR_ANY);
    addr.sin_port = htons(s->port);
    if (bind(fd, (struct sockaddr*)&addr, sizeof(addr)) != 0) {
        set_err(err, err_size, "bind :%u failed (errno %d)", (unsigned)s->port, errno);
        close(fd); free(s); return -1;
    }
    if (listen(fd, 32) != 0) { set_err(err, err_size, "listen failed (errno %d)", errno); close(fd); free(s); return -1; }

    s->listen_fd = fd;
    s->running = true;
    s->listening = true;
    /* best-effort IP display */
    /* nifmGetCurrentIpAddress gives IP on some setups; leave as 0.0.0.0 if unavailable */
    if (!inet_ntop(AF_INET, &addr.sin_addr, s->bind_ip, sizeof(s->bind_ip)))
        snprintf(s->bind_ip, sizeof(s->bind_ip), "0.0.0.0");

    Result rc = threadCreate(&s->thread, server_thread, s, NULL, 0x10000, 0x2B, -2);
    if (R_FAILED(rc)) {
        set_err(err, err_size, "threadCreate failed");
        close(fd); free(s->frame); free(s); return -1;
    }
    rc = threadStart(&s->thread);
    if (R_FAILED(rc)) {
        set_err(err, err_size, "threadStart failed");
        threadClose(&s->thread); close(fd); free(s->frame); free(s); return -1;
    }
    s->thread_started = true;
    *out = s;
    return 0;
}

void transfer_server_stop(TransferServer* s) {
    if (!s) return;
    s->running = false;
    s->listening = false;
    if (s->listen_fd >= 0) shutdown(s->listen_fd, SHUT_RDWR);
    if (s->thread_started) { threadWaitForExit(&s->thread); threadClose(&s->thread); s->thread_started = false; }
    if (s->listen_fd >= 0) { close(s->listen_fd); s->listen_fd = -1; }
    /* stop any connection workers still running */
    mutexLock(&s->lock);
    for (int i = 0; i < TS_MAX_CONN; i++) {
        if (s->conn_fd[i] >= 0) { shutdown(s->conn_fd[i], SHUT_RDWR); }
    }
    mutexUnlock(&s->lock);
    for (int i = 0; i < TS_MAX_CONN; i++) {
        if (s->conn_started[i]) {
            threadWaitForExit(&s->conn_threads[i]);
            threadClose(&s->conn_threads[i]);
            s->conn_started[i] = 0;
            s->conn_busy[i] = 0;
        }
    }
    ul_close_all(s);
    mutexLock(&s->frame_lock);
    free(s->frame); s->frame = NULL; s->frame_valid = false;
    mutexUnlock(&s->frame_lock);
    free(s);
}


bool transfer_server_remote_wanted(TransferServer* s) {
    return s && armGetSystemTick()<s->remote_wanted_until && !remote_busy(s);
}
bool transfer_server_visual_wanted(TransferServer*s){return transfer_server_remote_wanted(s)&&s->remote_visual;}
void transfer_server_visual_capture(TransferServer*s,const uint32_t*rgba,unsigned stride,unsigned fps10,unsigned frame_us,unsigned boot_ms){
    if(!rgba||stride<REMOTE_WIDTH||!transfer_server_visual_wanted(s))return;
    mutexLock(&s->frame_lock);
    if(transfer_server_visual_wanted(s)&&!s->frame_sending){
        if(!s->frame)s->frame=malloc(REMOTE_RGB_SIZE);
        if(s->frame){
            for(unsigned y=0;y<REMOTE_HEIGHT;y++)for(unsigned x=0;x<REMOTE_WIDTH;x++){uint32_t c=rgba[y*stride+x];unsigned j=(y*REMOTE_WIDTH+x)*3;s->frame[j]=c;s->frame[j+1]=c>>8;s->frame[j+2]=c>>16;}
            s->qa_fps10=fps10;s->qa_frame_us=frame_us;s->qa_boot_ms=boot_ms;
            if(!++s->frame_id)++s->frame_id;s->frame_valid=true;
        }
    }
    mutexUnlock(&s->frame_lock);
}
bool transfer_server_remote_needs_frame(TransferServer* s) {
    if(!s || !s->remote_wanted_until)return false;
    mutexLock(&s->frame_lock);
    if(armGetSystemTick()>=s->remote_wanted_until)remote_clear_locked(s);
    if(remote_busy(s))s->frame_valid=false;
    bool need=transfer_server_remote_wanted(s)&&!s->frame_valid;
    mutexUnlock(&s->frame_lock);return need;
}
void transfer_server_capture_frame(TransferServer* s,const unsigned int* pixels,unsigned int stride_pixels) {
    if(!pixels || stride_pixels<UI_WIDTH || !transfer_server_remote_wanted(s)||s->remote_visual)return;
    mutexLock(&s->frame_lock);
    if(!transfer_server_remote_wanted(s)){mutexUnlock(&s->frame_lock);return;}
    if(!s->frame)s->frame=malloc(REMOTE_RGB_SIZE);
    if(s->frame){
        remote_downsample(s->frame,pixels,stride_pixels);
        uint32_t hash=(uint32_t)crc32(0,s->frame,REMOTE_RGB_SIZE);
        if(!s->frame_valid||hash!=s->frame_hash){s->frame_id++;if(!s->frame_id)s->frame_id++;s->frame_hash=hash;}
        s->frame_valid=true;
    }
    mutexUnlock(&s->frame_lock);
}

/* Monotonic payload count, independent of status polling and remote frames. */
uint64_t transfer_server_payload_total(TransferServer*s){
    if(!s)return 0;
    mutexLock(&g_ts_lock);uint64_t total=g_ts_bytes_total;mutexUnlock(&g_ts_lock);
    return total;
}

void transfer_server_get_status(TransferServer* s, TransferServerStatus* out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    if (!s) return;
    out->running = s->running;
    out->listening = s->listening;
    out->port = s->port;
    snprintf(out->bind_ip, sizeof(out->bind_ip), "%s", s->bind_ip);
    snprintf(out->pair_code, sizeof(out->pair_code), "%s", s->pair_code);
    snprintf(out->last_error, sizeof(out->last_error), "%s", s->last_error);
    out->bytes_sent = s->bytes_sent;
    out->bytes_recv = s->bytes_recv;
    out->active_transfers = s->active_transfers;

    /* sample speed history (1 sample per second). Also decay the global speed
     * to 0 when no bytes arrived for a full second, otherwise the last measured
     * speed stays frozen after a transfer completes. */
    u64 now = armGetSystemTick();
    u64 freq = armGetSystemTickFreq();
    ts_lock_init();
    mutexLock(&g_ts_lock);
    if (g_ts_last_tick && freq > 0) {
        u64 dt = now - g_ts_last_tick;
        if (dt >= freq) {
            g_ts_bps = (g_ts_bytes_window * freq) / dt;
            g_ts_down_bps = (g_ts_down_window * freq) / dt;
            g_ts_up_bps = (g_ts_up_window * freq) / dt;
            g_ts_bytes_window = 0;
            g_ts_down_window = 0;
            g_ts_up_window = 0;
            g_ts_last_tick = now;
        }
    } else if (!g_ts_last_tick) {
        g_ts_last_tick = now;
    }
    out->bytes_recv=g_ts_recv_total;out->bytes_sent=g_ts_sent_total;
    uint64_t cur_bps = g_ts_bps;
    uint64_t cur_down_bps = g_ts_down_bps;
    uint64_t cur_up_bps = g_ts_up_bps;
    mutexUnlock(&g_ts_lock);

    out->speed_bps = cur_bps;

    if (!s->hist_last_tick) s->hist_last_tick = now;
    if (now - s->hist_last_tick >= freq && freq > 0) {
        /* push sample (KB/s). Use decayed values so the graph returns to 0. */
        unsigned int down = (unsigned int)(cur_down_bps / 1000ULL);
        unsigned int up = (unsigned int)(cur_up_bps / 1000ULL);
        if (s->hist_count < TS_HIST) {
            s->hist_down[s->hist_count] = down;
            s->hist_up[s->hist_count] = up;
            s->hist_count++;
        } else {
            memmove(&s->hist_down[0], &s->hist_down[1], (TS_HIST - 1) * sizeof(unsigned int));
            memmove(&s->hist_up[0], &s->hist_up[1], (TS_HIST - 1) * sizeof(unsigned int));
            s->hist_down[TS_HIST - 1] = down;
            s->hist_up[TS_HIST - 1] = up;
        }
        s->hist_last_tick = now;
    }

    out->hist_count = s->hist_count;
    for (int i = 0; i < TS_HIST; i++) {
        out->hist_down[i] = s->hist_down[i];
        out->hist_up[i] = s->hist_up[i];
    }
    mutexLock(&s->jobs_lock);
    /* Newest first, and transfers still running before finished history,
     * so the live progress the user cares about is the top row. */
    int out_n = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (int i = s->job_count - 1; i >= 0 && out_n < TS_MAX_JOBS; i--) {
            int want_active = (pass == 0);
            if ((s->jobs[i].active != 0) != want_active) continue;
            snprintf(out->jobs[out_n].name, sizeof(out->jobs[out_n].name), "%s", s->jobs[i].name);
            snprintf(out->jobs[out_n].path, sizeof(out->jobs[out_n].path), "%s", s->jobs[i].path);
            out->jobs[out_n].bytes_done = s->jobs[i].bytes_done;
            out->jobs[out_n].bytes_total = s->jobs[i].bytes_total;
            out->jobs[out_n].bps = s->jobs[i].bps;
            out->jobs[out_n].direction = s->jobs[i].direction;
            out->jobs[out_n].active = s->jobs[i].active;
            out->jobs[out_n].done = s->jobs[i].done;
            out->jobs[out_n].failed = s->jobs[i].failed;
            out_n++;
        }
    }
    out->job_count = out_n;
    mutexUnlock(&s->jobs_lock);
}

bool transfer_server_poll_input(TransferServer* s, uint64_t* buttons_down,
                                int* touch_x, int* touch_y, bool* touch_tap) {
    if (!s) return false;
    bool ok = false;
    mutexLock(&s->input_lock);
    if (!transfer_server_remote_wanted(s)) s->input_head=s->input_tail=0;
    if (s->input_head != s->input_tail) {
        InputEvent* e = &s->input[s->input_head];
        if (buttons_down) *buttons_down = e->buttons;
        if (touch_x) *touch_x = e->touch_x;
        if (touch_y) *touch_y = e->touch_y;
        if (touch_tap) *touch_tap = e->touch_tap;
        s->input_head = (s->input_head + 1) % 32;
        ok = true;
    }
    mutexUnlock(&s->input_lock);
    return ok;
}
