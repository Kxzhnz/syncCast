// Fixture only. Same protocol, OpenSSL backend instead of Windows CNG.
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <openssl/rsa.h>
#include <openssl/bn.h>
typedef struct {EVP_CIPHER_CTX*ctx;B key[32];} Cipher;
static int randomBytes(B*p,U n){return RAND_bytes(p,n)==1;}
static int hmac256(const B*k,U kn,const B*d,U n,B*out){unsigned len=0;return HMAC(EVP_sha256(),k,kn,d,n,out,&len)&&len==32;}
static void cipherFree(Cipher*c){EVP_CIPHER_CTX_free(c->ctx);OPENSSL_cleanse(c,sizeof(*c));}
static int cipherInit(Cipher*c,B*k){memcpy(c->key,k,32);return (c->ctx=EVP_CIPHER_CTX_new())!=0;}
static int aead(Cipher*c,int encrypt,B*nonce,B*aad,B*in,U n,B*out,B*tag){
    int z=0,f=0;EVP_CIPHER_CTX*ctx=c->ctx;
    return EVP_CipherInit_ex(ctx,EVP_aes_256_gcm(),0,c->key,nonce,encrypt)==1
      && EVP_CipherUpdate(ctx,0,&z,aad,5)==1
      && EVP_CipherUpdate(ctx,out,&z,in,n)==1&&z==(int)n
      &&(encrypt||EVP_CIPHER_CTX_ctrl(ctx,EVP_CTRL_GCM_SET_TAG,16,tag)==1)
      &&EVP_CipherFinal_ex(ctx,out+z,&f)==1&&f==0
      &&(!encrypt||EVP_CIPHER_CTX_ctrl(ctx,EVP_CTRL_GCM_GET_TAG,16,tag)==1);
}
typedef struct {EVP_PKEY*key;} Exchange;
static void exchangeFree(Exchange*x){EVP_PKEY_free(x->key);x->key=0;}
static int exchangeInit(Exchange*x,B*mod){
    x->key=EVP_RSA_gen(2048);
    BIGNUM *n=0;
    int ok=x->key&&EVP_PKEY_get_bn_param(x->key,"n",&n)&&BN_bn2binpad(n,mod,256)==256;
    BN_free(n);return ok;
}
static int exchangeOpen(Exchange*x,B*box,B*plain){
    EVP_PKEY_CTX*c=EVP_PKEY_CTX_new(x->key,0);B buf[256];size_t n=sizeof(buf);
    int ok=c&&EVP_PKEY_decrypt_init(c)>0&&EVP_PKEY_CTX_set_rsa_padding(c,RSA_PKCS1_OAEP_PADDING)>0
     &&EVP_PKEY_CTX_set_rsa_oaep_md(c,EVP_sha256())>0&&EVP_PKEY_CTX_set_rsa_mgf1_md(c,EVP_sha256())>0
     &&EVP_PKEY_decrypt(c,buf,&n,box,256)>0&&n==32;
    if(ok)memcpy(plain,buf,32);OPENSSL_cleanse(buf,sizeof(buf));EVP_PKEY_CTX_free(c);return ok;
}
