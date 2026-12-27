// SyncCast Desktop 0.5, portable Win64 GUI. All phone assets live in the EXE.
/*
 * SyncCast
 * Copyright (C) 2026 Kishan K S
 *
 * SPDX-License-Identifier: GPL-3.0-only
 */
#include "win.h"
#include "qr.h"
#include "shared.h"
#include "crypto_win.h"
#include "secure.h"
#include "server.h"
#include "lan.h"
#include "audio.h"
#define RGB(n) (((n)>>16)|((n)&0xff00)|(((n)&255)<<16))
#define NIGHT RGB(0x10151c)
#define PANEL RGB(0x19212b)
#define WELL RGB(0x222e3b)
#define MINT RGB(0xbdfa86)
#define TEXT RGB(0xf4f7fb)
#define MUTED RGB(0xa8b7c8)
#define WARN RGB(0xffc59a)
#define WIDTH 942
#define HEIGHT 610
static H window,dc,font[6];
static const WC *song;
static U shown[3];
static int scroll,profile=1;
static void shape(int x,int y,int w,int h,U color,int radius){
    H brush=CreateSolidBrush(color);
    H old=SelectObject(dc,brush);
    if(radius)RoundRect(dc,x,y,x+w,y+h,radius,radius);
    else {Rect r={x,y,x+w,y+h};FillRect(dc,&r,brush);}
    SelectObject(dc,old);DeleteObject(brush);
}
static void text(int x,int y,int w,int h,int size,U color,const WC *s,int center){
    Rect r={x,y,x+w,y+h};
    SelectObject(dc,font[size]);SetTextColor(dc,color);
    DrawTextW(dc,s,-1,&r,4|32|2048|32768|(center?1:0));
}
static void ascii(int x,int y,int w,int h,int size,U color,const char*s,int center){
    WC buf[200];int n=0;
    for(;s[n]&&n<199;n++)buf[n]=(B)s[n];
    buf[n]=0;text(x,y,w,h,size,color,buf,center);
}
static void btn(int x,int y,int w,int h,const WC*s,int style){
    shape(x,y,w,h,style==1?MINT:style==2?RGB(0x3a2931):WELL,16);
    text(x,y,w,h,2,style==1?NIGHT:style==2?RGB(0xffbcae):style==3?MUTED:TEXT,s,1);
}
static void paint(H win){
    Q ps[14]={0};
    H dst=BeginPaint(win,ps);
    dc=CreateCompatibleDC(dst);
    H bitmap=CreateCompatibleBitmap(dst,WIDTH,HEIGHT);
    H orig=SelectObject(dc,bitmap);
    SelectObject(dc,GetStockObject(8));SetBkMode(dc,1);
    shape(0,0,WIDTH,HEIGHT,NIGHT,0);
    enter();
    char buf[180],ip[24]="No local IPv4";
    if(ipCount)formatIP(ip,ips[selected]);
    for(int j=0;j<5;j++){
        int size=j==2?34:(j%2?22:10);
        shape(28+j*7,40-size/2,4,size,MINT,4);
    }
    text(73,17,176,44,4,TEXT,L"SyncCast",0);
    text(218,23,170,35,0,MUTED,L"DESKTOP    /    0.5",0);
    text(460,22,271,36,1,online?MINT:MUTED,online?L"Party active   /   Private Wi-Fi only":L"Ready   /   Offline until you start",0);
    btn(746,16,168,46,online?L"End party":L"Start party",online?2:1);
    shape(28,84,532,296,PANEL,30);
    text(50,101,330,24,0,MUTED,L"01    /    SOURCE",0);
    text(50,132,479,42,4,TEXT,!online?L"Bring your phones.":!playing?L"Choose what to play":job==1?L"Sound check":job==2?song:L"Windows output",0);
    text(50,178,488,26,1,job==3&&playing?WARN:MUTED,
        !online?L"Start a party, then scan the code on each phone.":
        playing?(job==3?L"Sharing all PC sound. Original laptop audio plays first.":L"Sending 10 ms blocks over your local Wi-Fi."):
        L"Choose a file for shared playback on the laptop and phones.",0);
    int style=online?0:3;
    btn(50,218,122,42,L"Test clicks",playing&&job==1?1:style);
    btn(182,218,116,42,L"Play file",playing&&job==2?1:style);
    btn(308,218,116,42,L"PC audio",playing&&job==3?1:style);
    btn(434,218,102,42,L"Stop",playing?2:3);
    text(50,279,152,36,1,TEXT,L"Stream volume",0);
    shape(188,293,271,7,WELL,7);
    shape(188,293,271*master/100,7,MINT,7);
    shape(182+271*master/100,287,18,18,MINT,18);
    sprintf(buf,"%d%%",master);ascii(470,277,70,38,2,TEXT,buf,1);
    text(50,328,178,30,1,MUTED,L"Laptop  /  file & test",0);
    btn(236,324,110,36,localMute?L"Muted":L"Sound on",localMute?2:0);
    text(362,328,171,29,0,MUTED,L"Use low volume first",0);
    shape(28,396,532,170,PANEL,30);
    text(50,412,356,25,0,MUTED,L"02    /    PLAYBACK BUFFER",0);
    btn(50,448,153,42,L"Safe   240 ms",profile==0);
    btn(213,448,153,42,L"Party   100 ms",profile==1);
    btn(376,448,160,42,L"Fast   60 ms",profile==2);
    text(50,501,491,24,1,MUTED,playing?L"Stop playback to change the buffer.":profile==2?L"Fast needs steady Wi-Fi. Switch to Party if audio breaks up.":L"Use Party first. If sound skips, switch to Safe.",0);
    text(50,528,487,23,0,MUTED,L"Buffer time is separate from the gap between speakers.",0);
    shape(578,84,336,482,PANEL,30);
    text(598,98,300,28,0,MUTED,L"03    /    JOIN THE ROOM",0);
    if(online&&!locked){
        shape(643,135,205,205,RGB(0xffffff),0);
        for(int row=0;row<33;row++)for(int col=0;col<33;col++)if(qr[row][col])
            shape(663+col*5,155+row*5,5,5,RGB(0x10151c),0);
        sprintf(buf,"http://%s/",address);
        ascii(589,345,314,24,2,TEXT,buf,1);
        ascii(589,371,314,23,0,MINT,secret,1);
    }else{
        shape(605,142,282,190,WELL,20);
        for(int i=0;i<17;i++){
            int h=14+((i*7+i*i*5)%10)*8;
            shape(636+i*13,232-h/2,6,h,RGB(0x92b6aa),6);
        }
        text(596,344,300,24,2,TEXT,locked&&online?L"Room locked":L"QR appears when you start",1);
        text(595,370,302,25,1,MUTED,online?L"Unlock to allow new connections":L"Use the same Wi-Fi on all devices",1);
    }
    int count=0,waiting=0;
    for(int i=0;i<SLOTS;i++){
        count+=clients[i].joined;
        waiting+=clients[i].pending==1;
    }
    sprintf(buf,"%d connected   /   %d waiting",count,waiting);
    ascii(596,409,213,35,2,TEXT,buf,0);
    btn(812,408,82,35,locked&&online?L"Unlock":L"Lock",style);
    count+=waiting;
    if(!count)text(600,458,290,54,1,MUTED,online?L"Check the request # on the phone.":L"No devices connected",0);
    int seen=0,rendered=0;
    if(scroll>=count)scroll=0;
    memset(shown,0,sizeof(shown));
    for(int pass=0;pass<2;pass++)for(int i=0;i<SLOTS;i++){
        Peer *p=clients+i;
        if(!(pass?p->joined:p->pending==1)||seen++<scroll||rendered>=3)continue;
        shown[rendered]=p->request;
        int y=449+rendered++*27;
        sprintf(buf,"#%u  %.15s",p->request,p->name);
        ascii(595,y,145,25,1,pass?TEXT:WARN,buf,0);
        if(!pass){
            btn(741,y,73,25,L"Allow",1);
            btn(820,y,75,25,L"Deny",2);
        }else{
            sprintf(buf,"%d late",p->late);
            ascii(741,y,73,25,0,p->late?WARN:MINT,buf,1);
            btn(820,y,75,25,L"Remove",2);
        }
    }
    if(count>3)text(596,530,301,29,0,MINT,L"Next speakers   ›",1);
    sprintf(buf,"%s  :  %u",ip,PORT);
    ascii(28,573,183,31,1,MUTED,buf,0);
    if(!online)btn(210,573,146,30,ipCount>1?L"Next adapter":L"Refresh Wi-Fi",0);
    text(380,573,530,31,0,MUTED,L"Encrypted messages   /   HTTP page untrusted: private Wi-Fi only",0);
    leave();
    BitBlt(dst,0,0,WIDTH,HEIGHT,dc,0,0,0xcc0020);
    SelectObject(dc,orig);DeleteObject(bitmap);DeleteDC(dc);EndPaint(win,ps);
}
static void alert(const WC*s){MessageBoxW(window,s,L"SyncCast",48);}
static void click(int x,int y){
    if(x>=746&&x<914&&y>=16&&y<62){
        if(online){stopAudio();endRoom();return;}
        if(!ipCount)enumerate();
        if(!ipCount){alert(L"Connect to home Wi-Fi and click Refresh Wi-Fi.");return;}
        if(!beginRoom())alert(L"Could not open TCP 8766. Close older SyncCast sessions, check the selected adapter and try again.");
        return;
    }
    if(!online&&x>=210&&x<356&&y>=573){if(ipCount>1)selected=(selected+1)%ipCount;else enumerate();return;}
    if(x>=50&&x<=536&&y>=448&&y<=490&&!playing){
        profile=x<208?0:x<371?1:2;
        lead=profile==0?240:profile==1?100:60;
    }
    if(y>=277&&y<=318&&x>=182&&x<=466){
        int v=(x-188+1)*100/271;
        enter();master=v<0?0:v>100?100:v;leave();
    }
    if(x>=236&&x<346&&y>=324&&y<=360)localMute=!localMute;
    if(!online)return;
    if(x>=812&&x<894&&y>=408&&y<=443){enter();if(locked)locked=0;else lockRoom();leave();}
    if(y>=449&&y<530&&(y-449)%27<25&&((x>=741&&x<814)||(x>=820&&x<895))){
        U id=shown[(y-449)/27];
        if(!id)return;
        if(x<814){
            int pending=0;enter();
            for(int i=0;i<SLOTS;i++)if(clients[i].request==id && clients[i].pending==1)pending=1;
            leave();if(!pending)return;
            char msg[140];WC prompt[140];
            int n=sprintf(msg,"Allow request #%u to hear this room? Only accept if the phone shows #%u.",id,id);
            for(int i=0;i<=n;i++)prompt[i]=msg[i];
            if(MessageBoxW(window,prompt,L"Confirm phone",0x134)!=6)return;
        }
        enter();decide(id,x<814);leave();return;
    }
    if(x>=590&&y>=530&&y<=560)scroll+=3;
    if(x<50||x>=536||y<218||y>=260)return;
    if(x<172)startAudio(1);
    else if(x>=182&&x<298){
        stopAudio();
        FileDialog d={0};d.size=sizeof(d);d.owner=window;d.file=filePath;filePath[0]=0;
        d.maxFile=2048;d.flags=0x8100c;
        d.filter=L"Local audio (MP3, WAV, M4A, FLAC)\0*.mp3;*.wav;*.m4a;*.flac\0\0";
        if(GetOpenFileNameW(&d)){song=filePath+d.offset;startAudio(2);}
    }else if(x>=308&&x<424){
        if(MessageBoxW(window,L"Send all sound from the default Windows output to the room, including alerts and calls? Use only permitted, non-sensitive audio. Laptop playback can lead the phones. Click Stop to finish.",L"Share Windows audio",0x134)==6)startAudio(3);
    }else if(x>=434)stopAudio();
}
static I procedure(H h,U msg,Q key,I l){
    if(msg==15){paint(h);return 0;}
    if(msg==20)return 1;
    if(msg==0x201||msg==0x200){
        int x=(short)l,y=(short)(l>>16);
        if(msg==0x201||((key&1)&&x>=182&&x<=466&&y>=277&&y<=318)){
            click(x,y);InvalidateRect(h,0,0);
        }
        return 0;
    }
    if(msg==0x100&&key==27){stopAudio();return 0;}
    if(msg==275){
        enter();int error=errorCode;errorCode=0;leave();
        if(error)alert(error==1?L"Cannot decode this track. Try a local stereo PCM WAV or MP3 file.":error==2?L"Windows playback failed. Check your default output device.":error==3?L"Could not capture the default audio device. Check the output, then try again.":error==4?L"Try a 44.1 or 48 kHz stereo device or file.":L"Could not start the audio worker.");
        InvalidateRect(h,0,0);return 0;
    }
    if(msg==2){stopAudio();endRoom();PostQuitMessage(0);return 0;}
    return DefWindowProcW(h,msg,key,l);
}
void entry(void){
    Q wsa[80],msg[12];
    if(WSAStartup(0x202,wsa)||!QueryPerformanceFrequency(&freq)){alert(L"Windows networking is unavailable.");ExitProcess(1);}
    if(!cryptoSelfTest()){alert(L"Windows cryptography self-test failed. No room was opened.");ExitProcess(4);}
    InitializeCriticalSection(lock);enumerate();
    for(int i=0;i<5;i++)font[i]=CreateFontW(-(i==0?13:i==1?15:i==2?16:i==3?20:28),0,0,0,i==1?400:600,0,0,0,1,0,0,5,0,L"Segoe UI");
    Wnd w={0};w.instance=GetModuleHandleW(0);w.name=L"SyncCastDesktop05";w.proc=procedure;
    w.cursor=LoadCursorW(0,(H)32512);w.icon=LoadIconW(0,(H)32512);
    if(!RegisterClassW(&w))ExitProcess(2);
    Rect r={0,0,WIDTH,HEIGHT};
    U style=0x10ca0000;
    AdjustWindowRect(&r,style,0);
    int width=r.right-r.left,height=r.bottom-r.top;
    window=CreateWindowExW(0,w.name,L"SyncCast   /   Desktop 0.5",style,(GetSystemMetrics(0)-width)/2,
            (GetSystemMetrics(1)-height)/2,width,height,0,0,w.instance,0);
    if(!window){alert(L"Cannot create the desktop window.");ExitProcess(3);}
    SetTimer(window,1,500,0);
    while(GetMessageW(msg,0,0,0)>0){TranslateMessage(msg);DispatchMessageW(msg);}
    ExitProcess(0);
}
