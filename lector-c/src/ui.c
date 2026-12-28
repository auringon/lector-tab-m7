#include "ui.h"
#include "estado.h"
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/extensions/XShm.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

Fuente *F_UI, *F_PEQ, *F_GRANDE, *F_TIT, *F_NEG, *F_ICO, *F_NAV, *F_MINI;
const Pantalla *actual;
static int pendiente = 1, fin = 0, codigo_salida = 0;
static char aviso[120]; static time_t aviso_hasta;

static Display *dpy; static Window win; static GC gc; static XImage *img; static XShmSegmentInfo shm; static int usa_shm;

/* ---------- ventana ---------- */
static void ventana_iniciar(void) {
    if (!(dpy = XOpenDisplay(NULL))) { fprintf(stderr, "sin X (DISPLAY)\n"); exit(1); }
    int s = DefaultScreen(dpy); Visual *v = DefaultVisual(dpy, s); int prof = DefaultDepth(dpy, s);
    XSetWindowAttributes at; at.override_redirect = True; at.background_pixel = 0xffffff;
    at.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | KeyPressMask;
    win = XCreateWindow(dpy, RootWindow(dpy, s), 0, 0, AN, AL, 0, prof, InputOutput, v, CWOverrideRedirect | CWBackPixel | CWEventMask, &at);
    XClassHint ch = { "lector-c", "lector-c" }; XSetClassHint(dpy, win, &ch); XStoreName(dpy, win, "Lector");
    gc = XCreateGC(dpy, win, 0, NULL);
    if (prof != 24 && prof != 32) { fprintf(stderr, "profundidad %d no soportada\n", prof); exit(1); }
    usa_shm = XShmQueryExtension(dpy);
    if (usa_shm) {
        img = XShmCreateImage(dpy, v, prof, ZPixmap, NULL, &shm, AN, AL);
        shm.shmid = shmget(IPC_PRIVATE, (size_t)img->bytes_per_line * AL, IPC_CREAT | 0600);
        if (shm.shmid < 0) usa_shm = 0;
        else {
            shm.shmaddr = img->data = shmat(shm.shmid, NULL, 0); shm.readOnly = False;
            if (img->bits_per_pixel != 32 || !XShmAttach(dpy, &shm)) usa_shm = 0;
            XSync(dpy, False); shmctl(shm.shmid, IPC_RMID, NULL);
        }
    }
    if (!usa_shm) {
        img = XCreateImage(dpy, v, prof, ZPixmap, 0, NULL, AN, AL, 32, 0);
        img->data = malloc((size_t)img->bytes_per_line * AL);
    }
    if (img->bits_per_pixel != 32) { fprintf(stderr, "se esperaban 32 bpp\n"); exit(1); }
    XMapRaised(dpy, win);
    XFlush(dpy);
}

void presentar(void) {
    if (sucio0 >= sucio1) return;
    int y0 = sucio0, y1 = sucio1; sucio0 = AL; sucio1 = 0;
    memcpy(img->data + (size_t)y0 * img->bytes_per_line, lienzo + (size_t)y0 * AN, (size_t)(y1 - y0) * AN * 4);
    if (usa_shm) XShmPutImage(dpy, win, gc, img, 0, y0, 0, y0, AN, y1 - y0, False);
    else XPutImage(dpy, win, gc, img, 0, y0, 0, y0, AN, y1 - y0);
    XSync(dpy, False);
}

