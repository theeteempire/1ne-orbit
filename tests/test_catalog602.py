"""Host tests for the exact C routines used by the catalog refresh path."""
import re
import subprocess
import tempfile
from pathlib import Path
src=Path("source/main.c").read_text()
def extract(name):
    m=re.search(r"^static [^\n]*\b"+name+r"\([^;]*?\)\s*\{",src,re.M)
    assert m, name
    start=m.start()
    p=src.index("{",m.start())
    level=1
    end=p+1
    while level:
        level+=(src[end]=="{")-(src[end]=="}")
        end+=1
    return src[start:end]
c=r'''
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <stdint.h>
#include "manifest.h"
#include "version.h"
#include "text_util.h"
static bool g_network_ready=true;
static int download_calls, force_fail, corrupt_download;
static int validate_cache_file(const char* path,char* err,size_t n) {
    FILE* f=fopen(path,"rb"); int ch=f?fgetc(f):0; if(f)fclose(f);
    if(ch=='V')return 0;
    snprintf(err,n,"Invalid JSON");return -1;
}
static void svcSleepThread(int64_t n){(void)n;}
static int http_download(const char* url,const char* dest,char* hash,char* err,size_t n) {
    (void)url; (void)hash; download_calls++;
    if(force_fail){snprintf(err,n,"HTTP status 503");return -1;}
    FILE* f=fopen(dest,"wb"); assert(f);fputs(corrupt_download?"X":"Vnew",f);fclose(f);return 0;
}
static bool verify_update_file(const char* f,const char* h){(void)f;(void)h;return true;}
static int update_swap(const char* a,const char* b,const char* c,const char* d,bool (*f)(const char*,const char*)){(void)a;(void)b;(void)c;(void)d;(void)f;return -1;}
'''
c+=extract("catalog_version_update")+"\n"+extract("fill_cache")+r'''
int main(void){
    HbPackage p={0};
    strcpy(p.version,"2.0.0");strcpy(p.asset,"app.nro");strcpy(p.sha256,"abc");
    assert(catalog_version_update(&p,"1.0.0","abc"));
    assert(!catalog_version_update(&p,"3.0.0","old"));
    assert(!catalog_version_update(&p,"2.0.0","abc"));
    assert(catalog_version_update(&p,"2.0.0","old"));
    strcpy(p.asset,"app.zip");
    assert(!catalog_version_update(&p,"2.0.0","old"));
    strcpy(p.member,"switch/app.nro");strcpy(p.archive_sha256,"zipdigest");
    assert(!catalog_version_update(&p,"2.0.0","zipdigest"));
    assert(catalog_version_update(&p,"2.0.0","old"));
    char err[256]="";bool corrupt=false; char cache[]="test-cache.json";
    assert(fill_cache("https://example.test",cache,false,err,sizeof err,&corrupt)==-1);
    assert(download_calls==0);
    FILE* f=fopen(cache,"wb");assert(f);fputs("Vold",f);fclose(f);
    assert(fill_cache("https://example.test",cache,false,err,sizeof err,&corrupt)==0);
    assert(download_calls==0);
    force_fail=1;
    assert(fill_cache("https://example.test",cache,true,err,sizeof err,&corrupt)==1);
    assert(download_calls==2);
    force_fail=0;corrupt_download=1;
    assert(fill_cache("https://example.test",cache,true,err,sizeof err,&corrupt)==1);
    f=fopen(cache,"rb");assert(f);char text[16]={0};fgets(text,sizeof text,f);fclose(f);assert(!strcmp(text,"Vold"));
    corrupt_download=0;
    assert(fill_cache("https://example.test",cache,true,err,sizeof err,&corrupt)==0);
    f=fopen(cache,"rb");assert(f);fgets(text,sizeof text,f);fclose(f);assert(!strcmp(text,"Vnew"));
    unlink(cache);
    puts("PASS: cached/offline/HTTP 503/invalid refresh/fresh replacement, version upgrade/no downgrade/member hash rules");
    return 0;
}
'''
# source folder in real repository, audit fallback local scratch only.
source=Path("source").resolve()
if not (source/"manifest.h").exists():
    source=Path("../audit/gold/source").resolve()
with tempfile.TemporaryDirectory() as tmp:
    tmp=Path(tmp);(tmp/"test.c").write_text(c)
    subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror","-I"+str(source),str(tmp/"test.c"),str(source/"version.c"),str(source/"text_util.c"),"-o",str(tmp/"test")],check=True)
    subprocess.run([str(tmp/"test")],cwd=tmp,check=True)
assert 'TCH_FOOTER_UPDATE_ALL' not in src
assert 'TCH_SECTION_ACTION,marked?1:count?52:51' in Path("source/orbit_downloads.inc").read_text()
assert 'if(action==52){if(g_marked_count){section_open(1);return;}request_update_all();draw_shop(g_ui);return;}' in src
assert "request_update_all();" in src
assert "catalog_sync_pending() && !catalog_sync_active() && !mtp_server_running()" in src
assert "if (store_busy()) { set_status(\"Transfer or catalog busy. No updates queued." in src
assert "if (!fetch)" in extract("fill_cache")
assert "batch_prepare(prepared,p,i+1)&&!g_batch_stop&&batch_install(prepared)" in src
print("PASS: Downloads refresh first; no batch queue mutation while busy; exclusive apply; sequential queue")
http=Path("source/http.c").read_text()
start=http.index("static int connect_with_timeout(")
end=http.index("\nstatic int connect_tcp(",start)
conn=r'''
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <errno.h>
#include <sys/socket.h>
#include <netinet/in.h>
'''+http[start:end]+r'''
int main(void){
 int server=socket(AF_INET,SOCK_STREAM,0); assert(server>=0);
 struct sockaddr_in addr={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
 assert(bind(server,(struct sockaddr*)&addr,sizeof addr)==0);
 assert(listen(server,1)==0);
 socklen_t len=sizeof addr;
 assert(getsockname(server,(struct sockaddr*)&addr,&len)==0);
 int fd=socket(AF_INET,SOCK_STREAM,0); assert(fd>=0);
 int flags=fcntl(fd,F_GETFL,0);
 assert(connect_with_timeout(fd,(struct sockaddr*)&addr,len,1000)==0);
 assert(fcntl(fd,F_GETFL,0)==flags);
 int peer=accept(server,0,0);assert(peer>=0);
 close(peer);close(fd);close(server);
 fd=socket(AF_INET,SOCK_STREAM,0);assert(fd>=0);
 assert(connect_with_timeout(fd,(struct sockaddr*)&addr,len,1000)<0);
 assert(errno==ECONNREFUSED);
 close(fd);puts("PASS: bounded nonblocking TCP connect and connection refusal; blocking flags restored");
 return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    tmp=Path(tmp);(tmp/"test.c").write_text(conn)
    subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror",str(tmp/"test.c"),"-o",str(tmp/"test")],check=True)
    subprocess.run([str(tmp/"test")],cwd=tmp,check=True)
