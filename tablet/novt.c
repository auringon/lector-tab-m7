// LD_PRELOAD: el kernel no tiene CONFIG_VT; simula las consolas para Xorg.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <string.h>
#include <termios.h>
#include <linux/vt.h>
#include <linux/kd.h>
#include <linux/fb.h>
#include <sys/epoll.h>
#include <unistd.h>
#include <pthread.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <sys/sysmacros.h>
// El panel solo muestra lo dibujado al recibir FBIOPAN_DISPLAY, que espera ~17 ms: lo pide un hilo aparte.
// Con /run/tableta/directo (KOReader al frente) KOReader dibuja en la pantalla y escribe un byte en /run/tableta/pan.
// Sin esa bandera (escritorio) el hilo copia las filas que cambiaron de la memoria de Xorg a la pantalla.
enum { PASO=2432, ANCHO=2400, ALTO=1024 };
static char *volatile xmem; static int cano=-1, avisos=-1;
static void copiar(char *d,const char *o,int color){
  static unsigned l[ANCHO/4]; const unsigned char *p=(const unsigned char*)o;
  if(color){
    memcpy(l,o,ANCHO);
    for(int i=0;i<ANCHO/4;i++) l[i]|=0xff000000u;
  } else for(int i=0;i<ANCHO/4;i++,p+=4) l[i]=((77u*p[0]+150u*p[1]+29u*p[2])>>8)*0x010101u|0xff000000u;
  memcpy(d,l,ANCHO); }
static void *hilo_pan(void *x){
  int (*rio)(int,int,...)=dlsym(RTLD_NEXT,"ioctl"); struct fb_var_screeninfo v; char b[4096]; static char ant[ANCHO*ALTO];
  void *(*rmm)(void*,size_t,int,int,int,off_t)=dlsym(RTLD_NEXT,"mmap");
  int f=open("/dev/fb0",O_RDWR|O_CLOEXEC), n, todo=1; if(f<0) _exit(1);
  char *fb=rmm(0,PASO*ALTO,PROT_READ|PROT_WRITE,MAP_SHARED,f,0);
  if(fb==MAP_FAILED) _exit(1);
  int color = !access("/root/.usar-lector-c", F_OK);
  for(;;){
    n=read(cano,b,sizeof b); // junta los pedidos acumulados en uno
    if(n<0 && errno==EINTR) continue;
    if(n<=0) _exit(1);
    if(!access("/run/tableta/dormido",F_OK)) continue;
    int pan=0;
    if(!access("/run/tableta/directo",F_OK)) { todo=1; pan=memchr(b,'x',n)!=0; }
    else if(xmem){
      for(int i=0;i<ALTO;i++){ char *o=xmem+i*PASO, *a=ant+i*ANCHO;
        if(todo||memcmp(a,o,ANCHO)){ memcpy(a,o,ANCHO); copiar(fb+i*PASO,a,color); pan=1; } }
      todo=0; if(memchr(b,'x',n)) pan=1; }
    if(pan&&!rio(f,FBIOGET_VSCREENINFO,&v)) rio(f,FBIOPAN_DISPLAY,&v); }
  return 0; }
static void arrancar(void){
  mkfifo("/run/tableta/pan",0600); cano=open("/run/tableta/pan",O_RDWR|O_CLOEXEC);
  avisos=open("/run/tableta/pan",O_WRONLY|O_NONBLOCK|O_CLOEXEC);
  if(cano<0 || avisos<0) _exit(1);
  pthread_t t; sigset_t s,o; sigfillset(&s); sigdelset(&s,SIGSEGV); sigdelset(&s,SIGBUS); sigdelset(&s,SIGABRT); pthread_sigmask(SIG_BLOCK,&s,&o);
  if(pthread_create(&t,0,hilo_pan,0)) _exit(1);
  pthread_sigmask(SIG_SETMASK,&o,0); }
// Xorg solo atiende tactil y teclas: su "pantalla" es memoria comun, para que no tape lo de KOReader
void *mmap(void *p,size_t n,int pr,int fl,int fd,off_t o){
  static void *(*r)(void*,size_t,int,int,int,off_t); struct stat st; if(!r) r=dlsym(RTLD_NEXT,"mmap");
  if(fd>=0&&!fstat(fd,&st)&&S_ISCHR(st.st_mode)&&major(st.st_rdev)==29){
    if(n>=PASO*ALTO&&xmem) return xmem; // siempre la misma: el hilo la sigue leyendo
    void *m=r(p,n,pr,MAP_PRIVATE|MAP_ANONYMOUS,-1,0); if(m!=MAP_FAILED&&n>=PASO*ALTO&&!xmem) xmem=m; return m; }
  return r(p,n,pr,fl,fd,o); }
int munmap(void *p,size_t n){ static int (*r)(void*,size_t); if(!r) r=dlsym(RTLD_NEXT,"munmap");
  return xmem&&p==(void*)xmem ? 0 : r(p,n); }
int epoll_wait(int e,struct epoll_event*ev,int n,int t){
  static int (*r)(int,struct epoll_event*,int,int); static int listo; if(!r) r=dlsym(RTLD_NEXT,"epoll_wait");
  if(!listo){ listo=1; arrancar(); }
  // Si el FIFO esta lleno ya hay avisos pendientes: descartar el nuevo sin frenar Xorg.
  if(t&&avisos>=0&&access("/run/tableta/directo",F_OK)) (void)!write(avisos,"e",1);
  return r(e,ev,n,t); }
int open(const char *p,int fl,...){
  static int (*r)(const char*,int,...); if(!r) r=dlsym(RTLD_NEXT,"open");
  va_list a; va_start(a,fl); int mo=(fl&O_CREAT)?va_arg(a,int):0; va_end(a);
  if(p&&!strncmp(p,"/dev/tty",8)) p="/dev/null";
  return r(p,fl,mo); }
int ioctl(int fd,int rq,...){
  static int (*r)(int,int,...); if(!r) r=dlsym(RTLD_NEXT,"ioctl");
  va_list a; va_start(a,rq); void *g=va_arg(a,void*); va_end(a);
  switch(rq){
    case VT_OPENQRY: *(int*)g=7; return 0;
    case VT_GETSTATE: { struct vt_stat *s=g; s->v_active=7; s->v_signal=0; s->v_state=0xff; return 0; }
    case VT_GETMODE: memset(g,0,sizeof(struct vt_mode)); return 0;
    case KDGETMODE: *(int*)g=KD_TEXT; return 0;
    case KDGKBMODE: *(int*)g=K_XLATE; return 0;
    case VT_SETMODE: case VT_ACTIVATE: case VT_WAITACTIVE: case VT_RELDISP: case VT_DISALLOCATE:
    case KDSETMODE: case KDSKBMODE: case 0x4B51: return 0; }
  return r(fd,rq,g); }
int tcgetattr(int fd,struct termios*t){ static int (*r)(int,struct termios*); if(!r) r=dlsym(RTLD_NEXT,"tcgetattr");
  if(r(fd,t)) memset(t,0,sizeof *t); return 0; }
int tcsetattr(int fd,int o,const struct termios*t){ static int (*r)(int,int,const struct termios*); if(!r) r=dlsym(RTLD_NEXT,"tcsetattr");
  r(fd,o,t); return 0; }
