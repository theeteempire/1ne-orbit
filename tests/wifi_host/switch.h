#pragma once
#include <pthread.h>
#include <time.h>
#include <stdint.h>
typedef uint32_t u32;
typedef uint64_t u64;
typedef int Framebuffer,PlFontData,Thread,Result;
typedef pthread_mutex_t Mutex;
#define mutexInit(m) pthread_mutex_init(m,NULL)
#define mutexLock pthread_mutex_lock
#define mutexUnlock pthread_mutex_unlock
#define armGetSystemTickFreq() 1000000000ULL
#define armNsToTicks(n) (n)
static inline u64 armGetSystemTick(void){
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC,&t);
    return t.tv_sec*1000000000ULL+t.tv_nsec;
}
#define R_FAILED(rc) ((rc)!=0)
#define threadCreate(...) (-1)
#define threadStart(...) (-1)
#define threadClose(...) ((void)0)
#define threadWaitForExit(...) ((void)0)
#define svcSleepThread(...) ((void)0)
#define randomGet(p,n) memset(p,1,n)
enum { HidNpadButton_A,HidNpadButton_B,HidNpadButton_Down,HidNpadButton_L,HidNpadButton_Left,HidNpadButton_Minus,HidNpadButton_Plus,HidNpadButton_R,HidNpadButton_Right,HidNpadButton_Up,HidNpadButton_X,HidNpadButton_Y,HidNpadButton_ZL,HidNpadButton_ZR };
static inline Result nifmGetCurrentIpConfigInfo(u32 *a,u32 *m,u32 *g,u32 *d1,u32 *d2) {
    (void)a; (void)m; (void)g; (void)d1; (void)d2; return -1;
}
