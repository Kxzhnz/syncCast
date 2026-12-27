// Minimal Windows x64 declarations used by this portable host.
// Windows long and DWORD are 32 bits, even on x64.
typedef void *H;
typedef unsigned int U;
typedef unsigned long long Q;
typedef long long I;
typedef unsigned short W;
typedef unsigned char B;
typedef __WCHAR_TYPE__ WC;
typedef struct{int left,top,right,bottom;} Rect;
typedef struct{W family,port;U ip;char padding[8];} Addr;
typedef struct{char *name,**aliases;short type,len;char **list;} Hosts;
typedef struct{U style;I(*proc)(H,U,Q,I);int clsExtra,winExtra;H instance,icon,cursor,background;const WC *menu,*name;} Wnd;
typedef struct{U size;H owner,instance;const WC *filter;WC *custom;U maxCustom,index;WC *file;U maxFile;WC *title;U maxTitle;const WC *dir,*caption;U flags;W offset,extOffset;const WC *ext;I data;H hook;const WC *templ;H reserved;U reserved2,flagsEx;} FileDialog;
typedef struct{char *data;U size,recorded;Q user;volatile U flags;U loops;H next;Q reserved;} WaveHdr;
typedef struct __attribute__((packed)){W tag,ch;U hz,bytesSec;W align,bits,extra;} Format;
typedef struct{U a;W b,c;B d[8];} Guid;
_Static_assert(sizeof(Format)==18 && sizeof(WaveHdr)==48 && sizeof(FileDialog)==152 && sizeof(Wnd)==72,"Windows x64 required");
#define API(lib,ret,fn,args) extern ret fn args;
API(kernel32,void,ExitProcess,(U))
API(kernel32,H,GetModuleHandleW,(const WC*))
API(kernel32,H,CreateThread,(H,Q,U(*)(H),H,U,U*))
API(kernel32,int,CloseHandle,(H))
API(kernel32,U,WaitForSingleObject,(H,U))
API(kernel32,int,QueryPerformanceCounter,(Q*))
API(kernel32,int,QueryPerformanceFrequency,(Q*))
API(kernel32,void,Sleep,(U))
API(kernel32,void,InitializeCriticalSection,(H))
API(kernel32,void,EnterCriticalSection,(H))
API(kernel32,void,LeaveCriticalSection,(H))
API(user32,W,RegisterClassW,(Wnd*))
API(user32,H,CreateWindowExW,(U,const WC*,const WC*,U,int,int,int,int,H,H,H,H))
API(user32,I,DefWindowProcW,(H,U,Q,I))
API(user32,int,GetMessageW,(H,H,U,U))
API(user32,int,TranslateMessage,(H))
API(user32,I,DispatchMessageW,(H))
API(user32,H,LoadCursorW,(H,H))
API(user32,H,LoadIconW,(H,H))
API(user32,int,SetCursor,(H))
API(user32,Q,SetTimer,(H,Q,U,H))
API(user32,int,InvalidateRect,(H,Rect*,int))
API(user32,H,BeginPaint,(H,H))
API(user32,int,EndPaint,(H,H))
API(user32,int,FillRect,(H,Rect*,H))
API(user32,int,DrawTextW,(H,const WC*,int,Rect*,U))
API(user32,int,AdjustWindowRect,(Rect*,U,int))
API(user32,int,MessageBoxW,(H,const WC*,const WC*,U))
API(user32,void,PostQuitMessage,(int))
API(user32,int,GetSystemMetrics,(int))
API(gdi32,H,CreateCompatibleDC,(H))
API(gdi32,H,CreateCompatibleBitmap,(H,int,int))
API(gdi32,H,CreateSolidBrush,(U))
API(gdi32,H,CreateFontW,(int,int,int,int,int,U,U,U,U,U,U,U,U,const WC*))
API(gdi32,H,SelectObject,(H,H))
API(gdi32,int,DeleteObject,(H))
API(gdi32,int,DeleteDC,(H))
API(gdi32,int,SetBkMode,(H,int))
API(gdi32,U,SetTextColor,(H,U))
API(gdi32,int,BitBlt,(H,int,int,int,int,H,int,int,U))
API(gdi32,H,GetStockObject,(int))
API(gdi32,int,RoundRect,(H,int,int,int,int,int,int))
API(gdi32,int,Ellipse,(H,int,int,int,int))
API(comdlg32,int,GetOpenFileNameW,(FileDialog*))
API(ws2_32,int,WSAStartup,(W,H))
API(ws2_32,int,gethostname,(char*,int))
API(ws2_32,Hosts*,gethostbyname,(const char*))
API(ws2_32,Q,socket,(int,int,int))
API(ws2_32,int,bind,(Q,Addr*,int))
API(ws2_32,int,connect,(Q,Addr*,int))
API(ws2_32,int,getsockname,(Q,Addr*,int*))
API(ws2_32,int,listen,(Q,int))
API(ws2_32,Q,accept,(Q,Addr*,int*))
API(ws2_32,int,closesocket,(Q))
API(ws2_32,int,shutdown,(Q,int))
API(ws2_32,int,setsockopt,(Q,int,int,const void*,int))
API(ws2_32,int,recv,(Q,void*,int,int))
API(ws2_32,int,send,(Q,const void*,int,int))
API(ws2_32,int,ioctlsocket,(Q,U,U*))
API(ws2_32,int,WSAGetLastError,(void))
API(bcrypt,int,BCryptGenRandom,(H,B*,U,U))
API(bcrypt,int,BCryptOpenAlgorithmProvider,(H*,const WC*,const WC*,U))
API(bcrypt,int,BCryptCloseAlgorithmProvider,(H,U))
API(bcrypt,int,BCryptSetProperty,(H,const WC*,B*,U,U))
API(bcrypt,int,BCryptCreateHash,(H,H*,B*,U,B*,U,U))
API(bcrypt,int,BCryptHashData,(H,B*,U,U))
API(bcrypt,int,BCryptFinishHash,(H,B*,U,U))
API(bcrypt,int,BCryptDestroyHash,(H))
API(bcrypt,int,BCryptGenerateSymmetricKey,(H,H*,B*,U,B*,U,U))
API(bcrypt,int,BCryptGenerateKeyPair,(H,H*,U,U))
API(bcrypt,int,BCryptFinalizeKeyPair,(H,U))
API(bcrypt,int,BCryptExportKey,(H,H,const WC*,B*,U,U*,U))
API(bcrypt,int,BCryptDestroyKey,(H))
API(bcrypt,int,BCryptEncrypt,(H,B*,U,H,B*,U,B*,U,U*,U))
API(bcrypt,int,BCryptDecrypt,(H,B*,U,H,B*,U,B*,U,U*,U))
API(crypt32,int,CryptHashCertificate,(Q,U,U,const B*,U,B*,U*))
API(crypt32,int,CryptBinaryToStringA,(const B*,U,U,char*,U*))
API(winmm,U,timeBeginPeriod,(U))
API(winmm,U,timeEndPeriod,(U))
API(winmm,U,waveOutOpen,(H*,U,const Format*,Q,Q,U))
API(winmm,U,waveOutPrepareHeader,(H,WaveHdr*,U))
API(winmm,U,waveOutUnprepareHeader,(H,WaveHdr*,U))
API(winmm,U,waveOutPause,(H))
API(winmm,U,waveOutWrite,(H,WaveHdr*,U))
API(winmm,U,waveOutRestart,(H))
API(winmm,U,waveOutReset,(H))
API(winmm,U,waveOutClose,(H))
API(winmm,U,waveOutGetPosition,(H,H,U))
API(ole32,int,CoInitializeEx,(H,U))
API(ole32,void,CoUninitialize,(void))
API(ole32,int,CoCreateInstance,(const Guid*,H,U,const Guid*,H*))
API(ole32,void,CoTaskMemFree,(H))
API(mfplat,int,MFStartup,(U,U))
API(mfplat,int,MFShutdown,(void))
API(mfplat,int,MFCreateMediaType,(H*))
API(mfplat,int,MFCreateWaveFormatExFromMFMediaType,(H,Format**,U*,U))
API(mfreadwrite,int,MFCreateSourceReaderFromURL,(const WC*,H,H*))
API(msvcrt,void*,memcpy,(void*,const void*,Q))
API(msvcrt,void*,memset,(void*,int,Q))
API(msvcrt,int,memcmp,(const void*,const void*,Q))
API(msvcrt,Q,strlen,(const char*))
API(msvcrt,int,strcmp,(const char*,const char*))
API(msvcrt,int,strncmp,(const char*,const char*,Q))
API(msvcrt,char*,strstr,(const char*,const char*))
API(msvcrt,char*,strchr,(const char*,int))
API(msvcrt,int,sprintf,(char*,const char*,...))
API(msvcrt,double,sin,(double))
#undef API
static Q freq;
static double now(void){Q x;QueryPerformanceCounter(&x);return (double)x*1000.0/(double)freq;}
static Q lock[6];
static void enter(void){EnterCriticalSection(lock);}
static void leave(void){LeaveCriticalSection(lock);}
static int wsAccept(const char *in,int n,char *out){
    B hash[20]; U count=20,capacity=48;
    return CryptHashCertificate(0,0x8004,0,(const B*)in,n,hash,&count)&&
        CryptBinaryToStringA(hash,count,0x40000001,out,&capacity);
}
#define BAD (~(Q)0)
static int avail(Q fd){
    U count=0;
    if(ioctlsocket(fd,0x4004667f,&count))return -1;
    return (int)count;
}
