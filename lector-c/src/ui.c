#define _GNU_SOURCE
#include "ui.h"
#include "estado.h"
#include "tapas.h"
#ifdef USA_X
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/extensions/XShm.h>
#else
#define XK_Right 0xff53
#define XK_Prior 0xff55
#define XK_Next 0xff56
#endif
#include <poll.h>
#include <errno.h>
#include <limits.h>
#include <linux/input.h>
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

const Pantalla *actual;
static void gabajo_reset(void) __attribute__((unused));
static int pendiente = 1, codigo_salida = 0;
static volatile sig_atomic_t fin;
static char aviso[120]; static time_t aviso_hasta;

#ifdef USA_X
static Display *dpy; static Window win; static GC gc; static XImage *img; static XShmSegmentInfo shm; static int usa_shm;
#endif

/* ---------- ventana ---------- */
#ifdef USA_X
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
        if (!img) usa_shm = 0;
        else {
            shm.shmid = shmget(IPC_PRIVATE, (size_t)img->bytes_per_line * AL, IPC_CREAT | 0600);
            if (shm.shmid < 0) { XDestroyImage(img); img = NULL; usa_shm = 0; }
            else {
                void *m = shmat(shm.shmid, NULL, 0);
                if (m == (void *)-1) { shmctl(shm.shmid, IPC_RMID, NULL); XDestroyImage(img); img = NULL; usa_shm = 0; }
                else {
                    shm.shmaddr = img->data = m; shm.readOnly = False;
                    if (img->bits_per_pixel != 32 || !XShmAttach(dpy, &shm)) { usa_shm = 0; shmdt(m); img->data = NULL; XDestroyImage(img); img = NULL; }
                    else XSync(dpy, False);
                    shmctl(shm.shmid, IPC_RMID, NULL);
                }
            }
        }
    }
    if (!usa_shm) {
        img = XCreateImage(dpy, v, prof, ZPixmap, 0, NULL, AN, AL, 32, 0);
        if (!img) { fprintf(stderr, "sin imagen X\n"); exit(1); }
        img->data = XMALLOC((size_t)img->bytes_per_line * AL);
    }
    if (img->bits_per_pixel != 32) { fprintf(stderr, "se esperaban 32 bpp\n"); exit(1); }
    XMapRaised(dpy, win);
    XFlush(dpy);
}

