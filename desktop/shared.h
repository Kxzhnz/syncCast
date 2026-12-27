// Access to the ring and all room settings is serialized by lock.
#define LIMIT 12
#define HISTORY 64
#define MAXLEN 3872
#define PORT 8766
typedef struct{int n; B data[MAXLEN];} Packet;
static Packet ring[HISTORY];
static U epoch,serial;
static int mode,master=65,lead=100,locked,roomId,online,playing;
static char address[64],secret[33];
static void stream(int m){
    enter(); mode=m; epoch++; serial=0; leave();
}
static void publish(const short *pcm,U rate,int frames,double due){
    enter();
    Packet *out=&ring[serial%HISTORY];
    out->n=20+4*frames;
    memcpy(out->data,&epoch,4);memcpy(out->data+4,&serial,4);
    memcpy(out->data+8,&due,8);memcpy(out->data+16,&rate,4);
    memcpy(out->data+20,pcm,frames*4);
    serial++;
    leave();
}