/* ---------- dialogo y cartel ---------- */
static char m_texto[200], m_si[30]; static void (*m_accion)(void); static int m_activo;
void ui_confirmar(const char *t, const char *si, void (*a)(void)) {
    snprintf(m_texto, sizeof m_texto, "%s", t); snprintf(m_si, sizeof m_si, "%s", si); m_accion = a; m_activo = 1; pendiente = 1;
}
static void modal_dibujar(void) {
    if (!m_activo) return;
    g_rect(0, 0, AN, AL, g_mezcla(C_FONDO, C_TENUE, 150)); /* tapa */
    g_redondo_borde(50, 380, AN - 100, 230, 16, 2, C_TEXTO, C_FONDO);
    g_parrafo(F_UI, 78, 410, AN - 156, m_texto, C_TEXTO, 3);
    boton(78, 520, 200, 56, "Cancelar", 0); boton(AN - 78 - 200, 520, 200, 56, m_si, 1);
}
static int modal_tocar(int x, int y) {
    if (!m_activo) return 0;
    if (y >= 520 && y < 576) {
        if (x >= 78 && x < 278) m_activo = 0;
        else if (x >= AN - 278 && x < AN - 78) { m_activo = 0; if (m_accion) m_accion(); }
    }
    sucio0 = 0; sucio1 = AL; pendiente = 1; return 1;
}
void presentar(void);
void ui_ocupado(const char *s) {
    int w = g_ancho(F_NEG, s) + 60;
    g_redondo_borde(AN / 2 - w / 2, 440, w, 90, 16, 2, C_TEXTO, C_FONDO);
    g_texto_c(F_NEG, AN / 2, 470, s, C_TEXTO);
    presentar();
}

/* ---------- utilidades ---------- */
void ui_hora(char *b, int n) { time_t t = time(NULL); struct tm *m = localtime(&t); strftime(b, n, "%H:%M", m); }
int ui_bateria(void) {
    FILE *f = fopen("/sys/class/power_supply/battery/capacity", "r"); int v = -1;
    if (f) { if (fscanf(f, "%d", &v) != 1) v = -1; fclose(f); }
    return v;
}
void ir(const Pantalla *p) { actual = p; if (p->entrar) p->entrar(); pendiente = 1; }
void redibujar(void) { pendiente = 1; }
void ui_salir(int c) { fin = 1; codigo_salida = c; }
void ui_mensaje(const char *s) { snprintf(aviso, sizeof aviso, "%s", s); aviso_hasta = time(NULL) + 3; pendiente = 1; }

int ui_correr(const char *cmd) {
    pid_t p = fork(); int st = 0;
    if (p == 0) {
        unsetenv("LD_LIBRARY_PATH"); unsetenv("LD_PRELOAD"); setenv("DISPLAY", ":0", 1);
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); _exit(127);
    }
    if (p < 0) return -1;
    waitpid(p, &st, 0);
    /* descartar los toques que llegaron mientras no estaba al frente */
    XSync(dpy, False);
    while (XPending(dpy)) { XEvent e; XNextEvent(dpy, &e); }
    XMapRaised(dpy, win);
    sucio0 = 0; sucio1 = AL; pendiente = 1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* ---------- widgets ---------- */
void cab_dibujar(const char *titulo, const char *sub) {
    g_rect(0, 0, AN, TOP_H, C_FONDO);
    char h[16]; ui_hora(h, sizeof h);
    int b = ui_bateria(); char bs[16]; if (b >= 0) snprintf(bs, sizeof bs, "%d%%", b); else bs[0] = 0;
    g_texto(F_PEQ, 22, 10, h, C_TENUE);
    g_texto(F_PEQ, AN - 22 - g_ancho(F_PEQ, bs), 10, bs, C_TENUE);
    g_texto(F_TIT, 22, 30, titulo, C_TEXTO);
    if (sub) g_texto(F_PEQ, AN - 22 - g_ancho(F_PEQ, sub), 38, sub, C_TENUE);
}

void boton(int x, int y, int w, int h, const char *t, int relleno) {
    if (relleno) { g_redondo(x, y, w, h, 12, C_TEXTO); g_texto_c(F_NEG, x + w / 2, y + (h - g_alto(F_NEG)) / 2, t, C_FONDO); }
    else { g_redondo_borde(x, y, w, h, 12, 2, C_TEXTO, C_FONDO); g_texto_c(F_NEG, x + w / 2, y + (h - g_alto(F_NEG)) / 2, t, C_TEXTO); }
}

void barra_progreso(int x, int y, int w, int h, double v) {
    if (v < 0) v = 0; if (v > 1) v = 1;
    g_redondo(x, y, w, h, h / 2, C_LINEA);
    int a = (int)(w * v); if (a > 0) g_redondo(x, y, a < h ? h : a, h, h / 2, C_TEXTO);
}

