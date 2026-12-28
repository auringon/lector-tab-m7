/* Terminal propio: libvterm (emulador VT100/xterm) + pty + teclado en pantalla. Reemplaza a xterm/svkbd/X.
   Tambien lo usan "Navegador" (w3m) y "ver archivo" (less). Solo en la tablet (SOLO_FB) o con HAVE_VTERM. */
#include "ui.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>

int ui_fd_extra = -1;               /* fd que el bucle principal debe vigilar ademas del tactil */
void (*ui_extra_leer)(void);
Pantalla P_term;

#if defined(SOLO_FB) || defined(HAVE_VTERM)
#include <vterm.h>
#include <pty.h>
#include <dirent.h>
#include <grp.h>
#include <sys/prctl.h>
#include <termios.h>
#include <sys/ioctl.h>

#define TCW 10                       /* celda 10 x 20 px: 60 columnas x 32 filas */
#define TCH 20
#define TY0 40
#define TCOLS (AN / TCW)
#define TROWS 32
#define KY 694                       /* arriba del teclado */
#define SBMAX 300                    /* lineas de historial (se arrastra hacia abajo para verlas) */
#define COL_FONDO 0x0f1113u
#define COL_TEXTO 0xe6e3dcu

static VTerm *vt; static VTermScreen *vs; static int master = -1; static pid_t hijo;
static const Pantalla *previa; static int ctrl, mayus, pagina, off_sb, cursor_vis = 1, ini_off;
static VTermScreenCell *sb; static int sb_n, sb_ini;   /* anillo de lineas */

static void salida(const char *s, size_t n, void *u) { (void)u; if (master >= 0) { ssize_t r = write(master, s, n); (void)r; } }
static int sb_push(int cols, const VTermScreenCell *c, void *u) {
    (void)u; if (!sb) return 0;
    int k = (sb_ini + sb_n) % SBMAX; if (sb_n == SBMAX) { sb_ini = (sb_ini + 1) % SBMAX; k = (sb_ini + SBMAX - 1) % SBMAX; } else sb_n++;
    VTermScreenCell *d = sb + (size_t)k * TCOLS;
    for (int i = 0; i < TCOLS; i++) { if (i < cols) d[i] = c[i]; else memset(&d[i], 0, sizeof d[i]); }
    return 1;
}
static int prop(VTermProp p, VTermValue *v, void *u) { (void)u; if (p == VTERM_PROP_CURSORVISIBLE) cursor_vis = v->boolean; return 1; }
static const VTermScreenCallbacks CB = { .settermprop = prop, .sb_pushline = sb_push };

static void liberar(void) {
    if (master >= 0) { close(master); master = -1; }
    if (hijo > 0) {
        kill(-hijo, SIGHUP); kill(hijo, SIGKILL);
        while (waitpid(hijo, NULL, 0) < 0 && errno == EINTR) {}
        hijo = 0;
    }
    if (vt) { vterm_free(vt); vt = NULL; }
    free(sb); sb = NULL; sb_n = sb_ini = 0;
    ui_fd_extra = -1; ui_extra_leer = NULL;
}
static void cerrar(void) { liberar(); ir(previa ? previa : &P_inicio); }

static void leer_pty(void) {
    char b[4096]; ssize_t n; int hubo = 0;
    for (int i = 0; i < 16 && master >= 0 && (n = read(master, b, sizeof b)) > 0; i++) { vterm_input_write(vt, b, (size_t)n); hubo = 1; }
    if (master >= 0 && (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR))) { cerrar(); return; }
    if (hubo) { if (off_sb) off_sb = 0; redibujar(); }
}

