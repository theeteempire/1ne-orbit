#pragma once
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#define GAME_MAX 256
#define GAME_PATH 512
#define GAME_ART_MAX (4u*1024u*1024u)
enum { GAME_BASE=0, GAME_UPDATE=1, GAME_DLC=2 };
typedef struct {
 char title[256], path[GAME_PATH], cover[GAME_PATH], version[32], author[128];
 int type, role;
 char update[GAME_PATH], dlc[4][GAME_PATH];
 unsigned addon_count;
 uint64_t title_id, base_id, art_offset;
 uint32_t art_size;
} GameEntry;
typedef struct { GameEntry entries[GAME_MAX]; size_t count; bool truncated; } GameLibrary;
bool games_path_valid(const char *path);
int games_scan(GameLibrary *lib,const char *folder);
/* Caller owns the returned bytes. Only bounded image data is loaded. */
unsigned char *games_embedded_art(const GameEntry *entry,size_t *size);

/* Normalize noisy filenames for artwork and conservative add-on grouping. */
bool games_same_title(const char *a,const char *b);
void games_clean_title(const char *filename,char *out,size_t cap,int *role,uint64_t *id);
/* A known title ID determines platform. Unknown containers are never guessed. */
int games_platform(const GameEntry* entry);

/* Valid regular NRO only; no executable code is loaded. */
bool games_read_nro(const char *path, GameEntry *entry);