static const char *NAV_ICO[3] = { "\xEE\xB6\x9F", "\xEF\x90\x85", "\xEE\xA7\x99" };
static const char *NAV_TXT[4] = { "Inicio", "Biblioteca", "Historial", "Ajustes" };
void nav_dibujar(int activa) {
    g_rect(0, AL - NAV_H, AN, NAV_H, C_FONDO);
    g_rect(21, AL - NAV_H + 1, AN - 42, 1, C_LINEA);
    double n = (AN - 42.0) / 4;
    for (int i = 0; i < 4; i++) {
        int cx = (int)(21 + n * (i + .5)); u32 c = i == activa ? C_TEXTO : C_TENUE;
        int y0 = AL - NAV_H;
        if (i < 3) g_texto_c(F_ICO, cx, y0 + 11, NAV_ICO[i], c);
        else { /* ajustes: tres controles deslizantes dibujados */
            for (int k = 0; k < 3; k++) { g_rect(cx - 15, y0 + 17 + k * 9, 30, 2, c); g_redondo(cx - 12 + (k * 11 + 6) % 24, y0 + 14 + k * 9, 8, 8, 4, c); }
        }
        g_texto_c(F_NAV, cx, y0 + 46, NAV_TXT[i], c);
        if (i == activa) g_rect((int)(21 + n * i), y0 + 2, (int)n, 3, C_TEXTO);
    }
}
int nav_tocar(int x, int y) {
    if (y < AL - NAV_H) return 0;
    int i = (int)((x - 21) / ((AN - 42.0) / 4)); if (i < 0) i = 0; if (i > 3) i = 3;
    const Pantalla *d[4] = { &P_inicio, &P_bib, &P_hist, &P_ajustes };
    ir(d[i]);
    return 1;
}

void despl_limitar(Despl *d) {
    int max = d->contenido - d->visible; if (max < 0) max = 0;
    if (d->off > max) d->off = max;
    if (d->off < 0) d->off = 0;
}
void despl_arrastrar(Despl *d, int dy, int fase) {
    if (fase == 0) d->ini = d->off;
    d->off = d->ini - dy; despl_limitar(d);
}
void barra_despl(Despl *d, int y0, int alto) {
    if (d->contenido <= d->visible) return;
    int h = alto * d->visible / d->contenido; if (h < 30) h = 30;
    int y = y0 + (alto - h) * d->off / (d->contenido - d->visible);
    g_redondo(AN - 6, y, 4, h, 2, C_LINEA);
}

