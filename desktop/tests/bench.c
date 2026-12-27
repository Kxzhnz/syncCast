#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
typedef unsigned char B;typedef unsigned U;typedef unsigned long long Q;
#define MAXLEN 3872
#include "crypto_linux.h"
#include "../secure.h"
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000.+t.tv_nsec/1e6;}
static int compare(const void*a,const void*b){double x=*(double*)a,y=*(double*)b;return (x>y)-(x<y);}
int main(void){
    Channel c={0};B psk[32],nonce[32],pre[32],pcm[1940]={0},wire[WIREMAX];
    double t[10000];randomBytes(psk,32);randomBytes(nonce,32);randomBytes(pre,32);
    if(!channelInit(&c,psk,nonce,pre))return 1;
    for(int i=-200;i<10000;i++){
        double a=now();if(seal(&c,2,pcm,sizeof(pcm),wire)!=1961)return 2;
        if(i>=0)t[i]=now()-a;
    }
    qsort(t,10000,sizeof(double),compare);
    printf("OpenSSL host seal 1940 B, median %.4f ms, p95 %.4f ms\n",t[5000],t[9500]);channelFree(&c);
}
