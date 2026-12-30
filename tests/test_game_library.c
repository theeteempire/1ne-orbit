#define _POSIX_C_SOURCE 200809L
#include "game_library.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static void file(const char *p){FILE*f=fopen(p,"wb");assert(f);fputs("fixture",f);fclose(f);}
int main(void){
 char d[]="/tmp/orbit-games-XXXXXX";assert(mkdtemp(d)&&!chdir(d));
 file("Homebrew.nro");file("Homebrew.jpg");file("Other.nsp");file("readme.txt");
 assert(!mkdir("Split.nup",0700)&&!mkdir("Nested",0700));file("Nested/Local.xci");
 assert(!symlink("Homebrew.nro","Alias.nro"));
 GameLibrary*l=calloc(1,sizeof *l);assert(l&&games_scan(l,d)==0&&l->count==4);
 assert(!strcmp(l->entries[0].title,"Homebrew")&&l->entries[0].type==1&&strstr(l->entries[0].cover,"Homebrew.jpg"));
 assert(!games_path_valid("../bad"));free(l);puts("Games: scan, cover, split folder and symlink protection PASS");return 0;
}
