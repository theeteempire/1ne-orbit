#define _POSIX_C_SOURCE 200809L
#include "cache_cleanup.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
static void put(const char *p) {
    FILE *f=fopen(p,"wb"); assert(f); assert(fputs("data",f)>=0); assert(!fclose(f));
}
static int exists(const char *p) {return access(p,F_OK)==0;}
int main(void) {
    char dir[]="/tmp/cache-cleanup-XXXXXX";
    assert(mkdtemp(dir) && !chdir(dir));
    assert(!mkdir("cache",0700) && !mkdir("cache/assets",0700) && !mkdir("cache/readme",0700)
        && !mkdir("cache/repos",0700) && !mkdir("cache/icons",0700) && !mkdir("installed",0700)
        && !mkdir("files",0700) && !mkdir("trash",0700));
    const char *keep[]={"settings.json","repos.json","favorites.txt","queue.txt","packages.json",
         "installed/app.files","files/user.bin","trash/old.bin","usb.log","cache/repos/old.json",
         "cache/repos/old.json.previous","cache/icons/app.img","cache/custom.data"};
    for(size_t i=0;i<sizeof(keep)/sizeof(*keep);i++) put(keep[i]);
    const char *gone[]={"cache/plugin-abc.zip","cache/batch-10","cache/batch-11.tmp",
      "cache/package.zip.tmp","cache/assets/animation.gif","cache/readme/app.txt",
      "cache/icons/app.img.tmp","cache/repos/old.json.new","cache/self-update.json"};
    for(size_t i=0;i<sizeof(gone)/sizeof(*gone);i++) put(gone[i]);
    assert(!symlink("../files/user.bin","cache/batch-99"));
    uint64_t freed=0;
    assert(!cache_cleanup(".","5.2.5",&freed) && freed==sizeof(gone)/sizeof(*gone)*4);
    for(size_t i=0;i<sizeof(keep)/sizeof(*keep);i++) assert(exists(keep[i]));
    for(size_t i=0;i<sizeof(gone)/sizeof(*gone);i++) assert(!exists(gone[i]));
    assert(exists("cache/batch-99"));
    put("cache/assets/animation.gif");put("cache/batch-1");
    assert(!cache_cleanup(".","5.2.5",&freed) && freed==4);
    assert(exists("cache/assets/animation.gif") && !exists("cache/batch-1"));
    assert(!cache_cleanup(".","5.2.6",&freed) && freed==4);
    assert(!exists("cache/assets/animation.gif"));
    for(size_t i=0;i<sizeof(keep)/sizeof(*keep);i++) assert(!unlink(keep[i]));
    assert(!unlink("cache/batch-99"));
    assert(!unlink("cache/.cleanup-version"));
    assert(!rmdir("cache/assets")&&!rmdir("cache/readme")&&!rmdir("cache/repos")&&!rmdir("cache/icons")&&!rmdir("cache"));
    assert(!rmdir("installed")&&!rmdir("files")&&!rmdir("trash")&&!chdir("/")&&!rmdir(dir));
    puts("cache cleanup: PASS (upgrade, repeat, preserved user data and offline caches)");
}
