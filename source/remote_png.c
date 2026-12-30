// SPDX-License-Identifier: MIT
#include "remote_png.h"
#include <zlib.h>
#include <stdlib.h>
#include <string.h>
/* UI framebuffer is RGBA8. Read only while it is owned by the renderer. */
void remote_downsample(unsigned char* rgb,const uint32_t* pixels,unsigned stride) {
    for(unsigned y=0;y<REMOTE_HEIGHT;y++)for(unsigned x=0;x<REMOTE_WIDTH;x++){
        const uint32_t* a=pixels+y*2*stride+x*2;
        uint32_t p[4]={a[0],a[1],a[stride],a[stride+1]};
        for(unsigned c=0;c<3;c++){
            unsigned shift=c*8;
            rgb[(y*REMOTE_WIDTH+x)*3+c]=(unsigned char)((((p[0]>>shift)&255)+((p[1]>>shift)&255)+((p[2]>>shift)&255)+((p[3]>>shift)&255)+2)/4);
        }
    }
}
static void be32(unsigned char* p,uint32_t v){p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
static unsigned char* chunk(unsigned char* p,const char* type,const unsigned char* data,uint32_t n){
    be32(p,n);memcpy(p+4,type,4);if(n)memcpy(p+8,data,n);
    be32(p+8+n,(uint32_t)crc32(0,p+4,n+4));return p+12+n;
}
unsigned char* remote_png_encode(const unsigned char* rgb,size_t* size){
    *size=0;const unsigned row=REMOTE_WIDTH*3,raw_size=(row+1)*REMOTE_HEIGHT;
    unsigned char* raw=malloc(raw_size);if(!raw)return NULL;
    for(unsigned y=0;y<REMOTE_HEIGHT;y++){
        unsigned char* dst=raw+y*(row+1);const unsigned char* src=rgb+y*row;
        dst[0]=1;for(unsigned i=0;i<row;i++)dst[1+i]=src[i]-(i>=3?src[i-3]:0);
    }
    uLongf n=compressBound(raw_size);unsigned char* compressed=malloc(n);
    if(!compressed){free(raw);return NULL;}
    int rc=compress2(compressed,&n,raw,raw_size,Z_BEST_SPEED);free(raw);
    if(rc!=Z_OK){free(compressed);return NULL;}
    unsigned char* png=malloc(57+n);if(!png){free(compressed);return NULL;}
    memcpy(png,"\211PNG\r\n\032\n",8);unsigned char ihdr[13]={0};be32(ihdr,REMOTE_WIDTH);be32(ihdr+4,REMOTE_HEIGHT);ihdr[8]=8;ihdr[9]=2;
    unsigned char* end=chunk(png+8,"IHDR",ihdr,13);end=chunk(end,"IDAT",compressed,(uint32_t)n);end=chunk(end,"IEND",NULL,0);free(compressed);*size=(size_t)(end-png);return png;
}
