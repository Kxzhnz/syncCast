// Media Foundation decodes local files. WASAPI reads the current Windows output.
// COM slots follow IMFSourceReader, IMFSample, IMFMediaBuffer and IAudioClient.
typedef int (*Method)(H,...);
#define CALL(o,i,...) ((*(Method**)(o))[i])((o),##__VA_ARGS__)
#define RELEASE(o) do{if(o){CALL(o,2);(o)=0;}}while(0)
#define FIRST_AUDIO 0xfffffffdU
#define CHECK(x) do{if((int)(x)<0)goto done;}while(0)
static WC filePath[2048];
static volatile int stopFlag,localMute;
static int job,errorCode;
static H soundThread;
static const Guid majorKey={0x48eba18e,0xf8c9,0x4687,{0xbf,0x11,0x0a,0x74,0xc9,0xf9,0x6a,0x8f}};
static const Guid subtypeKey={0xf7e34c9a,0x42e8,0x4714,{0xb7,0x4b,0xcb,0x29,0xd7,0x2c,0x35,0xe5}};
static const Guid mediaAudio={0x73647561,0,16,{128,0,0,0xaa,0,0x38,0x9b,0x71}};
static const Guid rawPCM={1,0,16,{128,0,0,0xaa,0,0x38,0x9b,0x71}};
static const Guid clsMM={0xbcde0395,0xe52f,0x467c,{0x8e,0x3d,0xc4,0x57,0x92,0x91,0x69,0x2e}};
static const Guid iidMM={0xa95664d2,0x9614,0x4f35,{0xa7,0x46,0xde,0x8d,0xb6,0x36,0x17,0xe6}};
static const Guid iidClient={0x1cb9ad4c,0xdbfa,0x4c32,{0xb1,0x78,0xc2,0xf5,0x68,0xa7,3,0xb2}};
static const Guid iidCapture={0xc8adbd64,0xe71e,0x48a0,{0xa4,0xde,0x18,0x5c,0x39,0x5c,0xd3,0x17}};
static short pcm[1920],storage[48][1920];
static WaveHdr headers[48];
static int valid(Format *f){
    if(!f||!f->ch||f->ch>16||f->hz<8000||f->hz>96000||f->hz%100)return 0;
    if(f->align!=f->ch*f->bits/8)return 0;
    int tag=f->tag;
    if(tag==65534 && f->extra>=22)tag=*(W*)((B*)f+24);
    return (tag==1&&(f->bits==16||f->bits==24||f->bits==32))||(tag==3&&f->bits==32);
}
static short sample(const B *s,Format *f){
    int tag=f->tag==65534?*(W*)((B*)f+24):f->tag;
    if(tag==3){
        float v;memcpy(&v,s,4);
        return v>=1?32767:v<=-1?-32768:(short)(v*32767);
    }
    int k=f->bits/8;
    return (short)(s[k-2]|(s[k-1]<<8));
}
static void stereo(short *out,const B *data,Format *f){
    out[0]=sample(data,f);
    out[1]=f->ch>1?sample(data+f->bits/8,f):out[0];
}
static int loopback(void){
    H mm=0,device=0,audio=0,capture=0;
    Format *f=0;
    int status=3,started=0;
    CHECK(CoCreateInstance(&clsMM,0,23,&iidMM,&mm));
    CHECK(CALL(mm,4,0,0,&device));
    CHECK(CALL(device,3,&iidClient,23,(H)0,&audio));
    CHECK(CALL(audio,8,&f));
    if(!valid(f)){status=4;goto done;}
    CHECK(CALL(audio,3,0,0x20000,(I)500000,(I)0,f,(H)0));
    CHECK(CALL(audio,14,&iidCapture,&capture));
    CHECK(CALL(audio,10));started=1;
    stream(3);
    int count=0,frames=f->hz/100;
    double due=0;
    while(!stopFlag){
        U n=0,flags=0;B *src=0;
        CHECK(CALL(capture,5,&n));
        if(!n){Sleep(2);continue;}
        CHECK(CALL(capture,3,&src,&n,&flags,(Q*)0,(Q*)0));
        if((flags&1)||due<now()+lead-35||due>now()+lead+80){
            due=now()+lead;count=0;
        }
        for(U i=0;i<n;i++){
            if((flags&2)||!src)pcm[count*2]=pcm[count*2+1]=0;
            else stereo(pcm+2*count,src+i*f->align,f);
            if(++count==frames){
                publish(pcm,f->hz,frames,due);
                count=0;due+=10;
            }
        }
        CHECK(CALL(capture,4,n));
    }
    status=0;
done:
    if(started)CALL(audio,11);
    RELEASE(capture);RELEASE(audio);RELEASE(device);RELEASE(mm);
    if(f)CoTaskMemFree(f);
    return status;
}
typedef struct{H reader,buffer;B *data;U len,pos;int eof;} Decoder;
static void clearBuffer(Decoder*d){
    if(d->data)CALL(d->buffer,4);
    d->data=0;d->len=d->pos=0;RELEASE(d->buffer);
}
static int loadSample(Decoder *d){
    clearBuffer(d);
    while(!stopFlag){
        H sound=0;U flags=0,which=0;I ts=0;
        if(d->eof)return 0;
        if(CALL(d->reader,9,FIRST_AUDIO,0,&which,&flags,&ts,&sound)<0)return -1;
        if(flags&0x21){RELEASE(sound);return -1;}
        if(flags&2)d->eof=1;
        if(!sound)continue;
        int hr=CALL(sound,41,&d->buffer);
        RELEASE(sound);
        if(hr<0||CALL(d->buffer,3,&d->data,(U*)0,&d->len)<0)return -1;
        if(d->len)return 1;
        clearBuffer(d);
    }
    return 0;
}
static int readBlock(Decoder*d,Format *f,int frames){
    memset(pcm,0,4*frames);
    for(int i=0;i<frames;i++){
        if(d->len-d->pos<f->align){
            int r=loadSample(d);
            if(r<0)return -1;
            if(!r)return i>0;
            if(d->len<f->align)return -1;
        }
        stereo(pcm+2*i,d->data+d->pos,f);
        d->pos+=f->align;
    }
    return 1;
}
static int localAudio(int test){
    H want=0,actual=0,out=0;
    Decoder d={0};Format *fmt=0;
    U rate=48000,sz=0;
    int status=1,prepared=0,mf=0;
    if(!test){
        CHECK(MFStartup(0x20070,0));mf=1;
        CHECK(MFCreateSourceReaderFromURL(filePath,0,&d.reader));
        CHECK(MFCreateMediaType(&want));
        CHECK(CALL(want,24,&majorKey,&mediaAudio));
        CHECK(CALL(want,24,&subtypeKey,&rawPCM));
        CHECK(CALL(d.reader,7,FIRST_AUDIO,(U*)0,want));
        CHECK(CALL(d.reader,6,FIRST_AUDIO,&actual));
        CHECK(MFCreateWaveFormatExFromMFMediaType(actual,&fmt,&sz,0));
        if(!valid(fmt)){status=4;goto done;}
        rate=fmt->hz;
    }
    Format f={1,2,rate,rate*4,4,16,0};
    int frames=rate/100;
    status=2;
    if(waveOutOpen(&out,~0U,&f,0,0,0))goto done;
    if(waveOutPause(out))goto done;
    memset(headers,0,sizeof(headers));
    for(int i=0;i<48;i++){
        headers[i].data=(char*)storage[i];headers[i].size=frames*4;
        if(waveOutPrepareHeader(out,headers+i,sizeof(WaveHdr)))goto done;
        prepared++;
    }
    stream(test?1:2);
    double start=0,due=0;
    int restarted=0; U seq=0;
    while(!stopFlag){
        if(seq && !restarted && now()>=start){
            if(waveOutRestart(out))goto done;
            restarted=1;
        }
        if(seq && now()<due-lead){Sleep(1);continue;}
        int idx=seq%48;
        if(headers[idx].flags&16){Sleep(1);continue;}
        if(test){
            memset(pcm,0,frames*4);
            if(seq%100==0)for(int i=0;i<frames;i++){
                double a=(double)i/frames;
                double env=sin(a*3.14159265);
                pcm[i*2]=pcm[i*2+1]=(short)(13500*env*env*sin(a*(53+47*a)));
            }
        }else{
            int ok=readBlock(&d,fmt,frames);
            if(ok<0){status=1;goto done;}
            if(!ok)break;
        }
        if(!seq)start=due=now()+lead;
        // Track the audio device's sample cursor, in small steps to reject jitter.
        if(restarted && seq%10==0){
            U pos[3]={2,0,0};
            if(!waveOutGetPosition(out,pos,sizeof(pos))&&pos[0]==2){
                double delta=now()+((double)seq*frames-pos[1])*1000.0/rate-due;
                due+=delta>0.12?0.12:delta<-.12?-.12:delta;
            }
        }
        enter();int gain=localMute?0:master;leave();
        for(int i=0;i<frames*2;i++)storage[idx][i]=(short)(pcm[i]*gain/100);
        if(waveOutWrite(out,headers+idx,sizeof(WaveHdr)))goto done;
        publish(pcm,rate,frames,due);due+=10;seq++;
    }
    if(!seq&&!stopFlag){status=1;goto done;}
    if(!restarted&&!stopFlag){while(now()<start&&!stopFlag)Sleep(1);waveOutRestart(out);}
    while(!stopFlag && now()<due+250)Sleep(5);
    status=0;
done:
    if(out){
        waveOutReset(out);
        for(int i=0;i<prepared;i++)waveOutUnprepareHeader(out,headers+i,sizeof(WaveHdr));
        waveOutClose(out);
    }
    clearBuffer(&d);RELEASE(actual);RELEASE(want);RELEASE(d.reader);
    if(fmt)CoTaskMemFree(fmt);
    if(mf)MFShutdown();
    return status;
}
static U audioWorker(H arg){
    int init=CoInitializeEx(0,0);
    timeBeginPeriod(1);
    int err=init<0?5:job==3?loopback():localAudio(job==1);
    timeEndPeriod(1);
    if(init>=0)CoUninitialize();
    stream(0);
    enter();playing=0;errorCode=stopFlag?0:err;leave();
    return 0;
}
static void stopAudio(void){
    stopFlag=1;
    if(soundThread){
        WaitForSingleObject(soundThread,0xffffffffU);
        CloseHandle(soundThread);soundThread=0;
    }
}
static void startAudio(int what){
    stopAudio();stopFlag=0;
    job=what;errorCode=0;playing=1;
    soundThread=CreateThread(0,0,audioWorker,0,0,0);
    if(!soundThread){playing=0;errorCode=5;}
}
