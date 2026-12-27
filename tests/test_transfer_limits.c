#include "transfer_limits.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    uint64_t n;
    assert(transfer_u63("4294967297",&n) && n==4294967297ULL);
    assert(transfer_u63("19512825216",&n) && n==19512825216ULL);
    assert(transfer_u63("9223372036854775807",&n) && n==INT64_MAX);
    assert(!transfer_u63("9223372036854775808",&n));
    assert(!transfer_u63("-1",&n));assert(!transfer_u63("1a",&n));assert(!transfer_u63("",&n));
    puts("HTTP 64-bit offset/length checks PASS");return 0;
}
