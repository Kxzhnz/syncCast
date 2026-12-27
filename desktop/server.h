#include "build/assets.h"
#define SLOTS 20
typedef struct {
    int busy,room,joined,pending; U request;
    Q fd;
    char ip[24],name[25];
    char header[8192],text[256];
    B frame[WIREMAX+4],record[WIREMAX],plain[MAXLEN]; Channel channel;
    int late;
} Peer;
static Peer clients[SLOTS];
static U requests;
// Call with the room lock held. Only act on the request actually painted.
static void decide(U id,int allow){
    if(!id)return;
    for(int i=0;i<SLOTS;i++){
        Peer *p=clients+i;
        if(id!=p->request || !online || p->room!=roomId)continue;
        if(p->pending==1)p->pending=allow&&!locked?2:-1;
        else if(p->joined&&!allow){p->joined=0;shutdown(p->fd,2);}
    }
}
static void lockRoom(void){
    locked=1;
    for(int i=0;i<SLOTS;i++)if(clients[i].pending)clients[i].pending=-1;
}
static double failTimes[24];
static U fails;
static int active(Peer *p){enter();int ok=online && roomId==p->room;leave();return ok;}
static int writeAll(Q fd,const void *data,int n){
    const char *s=data;
    while(n>0){
        int count=send(fd,s,n,0);
        if(count<=0)return 0;
        s+=count;n-=count;
    }
    return 1;
}
static int readAll(Q fd,void *data,int n){
    B *s=data;
    while(n>0){
        int count=recv(fd,s,n,0);
        if(count<=0)return 0;
        s+=count;n-=count;
    }
    return 1;
}
static int rawFrame(Peer *p,int op,const void*data,int n){
    if(n<0||n>WIREMAX)return 0;
    int h=n<126?2:4;
    p->frame[0]=128|op;p->frame[1]=h==2?n:126;
    if(h==4){p->frame[2]=n>>8;p->frame[3]=n;}
    if(n)memcpy(p->frame+h,data,n);
    return writeAll(p->fd,p->frame,h+n);
}
// Only complete, masked, binary records are accepted. Browser fragmentation
// is unnecessary for our tiny outbound messages. Close/Ping/Pong are transport only.
static int rawRead(Peer*p,int *op){
    B h[2],mask[4],ext[2];
    if(!readAll(p->fd,h,2)||!(h[1]&128)||(h[0]&0xf0)!=0x80)return -1;
    *op=h[0]&15;int n=h[1]&127;
    if(n==127)return -1;
    if(n==126){
        if(!readAll(p->fd,ext,2))return -1;
        n=(ext[0]<<8)|ext[1];if(n<126)return -1;
    }
    if(n>WIREMAX||(*op>=8&&n>125)||!readAll(p->fd,mask,4)||!readAll(p->fd,p->record,n))return -1;
    for(int i=0;i<n;i++)p->record[i]^=mask[i%4];
    return n;
}
static int frame(Peer*p,int op,const void*data,int n){
    if(op==8)return rawFrame(p,8,data,n);
    int len=seal(&p->channel,op,(B*)data,n,p->record);
    return len>0&&rawFrame(p,2,p->record,len);
}
static int readText(Peer*p){
    int op,n=rawRead(p,&op),type;
    if(n<0)return 0;
    if(op==8)return 0;
    if(op==9)return rawFrame(p,10,p->record,n)?2:0;
    if(op==10)return 2;
    if(op!=2)return 0;
    n=unseal(&p->channel,p->record,n,p->plain,&type);
    if(n<=0||type!=1||n>=sizeof(p->text))return 0;
    memcpy(p->text,p->plain,n);p->text[n]=0;
    return strlen(p->text)==(Q)n;
}
static int expect(Peer*p,int count){
    int op;return rawRead(p,&op)==count&&op==2;
}
// QR possession proof before expensive RSA. Each approved socket gets a
// fresh ephemeral RSA keypair and AES keys. The QR secret is never sent.
static int handshake(Peer*p){
    B psk[32],trans[288],claim[32],premaster[32];Exchange x={0};int ok=0;
    enter();
    double t=now();
    int eligible=online && !locked && p->room==roomId && (fails<24||t-failTimes[fails%24]>60000);
    memcpy(psk,secret,32);leave();
    if(!eligible||!randomBytes(trans,16)||!rawFrame(p,2,trans,16)||!expect(p,48))goto done;
    memcpy(trans+16,p->record,16);
    if(!proof(psk,"SC5-client",trans,32,claim)||!same(claim,p->record+16,32)){
        enter();failTimes[fails%24]=now();fails++;leave();goto done;
    }
    if(!active(p)||!exchangeInit(&x,trans+32)||!proof(psk,"SC5-server",trans,288,claim))goto done;
    memcpy(p->plain,trans+32,256);memcpy(p->plain+256,claim,32);
    if(!rawFrame(p,2,p->plain,288)||!expect(p,288))goto done;
    memcpy(trans+32,p->record,256);
    if(!proof(psk,"SC5-box",trans,288,claim)||!same(claim,p->record+256,32)
       ||!exchangeOpen(&x,p->record,premaster))goto done;
    ok=active(p)&&channelInit(&p->channel,psk,trans,premaster);
done:
    exchangeFree(&x);wipe(psk,32);wipe(premaster,32);wipe(claim,32);return ok;
}
static char *lookup(char *req,const char *key){
    // Field names are case insensitive.
    for(char *p=strstr(req,"\r\n");p && p[2] && p[2]!='\r';p=strstr(p+2,"\r\n")){
        int i=2;
        while(key[i] && p[i] && ((key[i]|32)==(p[i]|32)))i++;
        if(!key[i])return p;
    }
    return 0;
}
static int field(char *req,const char *key,const char *value){
    char *p=lookup(req,key);
    if(!p)return 0;
    p+=strlen(key);
    return !strncmp(p,value,strlen(value))&&!strncmp(p+strlen(value),"\r\n",2);
}
static int upgrade(Peer *p){
    char *s=p->header;
    int n=0;
    double until=now()+4500;
    while(n<8191 && now()<until){
        int k=recv(p->fd,s+n,8191-n,0);
        if(k<=0)return 0;
        n+=k;s[n]=0;
        if(strstr(s,"\r\n\r\n"))break;
    }
    if(!strstr(s,"\r\n\r\n")||!active(p))return 0;
    char origin[90],host[90],response[800];
    enter();sprintf(origin,"http://%s",address);sprintf(host,"%s",address);leave();
    if(!field(s,"\r\nHost: ",host))return 0;
    if(strncmp(s,"GET /socket HTTP/1.1\r\n",22)){
        const B *content=0;int len=0;const char *type="";
#define PAGE(path,var,mime) if(!strncmp(s,"GET " path " HTTP/1.",sizeof("GET " path " HTTP/1.")-1)){content=asset_##var;len=sizeof(asset_##var);type=mime;}
        PAGE("/",index,"text/html")
        PAGE("/app.js",app,"text/javascript")
        PAGE("/engine.js",engine,"text/javascript")
        PAGE("/site.css",css,"text/css")
        PAGE("/mark.svg",mark,"image/svg+xml")
        PAGE("/forge.js",forge,"text/javascript")
        PAGE("/secure.js",secure,"text/javascript")
        if(!content){const char *r="HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";writeAll(p->fd,r,strlen(r));return 0;}
        int m=sprintf(response,"HTTP/1.1 200 OK\r\nContent-Length: %d\r\nContent-Type: %s; charset=utf-8\r\nCache-Control: no-store\r\nConnection: close\r\nReferrer-Policy: no-referrer\r\nX-Content-Type-Options: nosniff\r\nContent-Security-Policy: default-src 'self'; connect-src 'self' ws://%s; frame-ancestors 'none'; object-src 'none'; base-uri 'none'; form-action 'none'\r\n\r\n",len,type,host);
        if(writeAll(p->fd,response,m))writeAll(p->fd,content,len);
        return 0;
    }
    if(!field(s,"\r\nOrigin: ",origin)||!field(s,"\r\nSec-WebSocket-Version: ","13"))return 0;
    char *key=lookup(s,"\r\nSec-WebSocket-Key: ");
    if(!key)return 0;
    key+=sizeof("\r\nSec-WebSocket-Key: ")-1;
    if(strlen(key)<26||key[24]!=13||key[25]!=10)return 0;
    char seed[80],encoded[48];
    memcpy(seed,key,24);memcpy(seed+24,"258EAFA5-E914-47DA-95CA-C5AB0DC85B11",36);
    if(!wsAccept(seed,60,encoded))return 0;
    int m=sprintf(response,"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n",encoded);
    return writeAll(p->fd,response,m);
}
static int auth(Peer*p){
    if(readText(p)!=1 || strncmp(p->text,"JOIN ",5))return 0;
    char *name=p->text+5;
    int i=0;
    for(;name[i]&&i<22;i++)p->name[i]=(name[i]>=32&&name[i]<127)?name[i]:'?';
    p->name[i]=0;
    enter();double t=now();
    int count=0;
    for(int j=0;j<SLOTS;j++)count+=clients[j].joined || clients[j].pending>0;
    int eligible=p->channel.ready && !locked && count<LIMIT && online && roomId==p->room;
    U id=eligible?++requests:0;
    if(id){p->request=id;p->pending=1;}
    leave();
    if(id){
        char msg[48];int n=sprintf(msg,"WAIT %u",id);
        int sent=frame(p,1,msg,n);
        while(sent){
            enter();
            int valid=online && !locked && p->room==roomId && now()-t<30000;
            int done=!valid || p->pending!=1;
            if(done){p->joined=valid && p->pending==2;p->pending=0;}
            leave();
            if(done)break;
            if(avail(p->fd)!=0)break;
            Sleep(40);
        }
        enter();p->pending=0;leave();
        if(!sent)return 0;
    }
    if(!p->joined){frame(p,1,"DENIED",6);frame(p,8,0,0);return 0;}
    return frame(p,1,"OK",2);
}
static int reply(Peer *p){
    int r=readText(p);
    double t=now();
    if(r!=1)return r;
    if(!strncmp(p->text,"PING ",5)){
        char *n=p->text+5;
        for(int i=0;n[i];i++)if(i>=12||n[i]<'0'||n[i]>'9')return 0;
        char msg[128];
        int len=sprintf(msg,"PONG %s %.3f %.3f",n,t,now());
        return frame(p,1,msg,len);
    }
    if(!strncmp(p->text,"LATE ",5)){
        int v=0;
        for(int i=5;p->text[i];i++){
            if(i>11||p->text[i]<'0'||p->text[i]>'9')return 0;
            v=v*10+p->text[i]-48;
        }
        enter();p->late=v;leave();
    }
    return 1;
}
static void speaker(Peer*p){
    if(!upgrade(p)||!handshake(p)||!auth(p))goto cleanup;
    U generation=~0u,next=0;int vol=-1;
    double last=now(),window=last;
    int requests=0;
    while(active(p)){
        enter();int admitted=p->joined;leave();if(!admitted)break;
        int available=avail(p->fd);
        if(available<0||now()-last>20000)break;
        if(available){
            if(now()-window>=1000){requests=0;window=now();}
            if(++requests>50||!reply(p))break;
            last=now();
        }
        enter();
        int changed=generation!=epoch||master!=vol;
        if(generation!=epoch){generation=epoch;next=serial>2?serial-2:0;}
        int m=mode;vol=master;
        if(serial-next>HISTORY)next=serial-1;
        int len=0;
        if(m&&next<serial){
            Packet *block=&ring[next++%HISTORY];
            len=block->n;
            memcpy(p->header,block->data,len);
        }
        leave();
        if(changed){
            char msg[80];
            int n=sprintf(msg,"STATE %u %d %d",generation,m,vol);
            if(!frame(p,1,msg,n))break;
        }
        if(len){
            double due;memcpy(&due,p->header+8,8);
            if(due>now()+3&&!frame(p,2,p->header,len))break;
        }else Sleep(m?2:5);
    }
cleanup:
    channelFree(&p->channel);wipe(p->plain,sizeof(p->plain));wipe(p->record,sizeof(p->record));wipe(p->text,sizeof(p->text));
}
