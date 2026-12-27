/* omxdec: decodifica H.264 (Annex-B) con la VPU de MediaTek desde Alpine/musl.
 * Carga libMtkOmxCore.so (bionic) con android_dlopen de libhybris y habla OMX IL directo
 * con OMX.MTK.VIDEO.DECODER.AVC; sin stagefright ni binder.
 *   uso: omxdec entrada.h264 ANCHO ALTO salida.yuv|-  [max_frames]
 * Compilar (en el chroot): gcc -O2 -o omxdec omxdec.c -L/opt/hybris/lib -lhybris-common -ldl -lpthread
 * Cabeceras OMX propias minimas (layout del estandar OMX IL 1.1, ABI ARM de 32 bits). */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <dlfcn.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <sys/resource.h>
#include <signal.h>
#include <ucontext.h>
#include <sys/syscall.h>
typedef uint32_t U32; typedef int32_t S32; typedef uint8_t U8;
typedef union { struct { U8 maj, min, rev, step; } s; U32 v; } VER;
typedef struct BH { U32 nSize; VER nVersion; U8 *pBuffer; U32 nAllocLen, nFilledLen, nOffset;
  void *pAppPrivate, *pPlatformPrivate, *pInputPortPrivate, *pOutputPortPrivate, *hMarkTargetComponent, *pMarkData;
  U32 nTickCount; int64_t nTimeStamp; U32 nFlags, nOutputPortIndex, nInputPortIndex; } BH;
typedef struct { U32 nSize; VER nVersion; U32 nPortIndex, eDir, nBufferCountActual, nBufferCountMin, nBufferSize;
  S32 bEnabled, bPopulated, eDomain;
  struct { char *cMIMEType; void *pNativeRender; U32 nFrameWidth, nFrameHeight; S32 nStride; U32 nSliceHeight, nBitrate, xFramerate;
    S32 bFlagErrorConcealment; U32 eCompressionFormat, eColorFormat; void *pNativeWindow; } v;
  S32 bBuffersContiguous; U32 nBufferAlignment; } PORTDEF;
typedef struct { U32 nSize; VER nVersion; U32 nPortIndex, nIndex, eCompressionFormat, eColorFormat, xFramerate; } PORTFMT;
typedef struct COMP { U32 nSize; VER nVersion; void *priv, *app;
  U32 (*GetComponentVersion)(void*,char*,void*,void*,void*);
  U32 (*SendCommand)(void*,U32,U32,void*);
  U32 (*GetParameter)(void*,U32,void*);
  U32 (*SetParameter)(void*,U32,void*);
  U32 (*GetConfig)(void*,U32,void*);
  U32 (*SetConfig)(void*,U32,void*);
  U32 (*GetExtensionIndex)(void*,char*,U32*);
  U32 (*GetState)(void*,U32*);
  U32 (*Tunnel)(void*,U32,void*,U32,void*);
  U32 (*UseBuffer)(void*,BH**,U32,void*,U32,U8*);
  U32 (*AllocateBuffer)(void*,BH**,U32,void*,U32);
  U32 (*FreeBuffer)(void*,U32,BH*);
  U32 (*EmptyThisBuffer)(void*,BH*);
  U32 (*FillThisBuffer)(void*,BH*);
  U32 (*SetCallbacks)(void*,void*,void*);
  U32 (*Deinit)(void*);
} COMP;
typedef struct { U32 (*Event)(void*,void*,U32,U32,U32,void*); U32 (*Empty)(void*,void*,BH*); U32 (*Fill)(void*,void*,BH*); } CB;
#define IDX_PORTDEF 0x02000001
#define IDX_VIDFMT  0x06000001
enum { CMD_STATE=0, CMD_FLUSH, CMD_PDIS, CMD_PEN };
enum { ST_LOADED=1, ST_IDLE=2, ST_EXEC=3 };
enum { EV_CMD=0, EV_ERR=1, EV_MARK=2, EV_PSC=3, EV_FLAG=4 };
#define F_EOS 1
#define MAXB 32
extern void *android_dlopen(const char*,int); extern void *android_dlsym(void*,const char*);