static int cerrar_heredados(void) {
    DIR *d = opendir("/proc/self/fd");
    if (!d) return -1;
    struct dirent *e;
    while (errno = 0, (e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        int fd = atoi(e->d_name);
        if (fd > 2 && fd != dirfd(d) && close(fd) < 0) break;
    }
    int fallo = errno;
    return closedir(d) < 0 || fallo ? -1 : 0;
}

static void arrancar(const char *cmd, const char *dir, int sinpriv) {
    liberar();
    vt = vterm_new(TROWS, TCOLS);
    if (!vt) goto fallo;
    vterm_set_utf8(vt, 1); vterm_output_set_callback(vt, salida, NULL);
    vs = vterm_obtain_screen(vt);
    if (!vs) goto fallo;
    vterm_screen_enable_altscreen(vs, 1);
    sb = calloc((size_t)SBMAX * TCOLS, sizeof *sb);
    VTermColor fg, bg; vterm_color_rgb(&fg, COL_TEXTO >> 16, COL_TEXTO >> 8 & 255, COL_TEXTO & 255); vterm_color_rgb(&bg, COL_FONDO >> 16, COL_FONDO >> 8 & 255, COL_FONDO & 255);
    vterm_state_set_default_colors(vterm_obtain_state(vt), &fg, &bg);
    vterm_screen_set_callbacks(vs, &CB, NULL); vterm_screen_reset(vs, 1);
    { VTermState *st = vterm_obtain_state(vt); VTermColor c; /* azules y negro mas claros: legibles sobre fondo oscuro */
      vterm_color_rgb(&c, 0x6c, 0x9b, 0xff); vterm_state_set_palette_color(st, 4, &c);
      vterm_color_rgb(&c, 0x8f, 0xb4, 0xff); vterm_state_set_palette_color(st, 12, &c);
      vterm_color_rgb(&c, 0x6a, 0x6e, 0x73); vterm_state_set_palette_color(st, 0, &c); }
    struct winsize ws = { TROWS, TCOLS, 0, 0 };
    hijo = forkpty(&master, NULL, NULL, &ws);
    if (hijo == 0) {
        if (cerrar_heredados()) _exit(126);
        signal(SIGPIPE, SIG_DFL); signal(SIGTERM, SIG_DFL); signal(SIGINT, SIG_DFL);
        setenv("TERM", "xterm-256color", 1); setenv("LANG", "C.UTF-8", 1); setenv("HOME", "/root", 1);
        if (sinpriv) { /* internet: usuario "navegador" sin privilegios (uid 1001); el grupo aid_inet (3003) es lo que Android exige para tener red */
            gid_t gs[1] = { 3003 };
            if (setgroups(1, gs) || setgid(1001) || setuid(1001) || getuid() != 1001 || geteuid() != 1001 || setuid(0) == 0) _exit(126);
            if (prctl(PR_SET_NO_NEW_PRIVS, 1L, 0L, 0L, 0L) || setenv("HOME", "/home/navegador", 1)) _exit(126);
            dir = "/home/navegador";
        }
        if (chdir(dir && *dir ? dir : "/root") && chdir("/")) _exit(126);
        if (cmd) execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); else execl("/bin/sh", "sh", "-l", (char *)NULL);
        _exit(127);
    }
    if (hijo < 0) goto fallo;
    int flags = fcntl(master, F_GETFL);
    if (flags < 0 || fcntl(master, F_SETFL, flags | O_NONBLOCK) < 0 ||
        fcntl(master, F_SETFD, FD_CLOEXEC) < 0) goto fallo;
    ui_fd_extra = master; ui_extra_leer = leer_pty;
    ctrl = mayus = pagina = off_sb = 0; cursor_vis = 1;
    return;
fallo:
    liberar(); ui_mensaje("No se pudo abrir la terminal");
}
/* cmd NULL = shell; dir = carpeta inicial (NULL = /root) */
static void abrir_con(const char *cmd, const char *dir, int sinpriv) {
    if (actual != &P_term) previa = actual;
    arrancar(cmd, dir, sinpriv);
    if (vt) ir(&P_term);
}
void term_abrir(const char *cmd, const char *dir) { abrir_con(cmd, dir, 0); }
void term_abrir_web(const char *cmd) { abrir_con(cmd, NULL, 1); }

/* ---------- teclado en pantalla ---------- */
enum { K_ESC = -1, K_TAB = -2, K_CTRL = -3, K_CC = -4, K_IZQ = -5, K_ABA = -6, K_ARR = -7, K_DER = -8, K_X = -9,
       K_SHIFT = -10, K_BORRA = -11, K_MODO = -12, K_ENTER = -13, K_ESP = -14 };
