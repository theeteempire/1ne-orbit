#include <assert.h>
#include "../source/transfer_server.c"
static TransferServer server;
int http_torbox_json(const char*path,const char*key,const char*form,char*out,size_t cap){
 (void)form;
 if(strcmp(key,"test-credential-123456789"))return 401;
 const char*response=strstr(path,"/user/me")?"{\"success\":true,\"data\":{}}":strstr(path,"/mylist")?"{\"success\":true,\"data\":[]}":NULL;
 if(!response)return 404;
 snprintf(out,cap,"%s",response);return 0;
}
static void tb_key_request(const char*key,int status,bool paired){
 int f[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,f));
 assert(dprintf(f[0],"POST /api/torbox/key HTTP/1.1\r\nHost: 192.168.178.216:7777\r\nOrigin: http://192.168.178.216:7777\r\n%sX-TorBox-Key: %s\r\nContent-Length: 0\r\n\r\n",paired?"Cookie: allnro_session=0123456789abcdef0123456789abcdef\r\n":"",key)>0);
 shutdown(f[0],SHUT_WR);handle_client(&server,f[1]);close(f[1]);char response[1024]={0};
 assert(recv(f[0],response,sizeof response-1,MSG_WAITALL)>0);close(f[0]);assert(atoi(response+9)==status);
 if(strcmp(key,"clear"))assert(!strstr(response,key));
}

static void progress_request(bool paired,int status,const char*expected){
 int f[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,f));
 assert(dprintf(f[0],"GET /api/internet-progress HTTP/1.1\r\nHost: 192.168.178.216:7777\r\nOrigin: http://192.168.178.216:7777\r\n%sContent-Length: 0\r\n\r\n",paired?"Cookie: allnro_session=0123456789abcdef0123456789abcdef\r\n":"")>0);
 shutdown(f[0],SHUT_WR);handle_client(&server,f[1]);close(f[1]);char response[2048]={0};
 assert(recv(f[0],response,sizeof response-1,MSG_WAITALL)>0);close(f[0]);assert(atoi(response+9)==status);
 if(expected)assert(strstr(response,expected));
}
/* Host-only HTTPS mock: real console SSL is tested separately on hardware. */
int http_public_download(const char*url,const char*dest,char*err,size_t err_n,HttpProgressCallback progress,void*user,HttpCancelCallback cancel,void*cancel_user){
 (void)err;(void)err_n;(void)cancel;(void)cancel_user;
 if(strcmp(url,"https://example.com/file.zip"))return -1;
 FILE*f=fopen(dest,"wb");assert(f);fputs("internet",f);fclose(f);progress(4,8,user);
 assert(server.internet_active&&server.active_transfers==1);
 progress_request(true,200,"\"received\":4,\"total\":8");
 progress_request(false,server.guest?200:401,NULL);
 assert(server.internet_active&&server.active_transfers==1);
 progress(8,8,user);return 0;
}
static void internet_request(const char*path,const char*url,int status,bool paired){
 int f[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,f));
 assert(dprintf(f[0],"POST /api/internet-download?path=%s HTTP/1.1\r\nHost: 192.168.178.216:7777\r\nOrigin: http://192.168.178.216:7777\r\n%sX-Download-URL: %s\r\nContent-Length: 0\r\n\r\n",path,paired?"Cookie: allnro_session=0123456789abcdef0123456789abcdef\r\n":"",url)>0);
 shutdown(f[0],SHUT_WR);handle_client(&server,f[1]);close(f[1]);char response[1024]={0};
 assert(recv(f[0],response,sizeof response-1,MSG_WAITALL)>0);close(f[0]);assert(atoi(response+9)==status);
 assert(!strstr(response,url)&&!server.internet_active);if(status==200)progress_request(true,200,"\"state\":2");
}

