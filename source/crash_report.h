#pragma once
#include <stdio.h>
#include <time.h>
#include <stdbool.h>
typedef enum { REPORT_ENGINE_HANDOFF=1, REPORT_NRO_HANDOFF=2 } LocalReportKind;
static inline const char* report_kind(LocalReportKind k){
 return k==REPORT_ENGINE_HANDOFF?"engine_handoff":k==REPORT_NRO_HANDOFF?"nro_handoff":"unknown";
}
/* By construction the report cannot contain credentials, paths or URL data. */
static inline bool report_write(FILE*f,LocalReportKind kind,int rc,time_t now){
 if(!f)return false;
 return fprintf(f,"version=6.2.0-beta.11\nbase=a578cf5d47\nphase=%s\nrc=%d\ntime=%lld\n",report_kind(kind),rc,(long long)now)>0;
}
