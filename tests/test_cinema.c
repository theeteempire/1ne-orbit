#include "game_art_identity.h"
#include "http_torbox_errors.h"
#include "crash_report.h"
#include <assert.h>
#include <unistd.h>
#include <stdlib.h>
int main(void){
 char tmp[]="/tmp/cinema-art-XXXXXX";int fd=mkstemp(tmp);assert(fd>=0);
 assert(write(fd,"a",1)==1);
 GameArtIdentity a=game_art_identity(tmp,0,1),b=game_art_identity(tmp,0,1);
 assert(game_art_same(&a,&b));
 assert(write(fd,"b",1)==1);close(fd);
 b=game_art_identity(tmp,0,1);assert(!game_art_same(&a,&b));unlink(tmp);
 assert(!game_art_same(&a,&(GameArtIdentity){0}));
 assert(!strcmp(tb_reason(TB_DNS),"dns"));assert(strstr(tb_message(401),"401"));assert(strstr(tb_message(TB_RESPONSE),"JSON"));
 FILE*f=tmpfile();assert(f&&report_write(f,REPORT_ENGINE_HANDOFF,-1,123));rewind(f);
 char buf[512]={0};assert(fread(buf,1,sizeof buf-1,f)>0);fclose(f);
 assert(strstr(buf,"phase=engine_handoff")&&!strstr(buf,"Bearer")&&!strstr(buf,"https://"));
 puts("Cinema: cover identity, classified safe errors, allowlisted report PASS");
}