static void request(const char *route,const char *payload,int status,const char *suffix){
    int f[2];
    assert(socketpair(AF_UNIX,SOCK_STREAM,0,f)==0);
    assert(dprintf(f[0],"%s HTTP/1.1\r\nHost: 192.168.178.216:7777\r\nOrigin: http://192.168.178.216:7777\r\nContent-Length: %zu\r\n\r\n%s",route,strlen(payload),payload)>0);
    shutdown(f[0],SHUT_WR);
    handle_client(&server,f[1]);
    close(f[1]);
    char response[100000]={0};
    ssize_t n=recv(f[0],response,sizeof(response)-1,MSG_WAITALL);
    close(f[0]);
    fprintf(stderr,"%s %.38s\n",route,response);
    assert(n>0 && atoi(response+9)==status);
    if(suffix) assert((size_t)n>=strlen(suffix) && !strcmp(response+n-strlen(suffix),suffix));
}
static void key_request(const char *key,int status,bool paired){
 int f[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,f));
 assert(dprintf(f[0],"POST /api/cover-key HTTP/1.1\r\nHost: 192.168.178.216:7777\r\nOrigin: http://192.168.178.216:7777\r\n%sX-Cover-Key: %s\r\nContent-Length: 0\r\n\r\n",paired?"Cookie: allnro_session=0123456789abcdef0123456789abcdef\r\n":"",key)>0);
 shutdown(f[0],SHUT_WR);handle_client(&server,f[1]);close(f[1]);char response[1024]={0};
 assert(recv(f[0],response,sizeof response-1,MSG_WAITALL)>0);close(f[0]);assert(atoi(response+9)==status);
 if(strlen(key)==32)assert(!strstr(response,key));
}
/* Real concurrent HTTP request bodies, fragmented at TCP-like boundaries. */
#define LARGE_CHUNK (1024*1024+129)
static unsigned char expected[LARGE_CHUNK*2];
static void* serve_fd(void* arg){int fd=(int)(intptr_t)arg;handle_client(&server,fd);close(fd);return NULL;}
static void* upload_part(void* arg){
    size_t off=(size_t)(uintptr_t)arg;int f[2];pthread_t worker;
    assert(socketpair(AF_UNIX,SOCK_STREAM,0,f)==0);
    assert(!pthread_create(&worker,NULL,serve_fd,(void*)(intptr_t)f[1]));
    assert(dprintf(f[0],"PUT /ul/large.bin?offset=%zu&total=%zu&x=large HTTP/1.1\r\nHost: 192.168.178.216:7777\r\nContent-Length: %u\r\n\r\n",off,sizeof expected,LARGE_CHUNK)>0);
    for(size_t n=0;n<LARGE_CHUNK;){size_t want=LARGE_CHUNK-n;if(want>8191)want=8191;ssize_t wrote=write(f[0],expected+off+n,want);assert(wrote>0);n+=(size_t)wrote;}
    shutdown(f[0],SHUT_WR);char response[512]={0};assert(recv(f[0],response,sizeof(response)-1,MSG_WAITALL)>0);close(f[0]);assert(atoi(response+9)==200);pthread_join(worker,NULL);return NULL;
}
int main(void){
    char root[]="/tmp/wifi-test-XXXXXX";
    assert(mkdtemp(root) && chdir(root)==0 && mkdir("sdmc:",0700)==0);
    server.port=7777;
    mutexInit(&server.lock);
    mutexInit(&server.jobs_lock);
    mutexInit(&server.ul_lock);
    mutexInit(&server.frame_lock);
    mutexInit(&server.input_lock);
    ts_lock_init();
    request("GET /","",200,NULL);
    request("GET /diagnostics/windows.cmd","",200,"endlocal\r\n");
    request("GET /api/list?path=/","",401,NULL);
    assert(trusted_lan_peer(inet_addr("192.168.178.2"),inet_addr("192.168.178.216"),inet_addr("255.255.255.0")));
    assert(!trusted_lan_peer(inet_addr("192.168.179.2"),inet_addr("192.168.178.216"),inet_addr("255.255.255.0")));
    assert(!trusted_lan_peer(inet_addr("8.8.8.8"),inet_addr("192.168.178.216"),0));
    assert(!trusted_lan_peer(inet_addr("192.168.178.2"),inet_addr("192.168.178.216"),inet_addr("255.0.255.0")));
    request("POST /api/mkdir?path=/folder","",401,NULL);
    request("POST /api/login","",401,NULL);
    const char *fake="abcdef0123456789abcdef0123456789";char key[33];
    strcpy(server.session_token,"0123456789abcdef0123456789abcdef");
    key_request(fake,401,false);key_request("bad",400,true);key_request(fake,200,true);
    assert(transfer_server_take_cover_key(&server,key)&&!strcmp(key,fake)&&!transfer_server_take_cover_key(&server,key));
    key_request("clear",200,true);assert(transfer_server_take_cover_key(&server,key)&&!key[0]);
    assert(public_ipv4(0x08080808)&&!public_ipv4(0x7f000001)&&!public_ipv4(0xc0a80101)&&!public_ipv4(0xa9fe0001)&&!public_ipv4(0x64400001));
    assert(public_https_url("https://example.com/file.zip")&&!public_https_url("http://example.com/a")&&!public_https_url("https://example.com:444/a")&&!public_https_url("https://foo@example.com/a")&&!public_https_url("https://example.com/a#b"));
    internet_request("/internet.zip","https://example.com/file.zip",401,false);
    internet_request("/../internet.zip","https://example.com/file.zip",400,true);
    internet_request("/internet.zip","http://example.com/file.zip",400,true);
    internet_request("/internet.zip","https://example.com/file.zip",200,true);
    internet_request("/internet.zip","https://example.com/file.zip",409,true);
    tb_key_request("test-credential-123456789",401,false);tb_key_request("test-credential-123456789",200,true);
    assert(!strcmp(server.torbox_key,"test-credential-123456789"));
    tb_key_request("clear",200,true);assert(!server.torbox_key[0]);
    server.guest=true;key_request(fake,200,false);assert(transfer_server_take_cover_key(&server,key)&&!strcmp(key,fake));tb_key_request("test-credential-123456789",200,false);tb_key_request("clear",200,false);
    internet_request("/other.zip","https://example.com/file.zip",200,false);
    request("POST /api/login","",200,NULL);
    request("POST /api/mkdir?path=/folder","",200,NULL);
    request("GET /api/info","",200,NULL);
    request("GET /api/list?path=/","",200,NULL);
    request("POST /api/create?path=/a.bin&size=6&x=test","",200,NULL);
    request("PUT /ul/a.bin?offset=3&total=6&x=test","def",200,NULL);
    request("PUT /ul/a.bin?offset=0&total=6&x=test","abc",200,NULL);
    request("GET /dl/a.bin","",200,"abcdef");
    request("POST /api/create?path=/a.bin&size=6&x=other","",200,NULL);
    server.active_transfers=1;
    assert(!transfer_server_pause_for_store(&server));
    server.active_transfers=0;
    assert(transfer_server_pause_for_store(&server));
    request("GET /api/list?path=/","",503,NULL);
    transfer_server_resume(&server);
    request("GET /api/list?path=/","",200,NULL);
    char route[128];snprintf(route,sizeof route,"POST /api/create?path=/large.bin&size=%zu&x=large",sizeof expected);request(route,"",200,NULL);
    for(size_t i=0;i<sizeof expected;i++)expected[i]=(unsigned char)(i*37+i/251);
    pthread_t first,second;assert(!pthread_create(&first,NULL,upload_part,(void*)(uintptr_t)LARGE_CHUNK));assert(!pthread_create(&second,NULL,upload_part,NULL));pthread_join(first,NULL);pthread_join(second,NULL);
    FILE* large=fopen("sdmc:/large.bin","rb");assert(large);unsigned char block[8192];for(size_t off=0;off<sizeof expected;){size_t n=fread(block,1,sizeof block,large);assert(n && !memcmp(block,expected+off,n));off+=n;}assert(fgetc(large)==EOF);fclose(large);assert(!unlink("sdmc:/large.bin"));
    fprintf(stderr,"Concurrent fragmented 2 MiB upload byte-for-byte PASS\n");
    /* A page visit must not start capture, and file operations take priority. */
    #define CLIENT "0123456789abcdef0123456789abcdef"
    #define OTHER "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
    #define FRAME "GET /api/remote/frame.png?client=" CLIENT
    request("GET /remote","",200,NULL);
    assert(!transfer_server_remote_wanted(&server));
    request(FRAME,"",403,NULL);
    request("GET /api/screen.bmp","",410,NULL);
    request("POST /api/input?button=B&client=" CLIENT,"",409,NULL);
    server.remote_quiet_until=0;
    request("POST /api/remote/start?client=" CLIENT,"",200,NULL);
    assert(transfer_server_remote_needs_frame(&server));
    request("POST /api/remote/start?client=" OTHER,"",409,NULL);
    request(FRAME,"",204,NULL);
    uint32_t* pixels=malloc((size_t)UI_WIDTH*UI_HEIGHT*4);assert(pixels);
    for(size_t i=0;i<(size_t)UI_WIDTH*UI_HEIGHT;i++)pixels[i]=0xff332211;
    transfer_server_capture_frame(&server,pixels,UI_WIDTH);
    assert(server.frame_valid && !transfer_server_remote_needs_frame(&server));
    uint32_t first_id=server.frame_id;transfer_server_capture_frame(&server,pixels,UI_WIDTH);assert(server.frame_id==first_id);
    assert(server.frame[0]==0x11 && server.frame[1]==0x22 && server.frame[2]==0x33);
    request(FRAME,"",200,NULL);
    request(FRAME "&since=1","",204,NULL);
    size_t png_size=0; unsigned char* png=remote_png_encode(server.frame,&png_size);
    assert(png && png_size<20000 && !memcmp(png,"\211PNG\r\n\032\n",8));
    /* Actual IDAT decompression, exact dimensions and RGB color. */
    unsigned n=(unsigned)png[33]<<24|(unsigned)png[34]<<16|(unsigned)png[35]<<8|png[36];
    assert(!memcmp(png+37,"IDAT",4));
    uLongf raw_n=(REMOTE_WIDTH*3+1)*REMOTE_HEIGHT;
    unsigned char* raw=malloc(raw_n);assert(raw);
    assert(uncompress(raw,&raw_n,png+41,n)==Z_OK && raw[0]==1 && raw[1]==0x11 && raw[2]==0x22 && raw[3]==0x33);
    free(raw);free(png);
    request("POST /api/input?button=B&client=" CLIENT,"",200,NULL);
    uint64_t btn=0;int x=0,y=0;bool tap=false;
    assert(transfer_server_poll_input(&server,&btn,&x,&y,&tap) && btn==HidNpadButton_B && !tap);
    request("POST /api/touch?x=600&y=300&client=" CLIENT,"",200,NULL);
    assert(transfer_server_poll_input(&server,&btn,&x,&y,&tap) && tap && x==600 && y==300);
    server.remote_file_requests=1;
    assert(!transfer_server_remote_wanted(&server));
    request(FRAME,"",204,NULL);
    request("POST /api/input?button=B&client=" CLIENT,"",409,NULL);
    server.remote_file_requests=0;
    assert(transfer_server_remote_needs_frame(&server));
    transfer_server_capture_frame(&server,pixels,UI_WIDTH);
    request("POST /api/remote/stop?client=" OTHER,"",200,NULL);
    assert(transfer_server_remote_wanted(&server));
    request("POST /api/remote/stop?client=" CLIENT,"",200,NULL);
    assert(!server.frame && !transfer_server_remote_wanted(&server));
    request(FRAME,"",403,NULL);
    request("POST /api/remote/start?client=" CLIENT,"",200,NULL);
    transfer_server_capture_frame(&server,pixels,UI_WIDTH);
    server.remote_wanted_until=armGetSystemTick()-1;
    assert(!transfer_server_remote_needs_frame(&server) && !server.frame);
    request(FRAME,"",403,NULL);
    request("POST /api/remote/start?visual=1&client=" CLIENT,"",200,NULL);
    assert(transfer_server_visual_wanted(&server));
    transfer_server_capture_frame(&server,pixels,UI_WIDTH);
    assert(!server.frame_valid);
    transfer_server_visual_capture(&server,pixels,UI_WIDTH,599,16667,850);
    assert(server.frame_valid&&server.qa_fps10==599&&server.qa_boot_ms==850);
    server.remote_file_requests=1;
    assert(!transfer_server_visual_wanted(&server));
    request(FRAME,"",204,NULL);
    server.remote_file_requests=0;
    request("POST /api/remote/stop?client=" CLIENT,"",200,NULL);
    assert(!server.remote_visual&&!server.frame);
    free(pixels);
    fprintf(stderr,"Remote: off/start/PNG/color/input/transfer priority/stop/expiry PASS\n");
    ul_close_all(&server);
    assert(!unlink("sdmc:/other.zip") && !unlink("sdmc:/internet.zip") && !unlink("sdmc:/a.bin") && !rmdir("sdmc:/folder") && !rmdir("sdmc:") && !chdir("/") && !rmdir(root));
}