/* ---------- acciones ---------- */
int ctl_escribir(const char *ruta, const char *texto) {
    unlink(ruta);
    int f = open(ruta, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (f < 0) return -1;
    int n = (int)strlen(texto), r = write(f, texto, n) == n ? 0 : -1;
    close(f); return r;
}
int ctl_leer(const char *ruta, char *buf, int n) {
    int f = open(ruta, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (f < 0) return -1;
    struct stat st;
    if (fstat(f, &st) || !S_ISREG(st.st_mode) || st.st_uid != 0) { close(f); return -1; }
    int k = (int)read(f, buf, n - 1); close(f);
    if (k < 0) return -1;
    buf[k] = 0; buf[strcspn(buf, "\r\n")] = 0;
    unlink(ruta);
    return k;
}
void abrir_ruta_externa(const char *que) {
    char c[100]; snprintf(c, sizeof c, "sh /root/ventana.sh %s > /root/ventana.txt 2>&1", que);
    ui_correr(c);
    char r[700];
    if (ctl_leer(RUTA_CONTROL("abrir"), r, sizeof r) > 0) { abrir_libro(r); return; }
    char d[40];
    if (ctl_leer(RUTA_CONTROL("ir"), d, sizeof d) > 0) { /* la barra de esas ventanas manda a una de las pantallas */
        if (!strncmp(d, "home", 4) && d[4] != 's') ir(&P_bib);
        else if (!strncmp(d, "history", 7)) ir(&P_hist);
        else if (!strncmp(d, "homescreen", 10)) ir(&P_inicio);
    }
}
void apagar(const char *orden) {
    char t[40]; snprintf(t, sizeof t, "%s\n", orden);
    ctl_escribir(RUTA_CONTROL("pedido"), t);
    ui_salir(0);
}

/* ---------- bucle ---------- */
static int gx0, gy0, gabajo, gmovio;
static void evento(XEvent *e) {
    switch (e->type) {
    case Expose: if (e->xexpose.count == 0) { sucio0 = 0; sucio1 = AL; pendiente = 1; } break;
    case ButtonPress:
        if (e->xbutton.button != 1) break;
        gabajo = 1; gmovio = 0; gx0 = e->xbutton.x; gy0 = e->xbutton.y; break;
    case MotionNotify:
        if (!gabajo) break;
        { int dx = e->xmotion.x - gx0, dy = e->xmotion.y - gy0;
          if (!gmovio && (abs(dx) > 18 || abs(dy) > 18)) { gmovio = 1; if (actual->arrastrar) actual->arrastrar(e->xmotion.x, e->xmotion.y, dx, dy, 0); }
          else if (gmovio && actual->arrastrar) actual->arrastrar(e->xmotion.x, e->xmotion.y, dx, dy, 1);
          if (gmovio) pendiente = 1; }
        break;
    case ButtonRelease:
        if (e->xbutton.button != 1 || !gabajo) break;
        gabajo = 0;
        if (gmovio) { if (actual->arrastrar) actual->arrastrar(e->xbutton.x, e->xbutton.y, e->xbutton.x - gx0, e->xbutton.y - gy0, 2); }
        else if (modal_tocar(e->xbutton.x, e->xbutton.y)) {}
        else if (actual->tocar) actual->tocar(e->xbutton.x, e->xbutton.y);
        pendiente = 1;
        break;
    case KeyPress: { KeySym k = XLookupKeysym(&e->xkey, 0); if (k == XK_q && getenv("LECTOR_DEV")) ui_salir(0); else if (actual->tecla) actual->tecla(k); pendiente = 1; } break;
    }
}

void leer_guardar_todo(void);
static void term(int s) { (void)s; fin = 1; }

int main(int argc, char **argv) {
    signal(SIGTERM, term); signal(SIGINT, term); signal(SIGPIPE, SIG_IGN);
    est_cargar();
    ventana_iniciar();
    g_iniciar();
    g_tema(aj.oscuro);
    const char *R = "/usr/share/fonts/inter/Inter_18pt-Regular.ttf", *N = "/usr/share/fonts/inter/Inter_18pt-Bold.ttf", *S = "/usr/share/fonts/inter/symbols.ttf";
    F_UI = g_fuente(R, 21); F_PEQ = g_fuente(R, 16); F_GRANDE = g_fuente(N, 30); F_TIT = g_fuente(N, 28);
    F_NEG = g_fuente(N, 21); F_ICO = g_fuente(S, 33); F_NAV = g_fuente(R, 15); F_MINI = g_fuente(R, 14);
    if (!F_UI || !F_PEQ || !F_GRANDE || !F_TIT || !F_NEG || !F_ICO || !F_NAV || !F_MINI) return 1;
    ir(&P_inicio);
    for (int i = 1; i < argc; i++) { if (!strcmp(argv[i], "--libro") && i + 1 < argc) abrir_libro(argv[++i]); }
    time_t ult = 0;
    while (!fin) {
        while (XPending(dpy)) { XEvent e; XNextEvent(dpy, &e); evento(&e); if (fin) break; }
        if (time(NULL) != ult) { ult = time(NULL); if (actual->reloj) actual->reloj(); if (aviso[0] && ult >= aviso_hasta) { aviso[0] = 0; pendiente = 1; } }
        if (pendiente && !fin) {
            pendiente = 0;
            actual->dibujar();
            modal_dibujar();
            if (aviso[0]) {
                int w = g_ancho(F_UI, aviso) + 40;
                g_redondo(AN / 2 - w / 2, AL - NAV_H - 90, w, 50, 12, C_TEXTO);
                g_texto_c(F_UI, AN / 2, AL - NAV_H - 90 + 13, aviso, C_FONDO);
            }
            presentar();
        }
        if (fin) break;
        struct pollfd p = { ConnectionNumber(dpy), POLLIN, 0 };
        poll(&p, 1, 1000);
    }
    leer_guardar_todo(); est_guardar_hist(); est_guardar_aj();
    return codigo_salida;
}