void ui_soltar_shm(void) { if (usa_shm && shm.shmaddr) shmdt(shm.shmaddr); }
void presentar(void) {
    if (sucio0 >= sucio1) return;
    int y0 = sucio0, y1 = sucio1; sucio0 = AL; sucio1 = 0;
    int rb = img->red_mask == 0xff && img->green_mask == 0xff00 && img->blue_mask == 0xff0000;
    for (int y = y0; y < y1; y++) {
        u32 *dst = (u32 *)(img->data + (size_t)y * img->bytes_per_line);
        const u32 *src = lienzo + (size_t)y * AN;
        if (!rb) memcpy(dst, src, AN * sizeof *src);
        else for (int x = 0; x < AN; x++) dst[x] = __builtin_bswap32(src[x]) >> 8;
    }
    if (usa_shm) XShmPutImage(dpy, win, gc, img, 0, y0, 0, y0, AN, y1 - y0, False);
    else XPutImage(dpy, win, gc, img, 0, y0, 0, y0, AN, y1 - y0);
    XSync(dpy, False);
}
#elif defined(SOLO_FB)
/* Sin servidor X: se dibuja directo en el framebuffer y el tactil se lee del evdev que arma "botones" (/dev/input/tactil). */
#include <sys/mman.h>
#include <sys/inotify.h>
#include <sys/ioctl.h>
#include <linux/fb.h>
static int fbf = -1, tf = -1; static size_t fbstride; static unsigned char *fbmem; static size_t fblen;
static void ventana_iniciar(void) {
    static const char *c[] = { "/dev/graphics/fb0", "/dev/fb0", NULL };
    for (int i = 0; c[i] && fbf < 0; i++) fbf = open(c[i], O_RDWR | O_CLOEXEC);
    struct fb_var_screeninfo v; struct fb_fix_screeninfo fx;
    if (fbf < 0 || ioctl(fbf, FBIOGET_VSCREENINFO, &v) || ioctl(fbf, FBIOGET_FSCREENINFO, &fx)) { fprintf(stderr, "sin framebuffer\n"); exit(1); }
    if (v.bits_per_pixel != 32 || (int)v.xres < AN || (int)v.yres < AL) { fprintf(stderr, "framebuffer %ux%u/%u no soportado\n", v.xres, v.yres, v.bits_per_pixel); exit(1); }
    fbstride = fx.line_length;
    if (fbstride < AN * sizeof(u32) || fbstride % sizeof(u32) ||
        v.yres_virtual < AL || v.yres_virtual > fx.smem_len / fbstride) {
        fprintf(stderr, "geometria de framebuffer invalida\n"); exit(1);
    }
    fblen = fbstride * v.yres_virtual;
    fbmem = mmap(NULL, fblen, PROT_READ | PROT_WRITE, MAP_SHARED, fbf, 0);
    if (fbmem == MAP_FAILED) { fprintf(stderr, "mmap fb: fallo\n"); exit(1); }
    if (madvise(fbmem, fblen, MADV_DONTFORK)) { perror("madvise fb"); exit(1); } /* los hijos (que leen documentos ajenos) no heredan la pantalla */
    tf = open("/dev/input/tactil", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (tf < 0) { fprintf(stderr, "sin /dev/input/tactil (arranca \"botones\" antes)\n"); exit(1); }
}
/* en el hijo que procesa documentos: suelta la pantalla y el tactil (el mapeo ya no existe: MADV_DONTFORK) */
void ui_soltar_shm(void) { fbmem = NULL; if (fbf >= 0) { close(fbf); fbf = -1; } if (tf >= 0) { close(tf); tf = -1; } }
void presentar(void) {
    if (sucio0 >= sucio1) return;
    int y0 = sucio0, y1 = sucio1; sucio0 = AL; sucio1 = 0;
    if (access("/run/tableta/dormido", F_OK) == 0) { sucio0 = 0; sucio1 = AL; return; } /* pantalla apagada: se repinta al despertar */
    for (int y = y0; y < y1; y++) {
        u32 *d = (u32 *)(fbmem + (size_t)y * fbstride); const u32 *o = lienzo + (size_t)y * AN;
        /* el panel espera 0xAABBGGRR (como el visual de Xorg en esta tableta); el lienzo es 0x00RRGGBB */
        for (int x = 0; x < AN; x++) { u32 p = o[x]; d[x] = 0xff000000u | (p & 0xff00) | ((p & 0xff) << 16) | ((p >> 16) & 0xff); }
    }
    struct fb_var_screeninfo v; /* el panel solo muestra lo dibujado al recibir PAN_DISPLAY */
    if (!ioctl(fbf, FBIOGET_VSCREENINFO, &v)) ioctl(fbf, FBIOPAN_DISPLAY, &v);
}
#else
static void ventana_iniciar(void) {}
void ui_soltar_shm(void) {}
void presentar(void) { sucio0 = AL; sucio1 = 0; }
#endif

/* ---------- dialogo y cartel ---------- */
static char m_titulo[100], m_texto[300], m_si[30], m_si2[30]; static unsigned m_ico;
static void (*m_accion)(void), (*m_accion2)(void); static int m_activo, m_ay, m_by, m_dy, m_dh;
void ui_dialogo(unsigned ico, const char *t, const char *x, const char *si, void (*a)(void), const char *si2, void (*a2)(void)) {
    m_ico = ico; snprintf(m_titulo, sizeof m_titulo, "%s", t); snprintf(m_texto, sizeof m_texto, "%s", x ? x : "");
    snprintf(m_si, sizeof m_si, "%s", si); m_accion = a;
    if (si2) snprintf(m_si2, sizeof m_si2, "%s", si2); else m_si2[0] = 0;
    m_accion2 = a2; m_activo = 1; pendiente = 1;
}
void ui_confirmar(const char *t, const char *si, void (*a)(void)) { ui_dialogo(0xF071, "¿Seguro?", t, si, a, NULL, NULL); }
static void modal_dibujar(void) {
    if (!m_activo) return;
    g_velo(0, 0, AN, AL, 140);
    Fuente *ft = g_inter(17, 0);
    int nl = m_texto[0] ? g_lineas(ft, 456, m_texto, 6) : 0, th = (nl < 2 ? 2 : nl) * 26;
    int btn = 164 + (nl ? th + 28 : 0);
    int alto = btn + 152;
    m_dh = alto; m_dy = (AL - alto) / 2 + 2;
    int y = m_dy;
    g_rr(48, y, 504, alto, 24, T->surf);
    g_rr(264, y + 28, 72, 72, 36, T->accsoft);
    g_icono(m_ico ? m_ico : 0xF011, 300, y + 64, 32, T->acc);
    g_caja(g_inter(24, 1), 72, y + 116, 456, 40, 1, m_titulo, T->tx);
    if (nl) g_parrafo(ft, 72, y + 164, 456, 26, 1, m_texto, T->tx2, 6);
    m_ay = y + btn;
    boton(72, m_ay, 456, 64, m_si, B_PRIM, m_ico == 0xF011 ? 0xF011 : 0, 0);
    m_by = m_ay + 76;
    if (m_si2[0]) { boton(72, m_by, 222, 56, m_si2, B_SEC, 0, 0); boton(306, m_by, 222, 56, "Cancelar", B_SEC, 0, 0); }
    else boton(72, m_by, 456, 56, "Cancelar", B_SEC, 0, 0);
}
static int modal_tocar(int x, int y) {
    if (!m_activo) return 0;
    void (*a)(void) = NULL; int hecho = 0;
    if (x >= 72 && x < 528) {
        if (y >= m_ay && y < m_ay + 64) { a = m_accion; hecho = 1; }
        else if (y >= m_by && y < m_by + 56) {
            if (m_si2[0] && x < 294) { a = m_accion2; hecho = 1; }
            else if (!m_si2[0] || x >= 306) hecho = 1;
        }
    } else if (y < m_dy || y > m_dy + m_dh) hecho = 1;
    if (hecho) { m_activo = 0; sucio0 = 0; sucio1 = AL; pendiente = 1; if (a) a(); }
    return 1;
}
void presentar(void);
void ui_ocupado(const char *s) {
    Fuente *f = g_inter(20, 1); int w = g_ancho(f, s) + 72;
    g_velo(0, 0, AN, AL, 110);
    g_rr(AN / 2 - w / 2, 440, w, 88, 20, T->surf);
    g_caja(f, AN / 2 - w / 2, 440, w, 88, 1, s, T->tx);
    presentar();
}

/* ---------- utilidades ---------- */
void ui_hora(char *b, int n) {
    const char *h = getenv("LECTOR_HORA"); if (h) { snprintf(b, n, "%s", h); return; }
    time_t t = time(NULL); struct tm *m = localtime(&t); if (!m || !strftime(b, n, "%H:%M", m)) { if (n > 0) b[0] = 0; }
}
int ui_bateria(void) {
    const char *e = getenv("LECTOR_BAT"); if (e) return atoi(e);
    FILE *f = fopen("/sys/class/power_supply/battery/capacity", "r"); int v = -1;
    if (f) { if (fscanf(f, "%d", &v) != 1) v = -1; fclose(f); }
    return v;
}
void ir(const Pantalla *p) { actual = p; if (p->entrar) p->entrar(); pendiente = 1; }
void redibujar(void) { pendiente = 1; }
void ui_salir(int c) { fin = 1; codigo_salida = c; }
void ui_mensaje(const char *s) { snprintf(aviso, sizeof aviso, "%s", s); aviso_hasta = time(NULL) + 3; pendiente = 1; }

int ui_correr(const char *cmd) {
#ifdef SIN_X
    fprintf(stderr, "[sim] correr: %s\n", cmd); sucio0 = 0; sucio1 = AL; pendiente = 1; return 0;
#else
    pid_t p = fork(); int st = 0;
    if (p == 0) {
        unsetenv("LD_LIBRARY_PATH"); unsetenv("LD_PRELOAD"); 
        execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); _exit(127);
    }
    if (p < 0) return -1;
    pid_t w; do { w = waitpid(p, &st, 0); } while (w < 0 && errno == EINTR);
    /* descartar los toques que llegaron mientras no estaba al frente */
#ifdef USA_X
    XSync(dpy, False);
    while (XPending(dpy)) { XEvent e; XNextEvent(dpy, &e); }
    XMapRaised(dpy, win);
#elif defined(SOLO_FB)
    { struct input_event d[32]; while (read(tf, d, sizeof d) > 0) ; gabajo_reset(); }
#endif
    sucio0 = 0; sucio1 = AL; pendiente = 1;
    return w == p && WIFEXITED(st) ? WEXITSTATUS(st) : -1;
#endif
}

