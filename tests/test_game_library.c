#define _POSIX_C_SOURCE 200809L
#include "game_library.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static void file(const char *p){FILE*f=fopen(p,"wb");assert(f);fputs("fixture",f);fclose(f);}
static void le32_put(unsigned char*p,unsigned v){for(int i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8));}
static void le64_put(unsigned char*p,uint64_t v){for(int i=0;i<8;i++)p[i]=(unsigned char)(v>>(i*8));}
static void bytes(const char*p,const void*data,size_t n){FILE*f=fopen(p,"wb");assert(f&&fwrite(data,1,n,f)==n&&!fclose(f));}
static void metadata_fixtures(void){
 unsigned char nup[400]={0};memcpy(nup,"NUP\1",4);le64_put(nup+8,128);le64_put(nup+16,112);le32_put(nup+72,1);
 memcpy(nup+128,"TOC\1",4);le64_put(nup+176,0x0400000000000001ull);le64_put(nup+208,256);le32_put(nup+216,39);
 /* NPDM 0, icon 2, title 4. Split across a metadata record and its image. */
 le32_put(nup+256,0);le32_put(nup+260,4);memcpy(nup+264,"META",4);
 le32_put(nup+268,2);le32_put(nup+272,8);memcpy(nup+276,"\xff\xd8TEST!!",8);
 le32_put(nup+284,4);le32_put(nup+288,3);memcpy(nup+292,"NUP",3);
 assert(!mkdir("Metadata.nup",0700));bytes("Metadata.nup/00",nup,279);bytes("Metadata.nup/01",nup+279,sizeof nup-279);
 unsigned char nro[128+64+0x4000]={0};memcpy(nro+16,"NRO0",4);le32_put(nro+24,128);memcpy(nro+128,"ASET",4);
 le64_put(nro+136,56);le64_put(nro+144,8);memcpy(nro+184,"\xff\xd8NRO!!!",8);
 le64_put(nro+152,64);le64_put(nro+160,0x4000);memcpy(nro+192,"Original name",13);memcpy(nro+192+0x200,"Original author",15);memcpy(nro+192+0x3060,"1.2.3",5);
 bytes("Asset.nro",nro,sizeof nro);
}
int main(void){
 {char clean[256];int role;uint64_t id;
 games_clean_title("Game 2 [MULTI8] [NSW] [REPACK] [EUR] [v65536].nsp",clean,sizeof clean,&role,&id);
 assert(!strcmp(clean,"Game 2")&&role==GAME_BASE);
 }

 char d[]="/tmp/orbit-games-XXXXXX";assert(mkdtemp(d)&&!chdir(d));
 file("Homebrew.nro");file("Homebrew.jpg");file("Other.nsp");file("readme.txt");
 assert(!mkdir("Split.nup",0700)&&!mkdir("Nested",0700));file("Nested/Local.xci");
 assert(!symlink("Homebrew.nro","Alias.nro"));
 GameLibrary*l=calloc(1,sizeof *l);assert(l&&games_scan(l,d)==0&&l->count==4);
 assert(!strcmp(l->entries[0].title,"Homebrew")&&l->entries[0].type==1&&strstr(l->entries[0].cover,"Homebrew.jpg"));
 metadata_fixtures();
 GameEntry one;assert(games_read_nro("Asset.nro",&one));assert(!strcmp(one.title,"Original name")&&!strcmp(one.author,"Original author")&&!strcmp(one.version,"1.2.3"));
 assert(!games_read_nro("Homebrew.nro",&one)&&!games_read_nro("Alias.nro",&one)&&!games_read_nro("Split.nup",&one));
 assert(games_scan(l,d)==0&&l->count==6);unsigned found=0;
 for(size_t i=0;i<l->count;i++){GameEntry*g=&l->entries[i];if(!strcmp(g->title,"NUP")||!strcmp(g->title,"Original name")){size_t n=0;unsigned char*art=games_embedded_art(g,&n);assert(art&&n==8&&art[0]==255&&art[1]==216);free(art);found++;}}
 assert(found==2);
 char title[256];int role;uint64_t id;
 games_clean_title("[01007EF00011E000] Mega Game 2 [USA] [v0].nsp",title,sizeof title,&role,&id);
 assert(!strcmp(title,"Mega Game 2")&&role==GAME_BASE&&id==0x01007EF00011E000ull);
 games_clean_title("Mega_Game 2 [01007EF00011E800][UPD][v65536].nsp",title,sizeof title,&role,&id);
 assert(!strcmp(title,"Mega Game 2")&&role==GAME_UPDATE&&id==0x01007EF00011E800ull);
 assert(games_same_title("Mega Game 2: World","Mega.Game 2 World")&&!games_same_title("Mega Game 2","Mega Game 3"));
 file("Mega Game 2 [01007EF00011E000][v0].nsp");
 file("Noisy unrelated title [01007EF00011E800][v65536].nsp");
 file("Addon name different [01007EF00011F001].nsp");
 file("Mega Game 3 [DLC].nsp");
 assert(!games_scan(l,d)&&l->count==8);
 bool attached=false,orphan=false;
 for(size_t i=0;i<l->count;i++){
  GameEntry*g=&l->entries[i];if(!strcmp(g->title,"Mega Game 2")){assert(g->addon_count==2&&strstr(g->update,"Noisy unrelated title")&&strstr(g->dlc[0],"Addon name different")&&games_platform(g)==1);attached=true;}
  if(!strcmp(g->title,"Mega Game 3")){assert(g->role==GAME_DLC);orphan=true;}
 }
 assert(attached&&orphan);
GameEntry sw1={.type=2,.title_id=0x0100000000000001ull},sw2={.type=2,.title_id=0x0400000000000001ull},unknown={.type=3};assert(games_platform(&sw1)==1&&games_platform(&sw2)==2&&games_platform(&unknown)==0);assert(!games_path_valid("../bad"));free(l);puts("Games: scan, cover, split folder and symlink protection PASS");return 0;
}