typedef struct { int x, y, w, h, cod; char et[8]; } Tecla;
static Tecla ks[64]; static int nk;
static void k_add(int x, int y, int w, int cod, const char *et) { if (nk < 64) { Tecla *t = &ks[nk++]; t->x = x; t->y = y; t->w = w; t->h = 58; t->cod = cod; snprintf(t->et, sizeof t->et, "%s", et); } }
static void armar(void) {
    static const char *L[3] = { "qwertyuiop", "asdfghjkl", "zxcvbnm" };
    static const char *S[2][3] = { { "1234567890", "!@#$%^&*()", "-_=+/\\|" }, { "~`<>[]{}\"'", ";:?,.-_=+/", "\\|&*()" } };
    nk = 0;
    static const char *f0[9] = { "Esc", "Tab", "Ctrl", "^C", "←", "↓", "↑", "→", "✕" };
    static const int c0[9] = { K_ESC, K_TAB, K_CTRL, K_CC, K_IZQ, K_ABA, K_ARR, K_DER, K_X };
    for (int i = 0; i < 9; i++) k_add(4 + i * 66, KY, 62, c0[i], f0[i]);
    for (int f = 0; f < 3; f++) {
        const char *r = pagina ? S[pagina - 1][f] : L[f]; int n = (int)strlen(r);
        int x0 = f == 2 ? 90 : f == 1 ? 4 + (10 - n) * 30 : 4, paso = f == 2 ? 57 : 59.5;
        for (int c = 0; c < n; c++) { char e[2] = { r[c], 0 }; if (mayus && !pagina && f < 3) e[0] -= 32; k_add(x0 + (int)(c * (f == 2 ? 57.0 : 59.5)), KY + 64 * (f + 1), 54, (unsigned char)e[0], e); (void)paso; }
    }
    k_add(4, KY + 64 * 3, 80, K_SHIFT, pagina ? (pagina == 1 ? "#+=" : "123") : "⇧");
    k_add(490, KY + 64 * 3, 106, K_BORRA, "⌫");
    k_add(4, KY + 64 * 4, 80, K_MODO, pagina ? "abc" : "?123");
    k_add(90, KY + 64 * 4, 54, '/', "/"); k_add(150, KY + 64 * 4, 54, '-', "-");
    k_add(210, KY + 64 * 4, 210, K_ESP, "");
    k_add(426, KY + 64 * 4, 54, '.', "."); k_add(486, KY + 64 * 4, 110, K_ENTER, "Enter");
}
static void tecla_dib(const Tecla *t) {
    int act = (t->cod == K_CTRL && ctrl) || (t->cod == K_SHIFT && mayus && !pagina), esp = t->cod < 0 && t->cod != K_ESP;
    u32 fondo = act ? T->acc : t->cod == K_ENTER ? T->accsoft : esp ? T->line : T->card;
    g_rr_borde(t->x, t->y, t->w, t->h, 10, fondo, T->line);
    if (t->cod == K_X || t->cod == K_BORRA) g_icono(t->cod == K_X ? 0xF00D : 0xF177, t->x + t->w / 2, t->y + t->h / 2, 22, T->tx);
    else g_caja(g_inter(20, esp), t->x, t->y, t->w, t->h, 1, t->et, act ? T->onacc : T->tx);
}

static void enviar_codigo(int cod) {
    VTermModifier m = ctrl ? VTERM_MOD_CTRL : VTERM_MOD_NONE;
    if (cod > 0) { vterm_keyboard_unichar(vt, (uint32_t)cod, m); if (mayus) mayus = 0; }
    else switch (cod) {
        case K_ESC: vterm_keyboard_key(vt, VTERM_KEY_ESCAPE, m); break;
        case K_TAB: vterm_keyboard_key(vt, VTERM_KEY_TAB, m); break;
        case K_CC: vterm_keyboard_unichar(vt, 'c', VTERM_MOD_CTRL); break;
        case K_IZQ: vterm_keyboard_key(vt, VTERM_KEY_LEFT, m); break;
        case K_DER: vterm_keyboard_key(vt, VTERM_KEY_RIGHT, m); break;
        case K_ARR: vterm_keyboard_key(vt, VTERM_KEY_UP, m); break;
        case K_ABA: vterm_keyboard_key(vt, VTERM_KEY_DOWN, m); break;
        case K_BORRA: vterm_keyboard_key(vt, VTERM_KEY_BACKSPACE, m); break;
        case K_ENTER: vterm_keyboard_key(vt, VTERM_KEY_ENTER, m); break;
        case K_ESP: vterm_keyboard_unichar(vt, ' ', m); break;
    }
    if (cod != K_CTRL) ctrl = 0;
}