/* ---------- componentes ---------- */
void ui_estado(void) {
    char h[16], bs[16]; ui_hora(h, sizeof h);
    g_caja(g_inter(16, 1), 24, 0, 100, 40, 0, h, T->tx);
    int en_linea = 1; { FILE *f = fopen("/sys/class/net/wlan0/operstate", "r"); if (f) { char o[16] = ""; if (fgets(o, sizeof o, f) && !strncmp(o, "down", 4)) en_linea = 0; fclose(f); } }
    if (en_linea) g_icono(0xF1EB, 462, 20, 18, T->tx);
    int b = ui_bateria();
    if (b >= 0) {
        snprintf(bs, sizeof bs, "%d %%", b);
        g_caja(g_inter(16, 0), 482, 0, 64, 40, 2, bs, T->tx);
        g_icono(0xF240, 566, 20, 22, T->tx);
    }
}
void ui_fondo(void) { g_rect(0, 0, AN, AL, T->bg); ui_estado(); }
void ui_titulo(const char *t) { g_caja(g_inter(28, 1), 24, 48, 360, 56, 0, t, T->tx); }

void boton(int x, int y, int w, int h, const char *t, int estilo, unsigned ico, int apr) {
    u32 fondo, borde = 0, tinta; int con_borde = 0;
    switch (estilo) {
    case B_PRIM: fondo = apr ? T->press : T->acc; tinta = T->onacc; break;
    case B_SEC: fondo = apr ? T->line : T->card; tinta = T->tx; con_borde = 1; borde = T->line; break;
    default: fondo = apr ? T->accsoft : T->bg; tinta = T->acc; break;
    }
    if (estilo != B_TEXTO || apr) { if (con_borde) g_rr_borde(x, y, w, h, 12, fondo, borde); else g_rr(x, y, w, h, 12, fondo); }
    Fuente *f = g_inter(18, 1); int tw = g_ancho(f, t);
    if (ico) { int gw = 30 + tw, x0 = x + (w - gw) / 2; g_icono(ico, x0 + 10, y + h / 2, 20, tinta); g_caja(f, x0 + 30, y, tw + 4, h, 0, t, tinta); }
    else g_caja(f, x, y, w, h, 1, t, tinta);
}
void ui_barra(int x, int y, int w, int h, double v) {
    if (!(v >= 0)) v = 0;
    if (v > 1) v = 1;
    g_rr(x, y, w, h, h / 2, T->line);
    int a = (int)(w * v + .5); if (a > 0) g_rr(x, y, a < h ? h : a, h, h / 2, T->acc);
}
void ui_deslizante(int x, int y, int w, double v) {
    if (!(v >= 0)) v = 0;
    if (v > 1) v = 1;
    int a = (int)(w * v + .5);
    g_rr(x, y - 3, w, 6, 3, T->line);
    if (a > 0) g_rr(x, y - 3, a < 6 ? 6 : a, 6, 3, T->acc);
    g_rr(x + a - 16, y - 16, 32, 32, 16, T->surf);
    g_rr(x + a - 14, y - 14, 28, 28, 14, T->acc);
}
void ui_interruptor(int x, int y, int on) {
    if (on) { g_rr(x, y, 56, 32, 16, T->acc); g_rr(x + 28, y + 4, 24, 24, 12, T->onacc); }
    else { g_rr_borde(x, y, 56, 32, 16, T->card, T->line); g_rr(x + 4, y + 4, 24, 24, 12, T->tx2); }
}
int ui_chip(int x, int y, const char *t, int activo) {
    Fuente *f = g_inter(17, 1); int w = g_ancho(f, t) + 32;
    if (activo) g_rr(x, y, w, 48, 24, T->acc); else g_rr_borde(x, y, w, 48, 24, T->card, T->line);
    g_caja(f, x, y, w, 48, 1, t, activo ? T->onacc : T->tx);
    return w;
}
void ui_tarjeta(int x, int y, int w, int h, int r) { g_rr_borde(x, y, w, h, r, T->surf, T->line); }
void ui_segmentos(int x, int y, int w, const char **t, int n, int activo) {
    g_rr_borde(x, y, w, 56, 14, T->card, T->line);
    int sw = (w - 8) / n;
    g_rr(x + 4 + activo * sw, y + 4, sw, 48, 10, T->acc);
    Fuente *f = g_inter(17, 1);
    for (int i = 0; i < n; i++) g_caja(f, x + 4 + i * sw, y, sw, 56, 1, t[i], i == activo ? T->onacc : T->tx);
}

