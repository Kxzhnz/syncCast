// Fixed QR version 4-L. 33 modules + a four-module quiet zone on every side.
// Byte mode, one block, 80 data bytes and 20 error-correction bytes.
#define NQR 33
static int qr[NQR][NQR];
static unsigned char mul8(unsigned char a, unsigned char b){
    unsigned char r=0;
    while(b){if(b&1)r^=a; b>>=1; a=(a<<1)^((a&128)?0x1d:0);}
    return r;
}
static void finder(int cx,int cy,int size){
    for(int y=-size;y<=size;y++)for(int x=-size;x<=size;x++){
        if(cx+x<0||cx+x>=NQR||cy+y<0||cy+y>=NQR)continue;
        int dx=x<0?-x:x,dy=y<0?-y:y,d=dx>dy?dx:dy;
        qr[cy+y][cx+x]=(size==4)?(d!=2&&d!=4):(d!=1);
    }
}
static int makeqr(const char *s){
    unsigned char b[100]={0},g[21]={1};
    int n=0;
    while(s[n])if(++n>78)return 0;
    b[0]=64|(n>>4);b[1]=n<<4;
    for(int i=0;i<n;i++){b[i+1]|=((unsigned char)s[i])>>4;b[i+2]=s[i]<<4;}
    for(int i=n+2;i<80;i++)b[i]=(i-n)%2?17:236;
    int power=1;
    for(int i=0;i<20;i++){
        for(int j=i+1;j>0;j--)g[j]^=mul8(g[j-1],power);
        power=mul8(power,2);
    }
    for(int i=0;i<80;i++){
        int t=b[80]^b[i];
        for(int j=0;j<20;j++)b[j+80]=(j==19?0:b[81+j])^mul8(g[j+1],t);
    }
    for(int y=0;y<NQR;y++)for(int x=0;x<NQR;x++)qr[y][x]=-1;
    for(int i=0;i<NQR;i++)qr[6][i]=qr[i][6]=1-i%2;
    finder(3,3,4);finder(29,3,4);finder(3,29,4);finder(26,26,2);
    int fmt=0x77c4; // L, mask 0
    for(int i=0;i<15;i++){
        int v=(fmt>>i)&1;
        if(i<8)qr[i<6?i:i+1][8]=v;
        else qr[8][i==8?7:14-i]=v;
        if(i<8)qr[8][32-i]=v;
        else qr[18+i][8]=v;
    }
    qr[25][8]=1;
    int k=0,up=1;
    for(int col=32;col>0;col-=2){
        if(col==6)col--;
        for(int j=0;j<33;j++)for(int a=0;a<2;a++){
            int x=col-a,y=up?32-j:j;
            if(qr[y][x]>=0)continue;
            int bit=k<800?(b[k/8]>>(7-k%8))&1:0;
            qr[y][x]=bit^((x+y)%2==0);k++;
        }
        up=!up;
    }
    return k==807;
}
