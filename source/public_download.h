#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
/* IPv4 values are in host byte order. Reject private, link-local, multicast,
 * loopback, special use, benchmarking and documentation ranges. */
static inline bool public_ipv4(uint32_t a){
    unsigned x=a>>24,y=(a>>16)&255,z=(a>>8)&255;
    return x!=0&&x!=10&&x!=127&&x<224&&
        !(x==100&&y>=64&&y<=127)&&!(x==169&&y==254)&&
        !(x==172&&y>=16&&y<=31)&&!(x==192&&(y==0||y==168||(y==88&&z==99)))&&
        !(x==198&&(y==18||y==19||(y==51&&z==100)))&&!(x==203&&y==0&&z==113);
}
/* Require a normal DNS hostname or IPv4, port 443, no userinfo, control
 * characters, fragments or encoded host characters. DNS answers checked again
 * at the actual connect call, not by an independent preflight lookup. */
static inline bool public_https_url(const char*s){
    if(!s)return false;
    const char*p=s;const char*pre="https://";
    while(*pre)if(*p++!=*pre++)return false;
    size_t n=0;bool dot=false;
    for(;*p&&*p!='/';p++,n++){
        unsigned char c=(unsigned char)*p;
        if(c=='.')dot=true;
        if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='-'))return false;
        if(n>=253)return false;
    }
    if(!n||!dot||*p!='/')return false;
    for(;*p;p++,n++)if((unsigned char)*p<=32||(unsigned char)*p>=127||*p=='\\'||*p=='#'||n>=1015)return false;
    return true;
}
