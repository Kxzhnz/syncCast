// Linux-only transport fixture. Uses the same HTTP/WebSocket implementation,
// a local-only address, OpenSSL for the WebSocket accept header and mock PCM.
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <openssl/sha.h>
#include <openssl/evp.h>
typedef unsigned char B;
typedef unsigned U;
typedef unsigned long long Q;
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000.+t.tv_nsec/1e6;}
static void Sleep(int n){usleep(n*1000);}
static pthread_mutex_t mu=PTHREAD_MUTEX_INITIALIZER;
static void enter(void){pthread_mutex_lock(&mu);}
static void leave(void){pthread_mutex_unlock(&mu);}
static int avail(int fd){int n;return ioctl(fd,FIONREAD,&n)==0?n:-1;}
static int wsAccept(const char *in,int n,char *out){
    unsigned char hash[20];SHA1((void*)in,n,hash);return EVP_EncodeBlock((void*)out,hash,20);
}
#include "../shared.h"
#include "crypto_linux.h"
#include "../secure.h"
#include "../server.h"
static void *serveTest(void *peer){
    Peer *p=peer;speaker(p);enter();close(p->fd);p->joined=p->pending=p->busy=0;leave();return NULL;
}
static void *controls(void *unused){
    unsigned id,allow;
    while(scanf("%u %u",&id,&allow)==2){
        enter();
        if(!id){
            if(allow==2){
                roomId++;locked=0;
                strcpy(secret,"abcdef0123456789abcdef0123456789");
                for(int i=0;i<SLOTS;i++)if(clients[i].busy)shutdown(clients[i].fd,2);
            }else if(allow)locked=0;else lockRoom();
        }
        else decide(id,allow);
        leave();
        puts("done");fflush(stdout);
    }
    return NULL;
}
static void *ticks(void *unused){
    short data[960]={0};data[0]=1234;
    stream(1);
    double start=now();
    for(int i=0;i<3000;i++){
        while(now()<start+i*10)Sleep(1);
        publish(data,48000,480,start+i*10+lead);
    }
    return NULL;
}
int main(void){
    signal(SIGPIPE,SIG_IGN);
    int fd=socket(AF_INET,SOCK_STREAM,0);
    struct sockaddr_in addr={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    socklen_t size=sizeof(addr);
    if(bind(fd,(void*)&addr,size)||getsockname(fd,(void*)&addr,&size)||listen(fd,5))return 1;
    sprintf(address,"127.0.0.1:%d",ntohs(addr.sin_port));
    strcpy(secret,"0123456789abcdef0123456789abcdef");
    online=1;
    pthread_t ctl;pthread_create(&ctl,0,controls,0);pthread_t bg;pthread_create(&bg,0,ticks,0);
    puts(address);fflush(stdout);
    for(;;){
        int s=accept(fd,NULL,NULL);if(s<0)break;
        int yes=1;setsockopt(s,IPPROTO_TCP,TCP_NODELAY,&yes,sizeof(yes));
        enter();Peer *peer=0;
        for(int i=0;i<SLOTS;i++)if(!clients[i].busy){peer=clients+i;break;}
        if(peer){peer->fd=s;peer->busy=1;peer->request=0;peer->room=roomId;}
        leave();
        if(!peer){close(s);continue;}
        pthread_t t;pthread_create(&t,0,serveTest,peer);pthread_detach(t);
    }
}
