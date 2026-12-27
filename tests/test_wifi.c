#include <assert.h>
#include "../source/transfer_server.c"
static TransferServer server;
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
int main(void){
    char root[]="/tmp/wifi-test-XXXXXX";
    assert(mkdtemp(root) && chdir(root)==0 && mkdir("sdmc:",0700)==0);
    server.port=7777;
    mutexInit(&server.lock);
    mutexInit(&server.jobs_lock);
    mutexInit(&server.ul_lock);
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
    server.guest=true;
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
    ul_close_all(&server);
    assert(!unlink("sdmc:/a.bin") && !rmdir("sdmc:/folder") && !rmdir("sdmc:") && !chdir("/") && !rmdir(root));
}
