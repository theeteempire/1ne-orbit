#include "torbox.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static const char*fake="unit-test-credential-not-real";
static int unauthorized;
int http_torbox_json(const char*path,const char*key,const char*form,char*out,size_t cap){
 assert(!strcmp(key,fake));if(unauthorized)return 401;
 const char*json=NULL;
 if(!strcmp(path,"/v1/api/user/me"))json="{\"success\":true,\"data\":{\"plan\":3}}";
 else if(strstr(path,"/createwebdownload")){assert(form&&strstr(form,"link=https%3A%2F%2Fexample.com%2Ffile.zip"));json="{\"success\":true,\"data\":{\"web_id\":55}}";}
 else if(strstr(path,"/createtorrent")){assert(form&&strstr(form,"name=\"magnet\"")&&strstr(form,"magnet:?xt=urn:btih:example"));json="{\"success\":true,\"data\":{\"torrent_id\":55}}";}
 else if(strstr(path,"/createusenetdownload")){assert(form&&strstr(form,"name=\"link\"")&&strstr(form,"https://example.com/a.nzb"));json="{\"success\":true,\"data\":{\"usenet_id\":55}}";}
 else if(strstr(path,"/control")){assert(form&&strstr(form,"operation")&&strstr(form,"delete"));json="{\"success\":true}";}
 else if(strstr(path,"/mylist")){assert(strstr(path,"offset=0"));json="{\"success\":true,\"data\":[{\"id\":55,\"name\":\"my file\",\"size\":8589934592,\"progress\":1,\"download_state\":\"completed\"}]}";}
 else if(strstr(path,"/myitem?id=55"))json="{\"success\":true,\"data\":{\"download_state\":\"completed\",\"files\":[{\"id\":0,\"name\":\"file.zip\",\"size\":8589934592}]}}";
 else if(strstr(path,"/requestdl")){assert(strstr(path,"_id=55&file_id=0&redirect=false")&&strstr(path,fake));json="{\"success\":true,\"data\":\"https://cdn.example.com/file.zip\"}";}
 assert(json);snprintf(out,cap,"%s",json);return 0;
}
int main(void){
 assert(torbox_key_valid(fake)&&!torbox_key_valid("bad key")&&!torbox_key_valid("bad\r\nheader"));
 assert(!torbox_verify(fake));uint64_t id;assert(!torbox_create(fake,"https://example.com/file.zip","", &id)&&id==55);
 assert(torbox_create(fake,"http://example.com/file.zip","",&id));
 TorBoxItem items[TORBOX_MAX_ITEMS];size_t n;assert(!torbox_list(fake,0,items,&n)&&n==1&&items[0].size==8589934592ull);
 TorBoxFile f[TORBOX_MAX_FILES];bool ready;assert(!torbox_files(fake,55,f,&n,&ready)&&ready&&n==1&&f[0].id==0&&f[0].size==8589934592ull);
 char url[1024];assert(!torbox_link(fake,55,0,url,sizeof url)&&!strcmp(url,"https://cdn.example.com/file.zip"));
 assert(!torbox_create_kind(fake,TB_TORRENT,"magnet:?xt=urn:btih:example","",&id)&&id==55);
 assert(!torbox_create_kind(fake,TB_USENET,"https://example.com/a.nzb","",&id)&&id==55);
 assert(torbox_create_kind(fake,TB_TORRENT,"magnet:?xt=bad\r\nheader","",&id));
 assert(!torbox_list_kind(fake,TB_TORRENT,0,items,&n)&&n==1);
 assert(!torbox_files_kind(fake,TB_USENET,55,f,&n,&ready)&&ready);
 assert(!torbox_link_kind(fake,TB_TORRENT,55,0,url,sizeof url));
 assert(!torbox_control(fake,TB_WEB,55,"delete")&&torbox_control(fake,TB_WEB,55,"pause"));
 unauthorized=1;assert(torbox_verify(fake)==401);puts("TorBox: verify, queue, list, files, link, 64-bit size, key rejection PASS");
}
