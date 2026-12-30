#pragma once
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#define TORBOX_KEY_CAP 129
#define TORBOX_MAX_ITEMS 24
#define TORBOX_MAX_FILES 128
typedef struct {uint64_t id,size;char name[192],state[64];double progress;} TorBoxItem;
typedef struct {uint64_t id,size;char name[256];} TorBoxFile;
bool torbox_key_valid(const char*k);
int torbox_verify(const char*k);
int torbox_create(const char*k,const char*url,const char*password,uint64_t*id);
int torbox_list(const char*k,unsigned offset,TorBoxItem*items,size_t*count);
int torbox_files(const char*k,uint64_t id,TorBoxFile*files,size_t*count,bool*ready);
int torbox_link(const char*k,uint64_t id,uint64_t file,char*url,size_t cap);

#define TORBOX_BOUNDARY "OrbitTorBox-4a56e6df39"
typedef enum {TB_WEB=0,TB_TORRENT=1,TB_USENET=2} TorBoxKind;
int torbox_create_kind(const char*k,TorBoxKind kind,const char*url,const char*password,uint64_t*id);
int torbox_list_kind(const char*k,TorBoxKind kind,unsigned offset,TorBoxItem*items,size_t*count);
int torbox_files_kind(const char*k,TorBoxKind kind,uint64_t id,TorBoxFile*files,size_t*count,bool*ready);
int torbox_link_kind(const char*k,TorBoxKind kind,uint64_t id,uint64_t file,char*url,size_t cap);
int torbox_control(const char*k,TorBoxKind kind,uint64_t id,const char*op);
