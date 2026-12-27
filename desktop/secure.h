// SyncCast 5 wire record: authenticated header (type, LE uint32 sequence),
// AES-256-GCM ciphertext and 16-byte tag. Independent direction keys.
// The first encrypted message must authenticate before a join is displayed.
#define OVERHEAD 21
#define WIREMAX (MAXLEN+OVERHEAD)
typedef struct {Cipher tx,rx;U sendSeq,recvSeq;int ready;} Channel;
static void wipe(void *p,U n){volatile B*b=p;while(n--)*b++=0;}
static int same(const B*a,const B*b,U n){B d=0;while(n--)d|=*a++ ^ *b++;return d==0;}
static int proof(const B*psk,const char*label,B*trans,U n,B*out){
    B buf[340];U l=strlen(label);
    if(l+n>sizeof(buf))return 0;
    memcpy(buf,label,l);memcpy(buf+l,trans,n);
    return hmac256(psk,32,buf,l+n,out);
}
static void channelFree(Channel*c){cipherFree(&c->tx);cipherFree(&c->rx);wipe(c,sizeof(*c));}
static int channelInit(Channel*c,B*psk,B*nonces,B*premaster){
    B buf[64],master[32],tx[32],rx[32];
    memcpy(buf,nonces,32);memcpy(buf+32,premaster,32);
    int ok=proof(psk,"SC5-key",buf,64,master)&&
        hmac256(master,32,(B*)"SC5-s2c",7,tx)&&hmac256(master,32,(B*)"SC5-c2s",7,rx)&&
        cipherInit(&c->tx,tx)&&cipherInit(&c->rx,rx);
    wipe(buf,64);wipe(master,32);wipe(tx,32);wipe(rx,32);
    c->ready=ok;if(!ok)channelFree(c);return ok;
}
static int seal(Channel*c,int type,B*in,U n,B*out){
    if(!c->ready||n>MAXLEN||c->sendSeq>=4194304U)return 0;
    B nonce[12]={0};out[0]=type;memcpy(out+1,&c->sendSeq,4);memcpy(nonce,out+1,4);
    if(!aead(&c->tx,1,nonce,out,in,n,out+5,out+5+n))return 0;
    c->sendSeq++;return n+OVERHEAD;
}
static int unseal(Channel*c,B*in,U n,B*out,int*type){
    if(!c->ready||n<=OVERHEAD||n>WIREMAX||c->recvSeq>=4194304U||memcmp(in+1,&c->recvSeq,4))return 0;
    B nonce[12]={0};memcpy(nonce,in+1,4);
    if(!aead(&c->rx,0,nonce,in,in+5,n-OVERHEAD,out,in+n-16))return 0;
    c->recvSeq++;*type=in[0];return n-OVERHEAD;
}
