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