static const u32 TONOS[8] = { 0xBDB6A8, 0xD9D3C6, 0xAFA99B, 0xE0DACD, 0xB9B3A5, 0xCFC8BA, 0xC6BFB0, 0xD3CCBD };
static const u32 TONOS_N[8] = { 0x4A402E, 0x3A3124, 0x54482F, 0x33291C, 0x473C29, 0x3D3326, 0x50452F, 0x3F3525 };
const char *ui_titulo_libro(const char *ruta, char *b, size_t n) {
    const Meta *m = meta_get(ruta);
    if (m && m->titulo[0]) { snprintf(b, n, "%s", m->titulo); return b; }
    const char *p = strrchr(ruta, '/'); p = p ? p + 1 : ruta;
    snprintf(b, n, "%s", p); char *e = strrchr(b, '.'); if (e && strlen(e) <= 6) *e = 0;
    return b;
}
const char *ui_autor_libro(const char *ruta) { const Meta *m = meta_get(ruta); return m && m->autor[0] ? m->autor : ""; }
void ui_portada(int x, int y, int w, int h, int r, const char *ruta, const char *titulo, const char *autor, int tono) {
    Tapa *t = ruta ? tapa_get(ruta) : NULL;
    int claro = T->bg == 0xF6F1E7;
    if (t) { g_gris(t->d, t->w, t->h, t->w, x, y, w, h, claro ? 0xFFFFFF : 0xC9BC9C, claro ? 0x000000 : 0x1A150F, r); return; }
    g_rr_borde(x, y, w, h, r, claro ? TONOS[tono & 7] : TONOS_N[tono & 7], T->line);
    u32 tinta = claro ? 0x221E18 : 0xE8CF9E;
    if (w >= 100 && titulo && titulo[0]) {
        g_rect(x + w / 5, y + (w >= 300 ? 52 : h / 8), w * 3 / 5, 2, tinta);
        { int px = w >= 300 ? 22 : w >= 150 ? 19 : 17; g_parrafo(g_serif(px, 1), x + 10, y + (w >= 300 ? 64 : h / 4), w - 20, px + 7, 1, titulo, tinta, 5); }
        if (autor && autor[0]) g_caja(g_inter(w >= 300 ? 18 : 13, 0), x + 6, y + h - 40, w - 12, 24, 1, autor, tinta);
    }
}

