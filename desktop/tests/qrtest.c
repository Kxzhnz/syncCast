#include <stdio.h>
#include "../qr.h"
int main(int argc,char**argv){
 if(argc!=2||!makeqr(argv[1]))return 1;
 for(int y=-4;y<37;y++)for(int v=0;v<6;v++)for(int x=-4;x<37;x++)
 for(int u=0;u<6;u++)putchar(x>=0&&x<33&&y>=0&&y<33&&qr[y][x]?0:255);
}
