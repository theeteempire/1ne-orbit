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
 unsigned char nro[1100]={0};memcpy(nro+16,"NRO0",4);le32_put(nro+24,128);memcpy(nro+128,"ASET",4);
 le64_put(nro+136,56);le64_put(nro+144,8);memcpy(nro+184,"\xff\xd8NRO!!!",8);
 le64_put(nro+152,64);le64_put(nro+160,768);memcpy(nro+192,"Original name",13);
 bytes("Asset.nro",nro,sizeof nro);
}
int main(void){
 char d[]="/tmp/orbit-games-XXXXXX";assert(mkdtemp(d)&&!chdir(d));
 file("Homebrew.nro");file("Homebrew.jpg");file("Other.nsp");file("readme.txt");
 assert(!mkdir("Split.nup",0700)&&!mkdir("Nested",0700));file("Nested/Local.xci");
 assert(!symlink("Homebrew.nro","Alias.nro"));
 GameLibrary*l=calloc(1,sizeof *l);assert(l&&games_scan(l,d)==0&&l->count==4);
 assert(!strcmp(l->entries[0].title,"Homebrew")&&l->entries[0].type==1&&strstr(l->entries[0].cover,"Homebrew.jpg"));
 metadata_fixtures();assert(games_scan(l,d)==0&&l->count==6);unsigned found=0;
 for(size_t i=0;i<l->count;i++){GameEntry*g=&l->entries[i];if(!strcmp(g->title,"NUP")||!strcmp(g->title,"Original name")){size_t n=0;unsigned char*art=games_embedded_art(g,&n);assert(art&&n==8&&art[0]==255&&art[1]==216);free(art);found++;}}
 assert(found==2);GameEntry sw1={.type=2,.title_id=0x0100000000000001ull},sw2={.type=2,.title_id=0x0400000000000001ull},unknown={.type=3};assert(games_platform(&sw1)==1&&games_platform(&sw2)==2&&games_platform(&unknown)==0);assert(!games_path_valid("../bad"));free(l);puts("Games: scan, cover, split folder and symlink protection PASS");return 0;
}