static const unsigned NAV_ICO[5] = { 0xF015, 0xF02D, 0xF025, 0xF1DA, 0xF013 };
static const char *NAV_TXT[5] = { "Inicio", "Biblioteca", "Escuchar", "Historial", "Ajustes" };
void nav_dibujar(int activa) {
    g_rect(0, NAV_Y, AN, NAV_H, T->surf);
    g_rect(0, NAV_Y, AN, 1, T->line);
    for (int i = 0; i < 5; i++) {
        int x = i * 120, cx = x + 60, on = i == activa;
        if (on) g_rr(x + 28, NAV_Y + 7, 64, 32, 16, T->accsoft);
        g_icono(NAV_ICO[i], cx, NAV_Y + 23, 22, on ? T->acc : T->tx2);
        g_caja(g_inter(14, on), x, NAV_Y + 42, 120, 20, 1, NAV_TXT[i], on ? T->acc : T->tx2);
    }
}
int nav_tocar(int x, int y) {
    if (y < NAV_Y) return 0;
    if (x < 0) return 1;
    int i = x / 120; if (i > 4) i = 4;
    const Pantalla *d[5] = { &P_inicio, &P_bib, &P_musica, &P_hist, &P_ajustes };
    if (actual != d[i]) ir(d[i]);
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
    int y = y0 + (int64_t)(alto - h) * d->off / (d->contenido - d->visible);
    g_rr(AN - 8, y, 4, h, 2, T->line);
}

