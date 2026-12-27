static U ips[20],ipCount,selected;
static Q listener=BAD;
static int serving;
static void formatIP(char *s,U ip){
    B *b=(B*)&ip;
    sprintf(s,"%u.%u.%u.%u",b[0],b[1],b[2],b[3]);
}
static void addIP(U ip){
    B *b=(B*)&ip;
    if(!(b[0]==10||(b[0]==192&&b[1]==168)||(b[0]==172&&b[1]>=16&&b[1]<32)||(b[0]==169&&b[1]==254)))return;
    for(U i=0;i<ipCount;i++)if(ips[i]==ip)return;
    if(ipCount<20)ips[ipCount++]=ip;
}
static void enumerate(void){
    ipCount=selected=0;
    Q s=socket(2,2,17);
    Addr target={2,0x5000,0x010200c0,{0}};
    int n=sizeof(target);
    if(s!=BAD){
        if(!connect(s,&target,n)&&!getsockname(s,&target,&n))addIP(target.ip);
        closesocket(s);
    }
    char hostname[256];
    if(!gethostname(hostname,256)){
        Hosts *h=gethostbyname(hostname);
        if(h&&h->type==2&&h->len==4)
            for(int i=0;h->list[i];i++)addIP(*(U*)h->list[i]);
    }
}
static U clientThread(H arg){
    Peer *p=arg;
    int timeout=3500,yes=1;
    setsockopt(p->fd,6,1,&yes,4);
    setsockopt(p->fd,65535,0x1006,&timeout,4);
    setsockopt(p->fd,65535,0x1005,&timeout,4);
    speaker(p);
    enter();closesocket(p->fd);p->busy=p->joined=p->pending=0;leave();
    return 0;
}
static U serverThread(H arg){
    Q srv=(Q)arg;
    while(1){
        Addr from;int n=sizeof(from);
        Q fd=accept(srv,&from,&n);
        if(fd==BAD)break;
        enter();
        Peer *p=0;
        if(online && listener==srv)
            for(int i=0;i<SLOTS;i++)if(!clients[i].busy){p=&clients[i];break;}
        if(p){
            p->request=0;p->busy=1;p->fd=fd;p->room=roomId;p->late=0;
            formatIP(p->ip,from.ip);
            H th=CreateThread(0,0,clientThread,p,0,0);
            if(th)CloseHandle(th);
            else {p->busy=0;closesocket(fd);}
        }else closesocket(fd);
        leave();
    }
    enter();serving=0;leave();
    return 0;
}
static int beginRoom(void){
    enter();int pending=serving;leave();
    if(pending||!ipCount)return 0;
    B rnd[16];
    if(BCryptGenRandom(0,rnd,sizeof(rnd),2))return 0;
    Q fd=socket(2,1,6);
    if(fd==BAD)return 0;
    int yes=1;
    setsockopt(fd,65535,~4,&yes,4);
    Addr a={2,(PORT>>8)|((PORT&255)<<8),ips[selected],{0}};
    if(bind(fd,&a,sizeof(a))||listen(fd,20)){closesocket(fd);return 0;}
    char link[120],ip[24];
    formatIP(ip,a.ip);
    enter();
    sprintf(address,"%s:%d",ip,PORT);
    for(int i=0;i<16;i++)sprintf(secret+2*i,"%02x",rnd[i]);
    sprintf(link,"http://%s/#%s",address,secret);
    makeqr(link);
    fails=0;locked=0;online=1;roomId++;listener=fd;serving=1;
    H th=CreateThread(0,0,serverThread,(H)fd,0,0);
    if(th)CloseHandle(th);
    else {online=serving=0;listener=BAD;closesocket(fd);}
    leave();
    return th!=0;
}
static void endRoom(void){
    enter();online=0;wipe(secret,sizeof(secret));
    if(listener!=BAD)closesocket(listener);
    listener=BAD;
    for(int i=0;i<SLOTS;i++)if(clients[i].busy)shutdown(clients[i].fd,2);
    leave();
}
