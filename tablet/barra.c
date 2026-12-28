/* Barra al pie de Internet y Archivos, igual a la del inicio: barra PID CLASE
 * Xlib + Xft, sin Python ni Tk. Compilar (cabeceras.sh deja las cabeceras en /root/inc):
 * gcc -O2 -Wall -o barra barra.c -I/root/inc -I/root/inc/freetype2 /usr/lib/libX11.so.6 /usr/lib/libXft.so.2 */
#include <X11/Xlib.h>
#include <X11/Xft/Xft.h>
#include <X11/Xutil.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define ANCHO 600
#define ALTO 1024
#define BARRA 89
#define LADO 21
#define NB 4

static const char *ICONOS[NB] = { "\xEE\xB6\x9F", "\xEF\x90\x85", "\xEE\xA7\x99", NULL }; /* U+ED9F U+F405 U+E9D9 */
static const char *TEXTOS[NB] = { "Inicio", "Biblioteca", "Historial", "Teclado" };
static const char *DESTINOS[NB] = { "homescreen", "home", "history", NULL };

static Display *d; static Window w; static GC gc; static XftDraw *xd;
static XftFont *fi, *ft; static XftColor negro; static unsigned long cn, cg, cb;
static pid_t pid; static const char *clase; static double n = (ANCHO - 2.0 * LADO) / NB;
static int apretado = -1; static time_t matar_en = 0;

static void texto(XftFont *f, const char *s, double cx, double cy) {
    XGlyphInfo e; XftTextExtentsUtf8(d, f, (const FcChar8 *)s, strlen(s), &e);
    int y = (int)(cy - (f->ascent + f->descent) / 2.0 + f->ascent + .5);
    XftDrawStringUtf8(xd, &negro, f, (int)(cx - e.xOff / 2.0 + .5), y, (const FcChar8 *)s, strlen(s));
}
static void rect(int x, int y, int ww, int hh, unsigned long c) { XSetForeground(d, gc, c); XFillRectangle(d, w, gc, x, y, ww, hh); }

static void dibujar(void) {
    int i, j, k;
    rect(0, 0, ANCHO, BARRA, cb);
    XSetForeground(d, gc, cg); XDrawLine(d, w, gc, LADO, 1, ANCHO - LADO, 1);
    for (i = 0; i < NB; i++) {
        double x = LADO + n * (i + .5);
        if (ICONOS[i]) texto(fi, ICONOS[i], x, 25);
        else { /* teclado dibujado: la letra de iconos no trae uno parecido */
            int xi = (int)x;
            XSetForeground(d, gc, cn); XSetLineAttributes(d, gc, 2, LineSolid, CapButt, JoinMiter);
            XDrawRectangle(d, w, gc, xi - 15, 18, 30, 18); XSetLineAttributes(d, gc, 0, LineSolid, CapButt, JoinMiter);
            for (k = 22; k <= 27; k += 5) for (j = 0; j < 5; j++) rect((int)(xi - 12 + j * 5.5), k, 2, 2, cn);
            rect(xi - 7, 32, 14, 2, cn);
        }
        texto(ft, TEXTOS[i], x, 57);
    }
    if (apretado >= 0) rect((int)(LADO + n * apretado), 0, (int)n + 1, 4, cn);
    XFlush(d);
}

static void lanzar(char *const argv[]) { if (fork() == 0) { setsid(); execvp(argv[0], argv); _exit(1); } }

static void salir(const char *destino) { /* el lector lo lee al cerrarse la ventana y va a esa pantalla */
    unlink("/run/tableta/ir"); int fd = open("/run/tableta/ir", O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600); if (fd >= 0) { (void)!write(fd, destino, strlen(destino)); close(fd); }
    if (!strcmp(clase, "pcmanfm")) { kill(pid, SIGTERM); return; }
    char *a[] = { "xdotool", "search", "--onlyvisible", "--class", (char *)clase, "windowquit", "%@", NULL };
    lanzar(a); matar_en = time(NULL) + 3;
}

static void accion(int i) {
    if (DESTINOS[i]) salir(DESTINOS[i]);
    else { char *a[] = { "/root/tableta", "teclado", NULL }; lanzar(a); }
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "uso: barra PID CLASE\n"); return 1; }
    pid = atoi(argv[1]); clase = argv[2]; signal(SIGCHLD, SIG_IGN);
    if (!(d = XOpenDisplay(NULL))) return 1;
    int s = DefaultScreen(d); Visual *v = DefaultVisual(d, s); Colormap cm = DefaultColormap(d, s);
    XColor c; XParseColor(d, cm, "#000000", &c); XAllocColor(d, cm, &c); cn = c.pixel;
    XParseColor(d, cm, "#777777", &c); XAllocColor(d, cm, &c); cg = c.pixel;
    XParseColor(d, cm, "#ffffff", &c); XAllocColor(d, cm, &c); cb = c.pixel;
    XSetWindowAttributes at; at.override_redirect = True; at.background_pixel = cb;
    at.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask;
    w = XCreateWindow(d, RootWindow(d, s), 0, ALTO - BARRA, ANCHO, BARRA, 0, CopyFromParent, InputOutput, v,
                      CWOverrideRedirect | CWBackPixel | CWEventMask, &at);
    XClassHint ch = { "tablet", "tablet" }; XSetClassHint(d, w, &ch); XStoreName(d, w, "Barra");
    gc = XCreateGC(d, w, 0, NULL); xd = XftDrawCreate(d, w, v, cm);
    XRenderColor rc = { 0, 0, 0, 0xffff }; XftColorAllocValue(d, v, cm, &rc, &negro);
    fi = XftFontOpenName(d, s, "NotoSans Nerd Font:pixelsize=33");
    ft = XftFontOpenName(d, s, "Inter 18pt:pixelsize=15");
    if (!fi || !ft) { fprintf(stderr, "faltan las fuentes\n"); return 1; }
    XMapRaised(d, w); dibujar();
    for (;;) {
        while (XPending(d)) {
            XEvent e; XNextEvent(d, &e);
            if (e.type == Expose && e.xexpose.count == 0) dibujar();
            else if (e.type == ButtonPress && e.xbutton.button == 1) {
                int i = (int)((e.xbutton.x - LADO) / n); if (e.xbutton.x < LADO) i = 0;
                apretado = i < 0 ? 0 : i > NB - 1 ? NB - 1 : i; dibujar();
            } else if (e.type == ButtonRelease && e.xbutton.button == 1) {
                int i = apretado, x = e.xbutton.x; apretado = -1; dibujar();
                if (i >= 0 && LADO + n * i <= x && x < LADO + n * (i + 1) && e.xbutton.y >= 0) accion(i);
            }
        }
        if (matar_en && time(NULL) >= matar_en) { kill(pid, SIGTERM); matar_en = 0; }
        struct pollfd p = { ConnectionNumber(d), POLLIN, 0 };
        poll(&p, 1, matar_en ? 200 : -1);
    }
}