/* ---------- dibujo ---------- */
static const VTermScreenCell *celda_de(int fila, int col, VTermScreenCell *tmp) {
    int v = fila - off_sb;
    if (v >= 0) { VTermPos p = { v, col }; vterm_screen_get_cell(vs, p, tmp); return tmp; }
    int k = sb_n + v; if (k < 0) { memset(tmp, 0, sizeof *tmp); return tmp; }
    return sb + (size_t)((sb_ini + k) % SBMAX) * TCOLS + col;
}
static u32 rgb_de(VTermColor c, u32 pordef, int es_def) {
    if (es_def) return pordef;
    vterm_screen_convert_color_to_rgb(vs, &c);
    return (u32)(c.rgb.red << 16 | c.rgb.green << 8 | c.rgb.blue);
}
static void t_dibujar(void) {
    ui_fondo();
    g_rect(0, TY0, AN, KY - TY0, COL_FONDO);
    if (vt) {
        VTermPos cp; vterm_state_get_cursorpos(vterm_obtain_state(vt), &cp);
        Fuente *fn = g_mono(16, 0), *fb = g_mono(16, 1);
        for (int r = 0; r < TROWS; r++) for (int c = 0; c < TCOLS; c++) {
            VTermScreenCell tmp; const VTermScreenCell *ce = celda_de(r, c, &tmp);
            if (ce->chars[0] == (uint32_t)-1) continue;
            u32 fg = rgb_de(ce->fg, COL_TEXTO, VTERM_COLOR_IS_DEFAULT_FG(&ce->fg)), bg = rgb_de(ce->bg, COL_FONDO, VTERM_COLOR_IS_DEFAULT_BG(&ce->bg));
            if (ce->attrs.reverse) { u32 t = fg; fg = bg; bg = t; }
            int es_cur = cursor_vis && !off_sb && r == cp.row && c == cp.col;
            if (es_cur) { u32 t = fg; fg = bg; bg = t; }
            if (bg == COL_FONDO && ce->chars[0] <= ' ' && !es_cur) continue;
            g_celda(ce->attrs.bold ? fb : fn, c * TCW, TY0 + r * TCH, ce->width > 1 ? 2 * TCW : TCW, TCH, ce->chars[0], fg, bg, ce->attrs.underline);
        }
    }
    g_rect(0, KY - 8, AN, AL - KY + 8, T->surf); g_rect(0, KY - 8, AN, 1, T->line);
    armar(); for (int i = 0; i < nk; i++) tecla_dib(&ks[i]);
}
static void t_tocar(int x, int y) {
    if (y < KY - 6) return;
    armar();
    for (int i = 0; i < nk; i++) {
        const Tecla *t = &ks[i];
        if (x < t->x - 2 || x >= t->x + t->w + 2 || y < t->y - 3 || y >= t->y + t->h + 3) continue;
        off_sb = 0;
        switch (t->cod) {
        case K_X: cerrar(); return;
        case K_CTRL: ctrl = !ctrl; break;
        case K_SHIFT: if (pagina) pagina = pagina == 1 ? 2 : 1; else mayus = !mayus; break;
        case K_MODO: pagina = pagina ? 0 : 1; break;
        default: enviar_codigo(t->cod);
        }
        redibujar(); return;
    }
}
static void t_arrastrar(int x, int y, int dx, int dy, int fase) {
    (void)x; (void)y; (void)dx;
    if (y >= KY - 8 && fase == 0) return;
    if (fase == 0) ini_off = off_sb;
    int n = ini_off + dy / TCH; if (n < 0) n = 0; if (n > sb_n) n = sb_n; off_sb = n;
}
static void t_reloj(void) { if (hijo > 0 && waitpid(hijo, NULL, WNOHANG) == hijo) { hijo = 0; leer_pty(); if (master >= 0) cerrar(); } }
Pantalla P_term = { t_dibujar, t_tocar, t_arrastrar, t_reloj, NULL, NULL };

#else
void term_abrir(const char *cmd, const char *dir) { (void)cmd; (void)dir; ui_mensaje("Terminal no disponible en esta compilacion"); }
void term_abrir_web(const char *cmd) { (void)cmd; ui_mensaje("Terminal no disponible en esta compilacion"); }
Pantalla P_term = { NULL, NULL, NULL, NULL, NULL, NULL };
#endif