/* ---------- acciones ---------- */
int ctl_escribir(const char *ruta, const char *texto) {
    char tmp[PATH_MAX];
    if (snprintf(tmp, sizeof tmp, "%s.XXXXXX", ruta) >= (int)sizeof tmp) { errno = ENAMETOOLONG; return -1; }
    int f = mkostemp(tmp, O_CLOEXEC);
    if (f < 0) return -1;
    size_t n = strlen(texto);
    ssize_t k = write(f, texto, n);
    int err = k == (ssize_t)n ? 0 : k < 0 ? errno : EIO;
    if (close(f) < 0 && !err) err = errno;
    if (!err && rename(tmp, ruta) == 0) return 0;
    if (!err) err = errno;
    unlink(tmp);
    errno = err;
    return -1;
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
void apagar(const char *orden) {
    char t[40]; snprintf(t, sizeof t, "%s\n", orden);
    if (ctl_escribir(RUTA_CONTROL("pedido"), t) < 0) {
        perror("pedido"); ui_mensaje("No se pudo enviar la orden de energía"); return;
    }
    ui_salir(0);
}

/* ---------- bucle ---------- */
static int gx0, gy0, gabajo, gmovio;
static void gabajo_reset(void) { gabajo = 0; gmovio = 0; }
static void ev_abajo(int x, int y) { gabajo = 1; gmovio = 0; gx0 = x; gy0 = y; }
static void ev_mueve(int x, int y) {
    if (!gabajo) return;
    int dx = x - gx0, dy = y - gy0;
    if (!gmovio && (abs(dx) > 18 || abs(dy) > 18)) { gmovio = 1; if (actual->arrastrar && !m_activo) actual->arrastrar(x, y, dx, dy, 0); }
    else if (gmovio && actual->arrastrar && !m_activo) actual->arrastrar(x, y, dx, dy, 1);
    if (gmovio) pendiente = 1;
}
static void ev_arriba(int x, int y) {
    if (!gabajo) return;
    gabajo = 0;
    if (gmovio) { if (actual->arrastrar && !m_activo) actual->arrastrar(x, y, x - gx0, y - gy0, 2); }
    else if (modal_tocar(x, y)) {}
    else if (actual->tocar) actual->tocar(x, y);
    pendiente = 1;
}
#ifdef USA_X
static void evento(XEvent *e) {
    switch (e->type) {
    case Expose: if (e->xexpose.count == 0) { sucio0 = 0; sucio1 = AL; pendiente = 1; } break;
    case ButtonPress: if (e->xbutton.button == 1) ev_abajo(e->xbutton.x, e->xbutton.y); break;
    case MotionNotify: ev_mueve(e->xmotion.x, e->xmotion.y); break;
    case ButtonRelease: if (e->xbutton.button == 1) ev_arriba(e->xbutton.x, e->xbutton.y); break;
    case KeyPress: { KeySym k = XLookupKeysym(&e->xkey, 0); if (k == XK_q && getenv("LECTOR_DEV")) ui_salir(0); else if (actual->tecla) actual->tecla(k); pendiente = 1; } break;
    }
}
#endif

#ifdef SOLO_FB
/* evdev del tactil (ABS_X/ABS_Y/BTN_TOUCH, ya en pixeles 0..599 x 0..1023): se traduce a abajo/mueve/arriba */
static void tactil_leer(void) {
    static int x, y, abajo;
    struct input_event e[32]; ssize_t n;
    while (!fin && (n = read(tf, e, sizeof e)) > 0)
        for (int i = 0; !fin && i < n / (int)sizeof e[0]; i++) {
            if (e[i].type == EV_ABS) { if (e[i].code == ABS_X) x = e[i].value; else if (e[i].code == ABS_Y) y = e[i].value; }
            else if (e[i].type == EV_KEY && e[i].code == BTN_TOUCH) {
                if (e[i].value && !abajo) { abajo = 1; ev_abajo(x, y); }
                else if (!e[i].value && abajo) {
                    abajo = 0;
                    if (access(RUTA_CONTROL("dormido"), F_OK) == 0) gabajo_reset();
                    else ev_arriba(x, y);
                }
            } else if (e[i].type == EV_SYN && abajo) ev_mueve(x, y);
        }
}
#endif
/* Pantalla -> archivo PNG (para pruebas sin pantalla): deflate "almacenado", sin librerias */
static unsigned crc_t[256];
static unsigned crc(unsigned c, const unsigned char *p, size_t n) {
    if (!crc_t[1]) for (unsigned i = 0; i < 256; i++) { unsigned v = i; for (int k = 0; k < 8; k++) v = v & 1 ? 0xedb88320u ^ (v >> 1) : v >> 1; crc_t[i] = v; }
    c = ~c; while (n--) c = crc_t[(c ^ *p++) & 255] ^ (c >> 8); return ~c;
}
static void trozo(FILE *f, const char *tipo, const unsigned char *d, unsigned n) {
    unsigned char h[8] = { n >> 24, n >> 16, n >> 8, n, tipo[0], tipo[1], tipo[2], tipo[3] };
    fwrite(h, 1, 8, f); if (n) fwrite(d, 1, n, f);
    unsigned c = crc(crc(0, h + 4, 4), d, n); unsigned char t[4] = { c >> 24, c >> 16, c >> 8, c }; fwrite(t, 1, 4, f);
}
static void foto(const char *nombre) {
    /* carpeta de control (root, 0700), archivo nuevo y sin seguir enlaces */
    unlink(nombre); int fd = open(nombre, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    FILE *f = fd >= 0 ? fdopen(fd, "wb") : NULL; if (!f) { if (fd >= 0) close(fd); return; }
    size_t fila = 1 + AN * 3, tot = fila * AL;
    unsigned char *raw = malloc(tot), *z = malloc(tot + tot / 65535 * 5 + 64); if (!raw || !z) { free(raw); free(z); fclose(f); return; }
    for (int y = 0; y < AL; y++) { unsigned char *r = raw + y * fila; r[0] = 0;
        for (int x = 0; x < AN; x++) { u32 p = lienzo[y * AN + x]; r[1 + x * 3] = p >> 16; r[2 + x * 3] = p >> 8; r[3 + x * 3] = p; } }
    size_t n = 0; z[n++] = 0x78; z[n++] = 1;
    for (size_t o = 0; o < tot; ) {
        unsigned l = tot - o > 65535 ? 65535 : (unsigned)(tot - o);
        z[n++] = o + l >= tot; z[n++] = l; z[n++] = l >> 8; z[n++] = ~l; z[n++] = (~l) >> 8; memcpy(z + n, raw + o, l); n += l; o += l;
    }
    unsigned a = 1, b = 0; for (size_t i = 0; i < tot; i++) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
    z[n++] = b >> 8; z[n++] = b; z[n++] = a >> 8; z[n++] = a;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    unsigned char ih[13] = { 0, 0, AN >> 8, AN & 255, 0, 0, AL >> 8, AL & 255, 8, 2, 0, 0, 0 };
    trozo(f, "IHDR", ih, 13); trozo(f, "IDAT", z, (unsigned)n); trozo(f, "IEND", NULL, 0);
    fclose(f); free(raw); free(z);
}
static void repintar_ahora(void) {
    if (!pendiente) return;
    pendiente = 0; g_tema(est_noche()); actual->dibujar(); modal_dibujar();
    if (aviso[0]) {
        Fuente *f = g_inter(17, 1); int w = g_ancho(f, aviso) + 48; if (w > 552) w = 552;
        g_rr(AN / 2 - w / 2, NAV_Y - 84, w, 52, 26, T->tx);
        g_caja(f, AN / 2 - w / 2, NAV_Y - 84, w, 52, 1, aviso, T->bg);
    }
    presentar();
    if (actual == &P_leer) leer_presentado();
}
/* Guion de pruebas: tap X Y | arrastrar X0 Y0 X1 Y1 | tecla N | tick | foto archivo.png | espera (no hace nada) */
static void guion_correr(const char *ruta) {
    FILE *f = fopen(ruta, "r"); char l[300]; if (!f) { fprintf(stderr, "sin guion %s\n", ruta); return; }
    repintar_ahora();
    while (fgets(l, sizeof l, f) && !fin) {
        int a, b, c, d; char n[250];
        if (sscanf(l, "tap %d %d", &a, &b) == 2) { ev_abajo(a, b); ev_arriba(a, b); }
        else if (sscanf(l, "arrastrar %d %d %d %d", &a, &b, &c, &d) == 4) {
            ev_abajo(a, b); for (int i = 1; i <= 8; i++) ev_mueve(a + (c - a) * i / 8, b + (d - b) * i / 8); ev_arriba(c, d);
        } else if (sscanf(l, "tecla %d", &a) == 1) { if (actual->tecla) actual->tecla((unsigned long)a); pendiente = 1; }
        else if (sscanf(l, "pagina %d", &a) == 1) leer_ir_pagina(a);
        else if (sscanf(l, "abrir %249[^\n]", n) == 1) abrir_libro(n);
        else if (sscanf(l, "ir %249s", n) == 1) {
            if (!strcmp(n, "inicio")) ir(&P_inicio); else if (!strcmp(n, "bib")) ir(&P_bib); else if (!strcmp(n, "hist")) ir(&P_hist);
            else if (!strcmp(n, "ajustes")) ir(&P_ajustes); else if (!strcmp(n, "wifi")) ir(&P_wifi); else if (!strcmp(n, "musica")) musica_abrir(0);
            else if (!strcmp(n, "audiolibros")) musica_abrir(1); else if (!strcmp(n, "reproductor")) ir(&P_reprod);
            else if (!strcmp(n, "archivos")) ir(&P_arch); else if (!strcmp(n, "terminal")) term_abrir(NULL, NULL); else if (!strcmp(n, "apagar")) menu_energia();
            else if (!strcmp(n, "noche")) { aj.oscuro = 1; } else if (!strcmp(n, "papel")) { aj.oscuro = 0; }
            else if (!strcmp(n, "teclado")) teclado_abrir("Clave de prueba", "", 1, NULL, NULL);
        }
        else if (sscanf(l, "dormir %d", &a) == 1) usleep(a * 1000);
        else if (!strncmp(l, "tick", 4)) { if (actual->reloj) actual->reloj(); }
        else if (sscanf(l, "foto %249s", n) == 1) { repintar_ahora(); foto(n); }
        repintar_ahora();
    }
    fclose(f);
}

static void term(int s) { (void)s; fin = 1; }
static volatile sig_atomic_t pide_foto;
static void usr1(int s) { (void)s; pide_foto = 1; }

/* Botones fisicos: VOL- pasa a la pagina siguiente y VOL+ a la anterior (el X de la tableta no ve /dev/input/event1) */
static int kb_fd = -1;
static void teclas_fisicas(void) {
#ifndef SIN_X
    if (kb_fd < 0) return;
    struct input_event e[16];
    ssize_t n;
    while ((n = read(kb_fd, e, sizeof e)) > 0)
        for (int i = 0; i < n / (int)sizeof e[0]; i++) {
            if (e[i].type != EV_KEY || e[i].value != 1 || access("/run/tableta/dormido", F_OK) == 0) continue;
            int arriba = e[i].code == KEY_VOLUMEUP;
            if (e[i].code != KEY_VOLUMEUP && e[i].code != KEY_VOLUMEDOWN) continue;
            if (actual == &P_leer) { actual->tecla(arriba ? XK_Prior : XK_Next); pendiente = 1; }
            else { char m[40]; snprintf(m, sizeof m, "Volumen %d %%", musica_volumen(arriba ? 10 : -10)); ui_mensaje(m); pendiente = 1; }
        }
#endif
}
/* latido para el vigilante de tinit: si el bucle se cuelga, el archivo deja de actualizarse y la tableta se reinicia */
static int ctl_fd = -1;
static void latido(void) {
    static int creado;
    if (!creado) { int f = open(RUTA_CONTROL("vivo"), O_CREAT | O_WRONLY | O_NOFOLLOW | O_CLOEXEC, 0600); if (f >= 0) close(f); creado = 1; }
    utimensat(AT_FDCWD, RUTA_CONTROL("vivo"), NULL, AT_SYMLINK_NOFOLLOW);
}
int main(int argc, char **argv) {
    signal(SIGUSR1, usr1); signal(SIGTERM, term); signal(SIGINT, term); signal(SIGPIPE, SIG_IGN);
    est_cargar();
    ventana_iniciar();
    const char *fd = getenv("LECTOR_FUENTES");
    g_iniciar(fd ? fd : "/usr/share/fonts/inter");
    g_tema(aj.oscuro);
    if (!g_inter(18, 0) || !g_inter(18, 1) || !g_serif(23, 0) || !g_iconos(22)) return 1;
#ifndef SIN_X
    kb_fd = open("/dev/input/event1", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
#endif
#ifdef SOLO_FB
    ctl_fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (ctl_fd >= 0 && inotify_add_watch(ctl_fd, RUTA_CONTROL(""), IN_DELETE | IN_CREATE | IN_MOVED_TO) < 0) {
        close(ctl_fd); ctl_fd = -1;
    }
#endif
    ir(&P_inicio);
    for (int i = 1; i < argc; i++) { if (!strcmp(argv[i], "--libro") && i + 1 < argc) abrir_libro(argv[++i]); }
    if (getenv("LECTOR_GUION")) { guion_correr(getenv("LECTOR_GUION")); leer_guardar_todo(); est_guardar_hist(); est_guardar_aj(); return 0; }
#ifdef SIN_X
    return 0;
#else
    time_t ult = 0;
    while (!fin) {
#ifdef USA_X
        while (XPending(dpy)) { XEvent e; XNextEvent(dpy, &e); evento(&e); if (fin) break; }
#else
        tactil_leer();
#endif
        if (fin) break;
        if (pide_foto) { pide_foto = 0; foto(RUTA_CONTROL("captura.png")); }
        if (time(NULL) != ult) { ult = time(NULL); latido(); paquetes_tick(); if (ult % 5 == 0) wifi_vigilar(); tapas_trabajando(); if (actual->reloj) actual->reloj(); if (aviso[0] && ult >= aviso_hasta) { aviso[0] = 0; pendiente = 1; } }
        if (!fin) repintar_ahora();
        if (fin) break;
#ifdef USA_X
        struct pollfd p[3] = { { ConnectionNumber(dpy), POLLIN, 0 }, { kb_fd, POLLIN, 0 }, { ui_fd_extra, POLLIN, 0 } };
#else
        struct pollfd p[4] = { { tf, POLLIN, 0 }, { kb_fd, POLLIN, 0 }, { ui_fd_extra, POLLIN, 0 }, { ctl_fd, POLLIN, 0 } };
#endif
#ifdef USA_X
        poll(p, 3, 1000);
#else
        /* con la pantalla apagada basta un despertar cada 5 s (latido); el inotify de /run/tableta avisa al instante cuando se prende */
        poll(p, 4, ctl_fd >= 0 && access("/run/tableta/dormido", F_OK) == 0 ? 5000 : 1000); /* los fd negativos se ignoran */
        if (ctl_fd >= 0 && (p[3].revents & POLLIN)) { char d[512]; while (read(ctl_fd, d, sizeof d) > 0) ; pendiente = 1; }
#endif
        if (p[2].revents && ui_fd_extra >= 0 && ui_extra_leer) ui_extra_leer();
        if (p[1].revents & POLLIN) teclas_fisicas();
    }
    leer_guardar_todo(); est_guardar_hist(); est_guardar_aj(); wifi_cerrar();
    return codigo_salida;
#endif
}