static pthread_mutex_t mu=PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cv=PTHREAD_COND_INITIALIZER;
static BH *freein[MAXB]; static int nfreein; static BH *doneout[MAXB]; static int ndoneout;
static int cmdok, psc, errs, gotEOS; static U32 lastcmd, lastparam;
static int verbose=2;
static double now(){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static U32 on_ev(void*h,void*a,U32 e,U32 d1,U32 d2,void*x){
  pthread_mutex_lock(&mu);
  if(e==EV_CMD){cmdok++;lastcmd=d1;lastparam=d2;} else if(e==EV_PSC){psc++;} else if(e==EV_ERR){errs++;}
  if(verbose)fprintf(stderr,"  [evento] %u d1=0x%x d2=0x%x\n",e,d1,d2);
  pthread_cond_broadcast(&cv); pthread_mutex_unlock(&mu); return 0;}
static U32 on_empty(void*h,void*a,BH*b){pthread_mutex_lock(&mu);freein[nfreein++]=b;pthread_cond_broadcast(&cv);pthread_mutex_unlock(&mu);return 0;}
static U32 on_fill(void*h,void*a,BH*b){pthread_mutex_lock(&mu);doneout[ndoneout++]=b;pthread_cond_broadcast(&cv);pthread_mutex_unlock(&mu);return 0;}
/* espera hasta timeout a que cmdok>=n */
static int wait_cmd(int n,double sec){
  struct timespec t; clock_gettime(CLOCK_REALTIME,&t); t.tv_sec+=(time_t)sec;
  pthread_mutex_lock(&mu); int r=0;
  while(cmdok<n&&!errs&&r==0) r=pthread_cond_timedwait(&cv,&mu,&t);
  int ok=cmdok>=n; pthread_mutex_unlock(&mu); return ok; }
#define CHK(x) do{U32 r_=(x); if(r_){fprintf(stderr,"FALLO %s -> 0x%x (linea %d)\n",#x,r_,__LINE__);}}while(0)
static void init_hdr(void*p,U32 sz){memset(p,0,sz);*(U32*)p=sz;((VER*)((U32*)p+1))->s.maj=1;((VER*)((U32*)p+1))->s.min=0;}
static void dump_pd(const char*t,PORTDEF*d){fprintf(stderr,"%s: port=%u dir=%u cnt=%u min=%u size=%u en=%d pop=%d dom=%d %ux%u stride=%d slice=%u comp=%u color=0x%x align=%u\n",
  t,d->nPortIndex,d->eDir,d->nBufferCountActual,d->nBufferCountMin,d->nBufferSize,d->bEnabled,d->bPopulated,d->eDomain,d->v.nFrameWidth,d->v.nFrameHeight,d->v.nStride,d->v.nSliceHeight,d->v.eCompressionFormat,d->v.eColorFormat,d->nBufferAlignment);}

/* Annex-B: siguiente unidad de acceso (hasta e incluyendo un slice VCL, tipo 1 o 5) */
static size_t next_au(const U8*d,size_t n,size_t pos,size_t*end){
  size_t i=pos; int started=0; size_t e=pos;
  while(i+3<n){
    if(d[i]==0&&d[i+1]==0&&(d[i+2]==1||(d[i+2]==0&&i+3<n&&d[i+3]==1))){
      size_t sc=d[i+2]==1?3:4; size_t h=i+sc; if(h>=n)break; int t=d[h]&31;
      if(started){ /* inicio del NAL siguiente: cerrar si ya hubo VCL */ if(e>pos) {*end=i;return pos;} }
      if(t==1||t==5){ started=1; e=h; /* la AU termina al encontrar el proximo start code */ }
      i=h; continue; }
    i++; }
  *end=n; return pos; }

static void segv(int sg,siginfo_t*si,void*uc){
  mcontext_t*m=&((ucontext_t*)uc)->uc_mcontext; char b[160];
  int l=snprintf(b,sizeof b,"SIGSEGV addr=%p pc=%lx lr=%lx sp=%lx tid=%ld\n",si->si_addr,m->arm_pc,m->arm_lr,m->arm_sp,(long)syscall(SYS_gettid)); write(2,b,l);
  FILE*f=fopen("/proc/self/maps","r"); char ln[256]; while(f&&fgets(ln,sizeof ln,f)){ unsigned long a,e; if(sscanf(ln,"%lx-%lx",&a,&e)==2&&((m->arm_pc>=a&&m->arm_pc<e)||(m->arm_lr>=a&&m->arm_lr<e)))fputs(ln,stderr);} _exit(139);}
int main(int argc,char**argv){
  { pthread_attr_t pa; pthread_attr_init(&pa); pthread_attr_setstacksize(&pa,4<<20); pthread_setattr_default_np(&pa); } /* musl da 128 KiB a los hilos; bionic 1 MiB */
  { struct sigaction sa; memset(&sa,0,sizeof sa); sa.sa_sigaction=segv; sa.sa_flags=SA_SIGINFO; sigaction(SIGSEGV,&sa,0); }
  if(argc<5){fprintf(stderr,"uso: %s in.h264 W H out.yuv|- [max]\n",argv[0]);return 1;}
  U32 W=atoi(argv[2]),H=atoi(argv[3]); int maxf=argc>5?atoi(argv[5]):1<<30;
  FILE*fi=fopen(argv[1],"rb"); if(!fi){perror("entrada");return 1;}
  fseek(fi,0,SEEK_END); size_t n=ftell(fi); fseek(fi,0,SEEK_SET); U8*data=malloc(n); if(fread(data,1,n,fi)!=n)return 1; fclose(fi);
  FILE*fo=strcmp(argv[4],"-")?fopen(argv[4],"wb"):NULL;
  void *c=android_dlopen("/vendor/lib/libMtkOmxCore.so",RTLD_NOW); if(!c){puts("no carga libMtkOmxCore");return 1;}
  U32 (*init)(void)=android_dlsym(c,"Mtk_OMX_Init");
  U32 (*gh)(void**,char*,void*,CB*)=android_dlsym(c,"Mtk_OMX_GetHandle");
  U32 (*fh)(void*)=android_dlsym(c,"Mtk_OMX_FreeHandle");
  U32 (*de)(void)=android_dlsym(c,"Mtk_OMX_Deinit");
  CHK(init());
  CB cb={on_ev,on_empty,on_fill}; COMP*h=0;
  U32 r=gh((void**)&h,"OMX.MTK.VIDEO.DECODER.AVC",NULL,&cb); if(r||!h){fprintf(stderr,"GetHandle 0x%x\n",r);return 2;}
  fprintf(stderr,"componente creado %p\n",h);
  PORTDEF pi,po; init_hdr(&pi,sizeof pi); pi.nPortIndex=0; CHK(h->GetParameter(h,IDX_PORTDEF,&pi)); dump_pd("in  inicial",&pi);
  init_hdr(&po,sizeof po); po.nPortIndex=1; CHK(h->GetParameter(h,IDX_PORTDEF,&po)); dump_pd("out inicial",&po);
  /* formatos de salida soportados */
  U32 fmts[16],nf=0; for(U32 i=0;i<16;i++){PORTFMT f;init_hdr(&f,sizeof f);f.nPortIndex=1;f.nIndex=i; if(h->GetParameter(h,IDX_VIDFMT,&f))break;
    fprintf(stderr,"  salida formato[%u]: color=0x%x comp=%u\n",i,f.eColorFormat,f.eCompressionFormat); fmts[nf++]=f.eColorFormat;}
  /* entrada: AVC + resolucion */
  pi.v.eCompressionFormat=7; pi.v.nFrameWidth=W; pi.v.nFrameHeight=H; if(pi.nBufferSize<W*H) pi.nBufferSize=W*H; 
  CHK(h->SetParameter(h,IDX_PORTDEF,&pi));
  { PORTFMT f;init_hdr(&f,sizeof f);f.nPortIndex=0;f.nIndex=0;f.eCompressionFormat=7; CHK(h->SetParameter(h,IDX_VIDFMT,&f)); }
  po.v.nFrameWidth=W; po.v.nFrameHeight=H; CHK(h->SetParameter(h,IDX_PORTDEF,&po));
  /* elegir salida: preferir planar(0x13) o semiplanar(0x15) */
  U32 want=0; for(U32 i=0;i<nf;i++) if(fmts[i]==0x13) want=0x13; if(!want) for(U32 i=0;i<nf;i++) if(fmts[i]==0x15) want=0x15;
  if(want){PORTFMT f;init_hdr(&f,sizeof f);f.nPortIndex=1;f.nIndex=0;f.eColorFormat=want; f.eCompressionFormat=0; for(U32 i=0;i<nf;i++){f.nIndex=i;h->GetParameter(h,IDX_VIDFMT,&f); if(f.eColorFormat==want)break;} CHK(h->SetParameter(h,IDX_VIDFMT,&f));}
  { init_hdr(&po,sizeof po); po.nPortIndex=1; h->GetParameter(h,IDX_PORTDEF,&po);
    U32 want_n=getenv("OMX_OUTBUFS")?atoi(getenv("OMX_OUTBUFS")):12; po.nBufferCountActual=want_n;
    dump_pd("antes de fijar nBufferCountActual",&po);
    for(int t=0;t<20;t++){ U32 rr=h->SetParameter(h,IDX_PORTDEF,&po); if(!rr)break; fprintf(stderr,"SetParameter nBufferCountActual=%u -> 0x%x (intento %d)\n",po.nBufferCountActual,rr,t); usleep(50000); init_hdr(&po,sizeof po); po.nPortIndex=1; h->GetParameter(h,IDX_PORTDEF,&po); po.nBufferCountActual=want_n+(t%4)*2-1; } }
  init_hdr(&pi,sizeof pi); pi.nPortIndex=0; h->GetParameter(h,IDX_PORTDEF,&pi); dump_pd("in  final",&pi);
  init_hdr(&po,sizeof po); po.nPortIndex=1; h->GetParameter(h,IDX_PORTDEF,&po); dump_pd("out final",&po);

  /* Loaded -> Idle, asignando buffers */
  int ev0=0; CHK(h->SendCommand(h,CMD_STATE,ST_IDLE,0));
  BH *ib[MAXB],*ob[MAXB]; U32 nib=pi.nBufferCountActual,nob=po.nBufferCountActual; if(nib>MAXB||nob>MAXB){fprintf(stderr,"demasiados buffers (%u/%u > %d)\n",nib,nob,MAXB);return 1;}
  for(U32 i=0;i<nib;i++){ r=h->AllocateBuffer(h,&ib[i],0,NULL,pi.nBufferSize); if(r){fprintf(stderr,"AllocateBuffer in %u -> 0x%x\n",i,r);goto fin;} }
  for(U32 i=0;i<nob;i++){ r=h->AllocateBuffer(h,&ob[i],1,NULL,po.nBufferSize); if(r){fprintf(stderr,"AllocateBuffer out %u -> 0x%x\n",i,r);goto fin;} }
  fprintf(stderr,"buffers: %u in x %u, %u out x %u\n",nib,pi.nBufferSize,nob,po.nBufferSize);
  if(!wait_cmd(++ev0,5)){fprintf(stderr,"no llego a Idle\n");goto fin;}
  CHK(h->SendCommand(h,CMD_STATE,ST_EXEC,0)); if(!wait_cmd(++ev0,5)){fprintf(stderr,"no llego a Executing\n");goto fin;}
  fprintf(stderr,"Executing\n");
  pthread_mutex_lock(&mu); for(U32 i=0;i<nib;i++)freein[nfreein++]=ib[i]; pthread_mutex_unlock(&mu);
  for(U32 i=0;i<nob;i++){ if(verbose>1)fprintf(stderr,"Fill %u %p\n",i,ob[i]); CHK(h->FillThisBuffer(h,ob[i])); }
  if(verbose>1)fprintf(stderr,"fills ok\n");
  size_t pos=0; int sent=0,got=0; double t0=now(); double tfirst=0; int eos_sent=0; struct rusage ru0; getrusage(RUSAGE_SELF,&ru0);
  U32 ow=W,oh=H,ostride=po.v.nStride?po.v.nStride:W,oslice=po.v.nSliceHeight?po.v.nSliceHeight:H,ocolor=po.v.eColorFormat;
  double tlast=now();
  while(got<maxf && now()-tlast<8.0){
    pthread_mutex_lock(&mu);
    if(!ndoneout&&!(nfreein&&!eos_sent)){struct timespec t;clock_gettime(CLOCK_REALTIME,&t);t.tv_nsec+=20000000;if(t.tv_nsec>=1000000000){t.tv_sec++;t.tv_nsec-=1000000000;}pthread_cond_timedwait(&cv,&mu,&t);}
    BH*in=nfreein&&!eos_sent?freein[--nfreein]:NULL; BH*out=NULL; if(ndoneout){out=doneout[0]; memmove(doneout,doneout+1,(--ndoneout)*sizeof(BH*));} int pscn=psc; pthread_mutex_unlock(&mu);
    if(in){ size_t end; 
      if(pos>=n||(next_au(data,n,pos,&end),end<=pos)){ in->nFilledLen=0; in->nFlags=F_EOS; eos_sent=1; in->nTimeStamp=sent*33333LL; }
      else { size_t len=end-pos; if(len>in->nAllocLen){fprintf(stderr,"AU demasiado grande\n");break;} memcpy(in->pBuffer,data+pos,len); in->nOffset=0; in->nFilledLen=len; in->nFlags=0; in->nTimeStamp=sent*33333LL; pos=end; sent++; }
      if(verbose>1)fprintf(stderr,"Empty %p len=%u\n",in,in->nFilledLen); CHK(h->EmptyThisBuffer(h,in)); }
    if(pscn){ /* reconfigurar salida */
      pthread_mutex_lock(&mu); psc=0; pthread_mutex_unlock(&mu);
      init_hdr(&po,sizeof po); po.nPortIndex=1; h->GetParameter(h,IDX_PORTDEF,&po); dump_pd("PortSettingsChanged -> out",&po);
      ow=po.v.nFrameWidth;oh=po.v.nFrameHeight;ostride=po.v.nStride;oslice=po.v.nSliceHeight;ocolor=po.v.eColorFormat;
      if(po.nBufferSize>ob[0]->nAllocLen||po.nBufferCountActual!=nob){
        int base=cmdok; fprintf(stderr,"PDIS\n"); CHK(h->SendCommand(h,CMD_PDIS,1,0)); fprintf(stderr,"PDIS enviado\n");
        { double tw=now(); /* dejar que el componente devuelva (flush) todos los buffers de salida antes de liberarlos */
          while(now()-tw<1.0){ pthread_mutex_lock(&mu); int nd=ndoneout; pthread_mutex_unlock(&mu); if(nd>=(int)nob)break; usleep(5000);} usleep(100000); }
        pthread_mutex_lock(&mu); ndoneout=0; pthread_mutex_unlock(&mu);
        for(U32 i=0;i<nob;i++){ fprintf(stderr,"free %u\n",i); h->FreeBuffer(h,1,ob[i]);}
        wait_cmd(base+1,3); fprintf(stderr,"[t=%.2f] PDIS completo\n",now()-t0); nob=po.nBufferCountActual; if(nob>MAXB){fprintf(stderr,"nob>MAXB\n");return 1;} CHK(h->SendCommand(h,CMD_PEN,1,0)); fprintf(stderr,"[t=%.2f] PEN enviado\n",now()-t0);
        for(U32 i=0;i<nob;i++) CHK(h->AllocateBuffer(h,&ob[i],1,NULL,po.nBufferSize));
        fprintf(stderr,"[t=%.2f] buffers asignados\n",now()-t0); wait_cmd(base+2,3); fprintf(stderr,"[t=%.2f] PEN completo\n",now()-t0); for(U32 i=0;i<nob;i++) CHK(h->FillThisBuffer(h,ob[i])); fprintf(stderr,"[t=%.2f] fills\n",now()-t0);
        ev0=cmdok; out=NULL; } }
    if(out){ tlast=now();
      if(out->nFilledLen){ if(!got){tfirst=now();fprintf(stderr,"primer frame: %u bytes, color 0x%x, flags 0x%x\n",out->nFilledLen,ocolor,out->nFlags);}
        if(fo){ /* volcar region visible como I420 */
          const U8*p=out->pBuffer+out->nOffset; if(!ostride)ostride=ow; if(!oslice)oslice=oh;
          if(ocolor==0x13){ for(U32 y=0;y<oh;y++)fwrite(p+(size_t)y*ostride,1,ow,fo);
            const U8*u=p+(size_t)ostride*oslice; U32 cs=ostride/2,ch=oslice/2; for(U32 y=0;y<oh/2;y++)fwrite(u+(size_t)y*cs,1,ow/2,fo);
            const U8*v=u+(size_t)cs*ch; for(U32 y=0;y<oh/2;y++)fwrite(v+(size_t)y*cs,1,ow/2,fo); }
          else fwrite(p,1,out->nFilledLen,fo); /* formato propio: volcado crudo */ }
        got++; }
      U32 fl=out->nFlags; out->nFilledLen=0; out->nFlags=0;
      if(fl&F_EOS){gotEOS=1;break;}
      CHK(h->FillThisBuffer(h,out)); }
  }
  double t1=now(); struct rusage ru1; getrusage(RUSAGE_SELF,&ru1);
  double cpu=(ru1.ru_utime.tv_sec-ru0.ru_utime.tv_sec)+(ru1.ru_utime.tv_usec-ru0.ru_utime.tv_usec)*1e-6+(ru1.ru_stime.tv_sec-ru0.ru_stime.tv_sec)+(ru1.ru_stime.tv_usec-ru0.ru_stime.tv_usec)*1e-6;
  fprintf(stderr,"RESULTADO: enviadas=%d decodificadas=%d EOS=%d tiempo=%.2fs (1er frame a %.2fs) fps=%.1f cpu_proceso=%.2fs (%.2f nucleos)\n",sent,got,gotEOS,t1-t0,tfirst-t0,got/(t1-t0),cpu,cpu/(t1-t0));
fin:
  if(fo)fclose(fo);
  h->SendCommand(h,CMD_STATE,ST_IDLE,0); usleep(300000);
  h->SendCommand(h,CMD_STATE,ST_LOADED,0);
  for(U32 i=0;i<nib;i++) h->FreeBuffer(h,0,ib[i]); for(U32 i=0;i<nob;i++){ fprintf(stderr,"free %u\n",i); h->FreeBuffer(h,1,ob[i]);}
  usleep(300000); fh(h); de(); return 0; }
