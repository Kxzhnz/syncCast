// Cryptographic primitives supplied by Windows CNG. No custom AES or RSA.
typedef struct {H alg,key;} Cipher;
typedef struct {U size,version;B *nonce;U noncelen;B *aad;U aadlen;B *tag;U taglen;B *mac;U maclen,aadcount;Q datacount;U flags;} Gcm;
_Static_assert(sizeof(Gcm)==88,"CNG ABI");
typedef struct {const WC *alg;B *label;U len;} Oaep;
static int randomBytes(B *p,U n){return BCryptGenRandom(0,p,n,2)==0;}
static int hmac256(const B*k,U kn,const B*d,U n,B*out){
    H a=0,h=0;int ok=0;
    if(!BCryptOpenAlgorithmProvider(&a,L"SHA256",0,8)&&!BCryptCreateHash(a,&h,0,0,(B*)k,kn,0)
        &&!BCryptHashData(h,(B*)d,n,0)&&!BCryptFinishHash(h,out,32,0))ok=1;
    if(h)BCryptDestroyHash(h);
    if(a)BCryptCloseAlgorithmProvider(a,0);
    return ok;
}
static void cipherFree(Cipher*c){
    if(c->key)BCryptDestroyKey(c->key);
    if(c->alg)BCryptCloseAlgorithmProvider(c->alg,0);
    c->key=c->alg=0;
}
static int cipherInit(Cipher*c,B*k){
    if(BCryptOpenAlgorithmProvider(&c->alg,L"AES",0,0))return 0;
    if(BCryptSetProperty(c->alg,L"ChainingMode",(B*)L"ChainingModeGCM",sizeof(L"ChainingModeGCM"),0)
      ||BCryptGenerateSymmetricKey(c->alg,&c->key,0,0,k,32,0)){cipherFree(c);return 0;}
    return 1;
}
static int aead(Cipher*c,int encrypt,B*nonce,B*aad,B*in,U n,B*out,B*tag){
    Gcm g={0};g.size=sizeof(g);g.version=1;g.nonce=nonce;g.noncelen=12;
    g.aad=aad;g.aadlen=5;g.tag=tag;g.taglen=16;
    U actual=0;
    int status=encrypt?BCryptEncrypt(c->key,in,n,&g,0,0,out,n,&actual,0):
        BCryptDecrypt(c->key,in,n,&g,0,0,out,n,&actual,0);
    return !status&&actual==n;
}
typedef struct {H alg,key;} Exchange;
static void exchangeFree(Exchange*x){
    if(x->key)BCryptDestroyKey(x->key);
    if(x->alg)BCryptCloseAlgorithmProvider(x->alg,0);
    x->key=x->alg=0;
}
static int exchangeInit(Exchange*x,B*mod){
    B blob[300];U n=0;
    if(BCryptOpenAlgorithmProvider(&x->alg,L"RSA",0,0)||BCryptGenerateKeyPair(x->alg,&x->key,2048,0)
     ||BCryptFinalizeKeyPair(x->key,0)||BCryptExportKey(x->key,0,L"RSAPUBLICBLOB",blob,sizeof(blob),&n,0))return 0;
    if(n!=283||memcmp(blob,"RSA1",4)||blob[8]!=3||blob[24]!=1||blob[25]!=0||blob[26]!=1)return 0;
    memcpy(mod,blob+27,256);return 1;
}
static int exchangeOpen(Exchange*x,B*box,B*plain){
    Oaep pad={L"SHA256",0,0};U n=0;B buf[256];
    int ok=!BCryptDecrypt(x->key,box,256,&pad,0,0,buf,sizeof(buf),&n,4)&&n==32;
    if(ok)memcpy(plain,buf,32);
    for(volatile B*p=buf;p<buf+256;p++)*p=0;
    return ok;
}
// Known-input check before any listener starts. A CNG configuration/ABI
// failure is visible to the host rather than silently falling back.
static int cryptoSelfTest(void){
    B k[32]={0},nonce[12]={0},aad[5]={0},plain[16]={0},out[16],tag[16],back[16],mac[32];
    static const B ct[]={0xce,0xa7,0x40,0x3d,0x4d,0x60,0x6b,0x6e,0x07,0x4e,0xc5,0xd3,0xba,0xf3,0x9d,0x18};
    static const B expected[]={0x35,0x87,0xd2,0xaf,0x6d,0x36,0x48,0x9d,0xaa,0x77,0x81,0x17,0x60,0xa0,0x43,0xe8};
    static const B mh[]={0x3a,0x5c,0x59,0xa6,0xb2,0x6b,0xae,0x03,0x81,0xe6,0xe7,0xd2,0xff,0xe7,0x86,0x6f,0x16,0xfe,0x3b,0xd8,0xb3,0x10,0xe6,0xee,0xbd,0x58,0x02,0xf8,0x63,0xfc,0xd4,0x30};
    Cipher c={0};
    int ok=cipherInit(&c,k)&&aead(&c,1,nonce,aad,plain,16,out,tag)
        &&!memcmp(out,ct,16)&&!memcmp(tag,expected,16)
        &&aead(&c,0,nonce,aad,out,16,back,tag)&&!memcmp(back,plain,16)
        &&hmac256(k,32,(B*)"SC5 self-test",13,mac)&&!memcmp(mac,mh,32);
    cipherFree(&c);return ok;
}
