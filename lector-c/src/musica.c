/* Musica y audiolibros: lista de archivos + reproductor. El motor es mpv (lo arranca "tableta musica start" y lo
 * vigila el demonio de t_musica.c, que guarda la posicion de cada archivo). Aqui solo se le habla por su socket JSON. */
#include "ui.h"
#include "estado.h"
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define SOCK RUTA_CONTROL("musica.sock")
static const char *posf(void) { const char *e = getenv("LECTOR_POS"); return e ? e : "/root/.config/koreader/musica-posiciones.tsv"; }
#define POS posf()
#define RH 88
typedef struct { char ruta[700], nombre[260], carpeta[120]; double guardado, dur; int orden; } Pista;
static Pista *pistas; static int np, cap; static int modo; /* 0 musica, 1 audiolibros */
static Despl desp; static int actual_i = -1;
static double pos, dur; static int pausa = 1, vivo, cargado, vol = 50;
static char ruta_act[700];

/* ---------- mpv ---------- */
static int ipc(const char *cmd, char *resp, int n) {
    int s = socket(AF_UNIX, SOCK_STREAM, 0); if (s < 0) return -1;
    struct sockaddr_un a = { AF_UNIX }; snprintf(a.sun_path, sizeof a.sun_path, "%s", SOCK);
    struct timeval tv = { 0, 200000 }; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    if (connect(s, (void *)&a, sizeof a)) { close(s); return -1; }
    char m[1200]; int l = snprintf(m, sizeof m, "%s\n", cmd);
    int ok = l > 0 && (size_t)l < sizeof m && send(s, m, l, MSG_NOSIGNAL) == l, got = 0;
    static char buf[16384]; int bl = 0;
    while (ok && bl < (int)sizeof buf - 1) {
        int k = (int)read(s, buf + bl, sizeof buf - 1 - bl); if (k <= 0) break; bl += k; buf[bl] = 0;
        char *p = strstr(buf, "\"request_id\":7"); if (p) { char *i0 = p; while (i0 > buf && i0[-1] != '\n') i0--; char *e = strchr(p, '\n'); if (!e) continue; *e = 0; if (resp) snprintf(resp, n, "%s", i0); got = 1; break; }
    }
    close(s); return got ? 0 : -1;
}
static int prop(const char *nombre, char *out, int n) {
    char c[200], r[1024]; snprintf(c, sizeof c, "{\"command\":[\"get_property\",\"%s\"],\"request_id\":7}", nombre);
    if (ipc(c, r, sizeof r)) return -1;
    char *d = strstr(r, "\"data\":"); if (!d || strstr(r, "\"error\":\"success\"") == NULL) return -1;
    d += 7; if (*d == '"') { d++; char *e = strchr(d, '"'); if (e) *e = 0; } else { int k = (int)strcspn(d, ",}"); d[k] = 0; }
    snprintf(out, n, "%s", d); return 0;
}
static void orden(const char *c) { char b[1500]; snprintf(b, sizeof b, "{\"command\":%s,\"request_id\":7}", c); ipc(b, NULL, 0); }
static int arrancar(void) {
    char t[40]; if (!prop("idle-active", t, sizeof t)) return 0;
    ui_ocupado("Iniciando el reproductor...");
    ui_correr("if [ -x /root/tableta ]; then /root/tableta musica start; else sh /root/musica.sh start; fi > /dev/null 2>&1");
    for (int i = 0; i < 14; i++) { if (!prop("idle-active", t, sizeof t)) return 0; usleep(400000); }
    return -1;
}

/* ---------- lista ---------- */
static const char *AUD[] = { "mp3", "m4a", "m4b", "aac", "ogg", "oga", "opus", "flac", "wav", NULL };
static int es_audio(const char *n) { const char *e = strrchr(n, '.'); if (!e) return 0; for (int i = 0; AUD[i]; i++) if (!strcasecmp(e + 1, AUD[i])) return 1; return 0; }
static int cmp(const void *a, const void *b) { return strcasecmp(((const Pista *)a)->ruta, ((const Pista *)b)->ruta); }
static void rec(const char *dir, const char *rel) {
    DIR *d = opendir(dir); if (!d) return; struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.' || strpbrk(e->d_name, "\r\n")) continue;
        char r[700]; if (snprintf(r, sizeof r, "%s/%s", dir, e->d_name) >= (int)sizeof r) continue;
        struct stat st; if (lstat(r, &st)) continue;
        if (S_ISLNK(st.st_mode) && (stat(r, &st) || !S_ISREG(st.st_mode))) continue;
        if (S_ISDIR(st.st_mode)) { char rr[300]; snprintf(rr, sizeof rr, "%s%s%s", rel, *rel ? "/" : "", e->d_name); rec(r, rr); }
        else if (S_ISREG(st.st_mode) && es_audio(e->d_name)) {
            if (np == cap) { cap = cap ? cap * 2 : 64; pistas = XREALLOC(pistas, cap * sizeof *pistas); }
            Pista *p = &pistas[np++]; memset(p, 0, sizeof *p); snprintf(p->ruta, sizeof p->ruta, "%s", r);
            snprintf(p->nombre, sizeof p->nombre, "%s", e->d_name); char *x = strrchr(p->nombre, '.'); if (x) *x = 0;
            snprintf(p->carpeta, sizeof p->carpeta, "%s", rel);
        }
    }
    closedir(d);
}
static void cargar_pos(void) {
    FILE *f = fopen(POS, "r"); if (!f) return; char l[900]; int ln = 0;
    while (fgets(l, sizeof l, f)) { ln++;
        char *t[5]; char *p = l; int k = 0; t[0] = p; while (k < 4 && (p = strchr(p, '\t'))) { *p++ = 0; t[++k] = p; } if (k < 3) continue;
        for (int i = 0; i < np; i++) if (!strcmp(pistas[i].ruta, t[0])) {
            struct stat st; if (!stat(pistas[i].ruta, &st) && atol(t[1]) == (long)st.st_size && atol(t[2]) == (long)st.st_mtime) { pistas[i].orden = ln; pistas[i].guardado = atof(t[3]); pistas[i].dur = k >= 4 ? atof(t[4]) : 0; }
        }
    }
    fclose(f);
}
static void escanear(void) {
    np = 0; char d[700];
    snprintf(d, sizeof d, "%s/%s", LIBROS, modo ? "Audiolibros" : "Musica"); rec(d, "");
    if (np > 1) qsort(pistas, np, sizeof *pistas, cmp);
    cargar_pos(); actual_i = -1;
    for (int i = 0; i < np; i++) if (!strcmp(pistas[i].ruta, ruta_act)) actual_i = i;
}
static void hms(double s, char *b, int n) { int t = (int)s; if (t >= 3600) snprintf(b, n, "%d:%02d:%02d", t / 3600, t / 60 % 60, t % 60); else snprintf(b, n, "%d:%02d", t / 60, t % 60); }

static void estado_leer(void) {
    char t[700]; int antes = vivo;
    vivo = !prop("idle-active", t, sizeof t); if (!vivo) { cargado = 0; return; }
    cargado = !strcmp(t, "false");
    if (!cargado) return;
    if (!prop("time-pos", t, sizeof t)) pos = atof(t);
    if (!prop("duration", t, sizeof t)) dur = atof(t);
    if (!prop("pause", t, sizeof t)) pausa = !strcmp(t, "true");
    if (!prop("path", t, sizeof t) && strcmp(t, ruta_act)) {
        snprintf(ruta_act, sizeof ruta_act, "%s", t); actual_i = -1;
        for (int i = 0; i < np; i++) if (!strcmp(pistas[i].ruta, t)) actual_i = i;
    }
    (void)antes;
}
static void reproducir(int i, double desde) {
    if (i < 0 || i >= np) return;
    if (arrancar()) { ui_mensaje("No se pudo iniciar el reproductor"); return; }
    size_t bytes = 1;
    for (int k = 0; k < np; k++) bytes += strlen(pistas[k].ruta) + 1;
    char *buf = malloc(bytes); if (!buf) return;
    char *p = buf;
    for (int k = 0; k < np; k++) {
        size_t n = strlen(pistas[k].ruta);
        memcpy(p, pistas[k].ruta, n); p += n; *p++ = '\n';
    }
    *p = 0;
    int error = ctl_escribir(RUTA_CONTROL("musica.m3u"), buf); free(buf);
    if (error) { ui_mensaje("No se pudo escribir la lista"); return; }
    char c[400];
    snprintf(c, sizeof c, "[\"set_property\",\"loop-playlist\",\"%s\"]", modo ? "no" : "inf"); orden(c);
    snprintf(c, sizeof c, "[\"set_property\",\"volume\",%d]", vol); orden(c);
    snprintf(c, sizeof c, "[\"script-message\",\"tocar\",\"%d\",\"%d\",\"0\"]", i, (int)desde); orden(c);
    actual_i = i; pausa = 0; cargado = 1; pos = desde > 0 ? desde : 0; snprintf(ruta_act, sizeof ruta_act, "%s", pistas[i].ruta);
    redibujar();
}
static void alternar(void) {
    if (!cargado || !vivo) { int i = actual_i >= 0 ? actual_i : 0; if (np) reproducir(i, pistas[i].guardado > 5 ? pistas[i].guardado : 0); return; }
    orden(pausa ? "[\"set_property\",\"pause\",false]" : "[\"set_property\",\"pause\",true]"); pausa = !pausa;
}
static void saltar(int d) {
    if (np == 0) return; int i = actual_i < 0 ? 0 : (actual_i + d + np) % np;
    reproducir(i, pistas[i].guardado > 5 ? pistas[i].guardado : 0);
}
static void buscar_rel(int s) { char c[100]; snprintf(c, sizeof c, "[\"seek\",%d,\"relative\"]", s); orden(c); pos += s; if (pos < 0) pos = 0; }
static void buscar_abs(double f) { if (dur <= 0) return; char c[100]; snprintf(c, sizeof c, "[\"seek\",%.1f,\"absolute\"]", f * dur); orden(c); pos = f * dur; }
static void volumen(int d) { vol += d; if (vol < 0) vol = 0; if (vol > 100) vol = 100; char c[100]; snprintf(c, sizeof c, "[\"set_property\",\"volume\",%d]", vol); orden(c); }
int musica_volumen(int d) { volumen(d); return vol; }

/* ---------- pistas guardadas (sin depender de la lista que se esta viendo) ---------- */
typedef struct { char ruta[700], nombre[200]; double pos, dur; } Guardada;
static int guardadas_leer(Guardada *o, int max);
/* Inicio la pide cada segundo: se relee el archivo solo si cambio o pasaron 5 s (antes: abrir y hacer stat de cada linea cada segundo) */
static int guardadas(Guardada *o, int max) {
    static Guardada cg[100]; static int cn = -1; static time_t ct, cm; static off_t cs;
    struct stat st; time_t ahora = time(NULL);
    int hay = !stat(POS, &st);
    if (cn < 0 || max > 100 || (hay ? (st.st_mtime != cm || st.st_size != cs) : (cm != 0 || cs != 0)) || ahora - ct >= 5) {
        if (max > 100) return guardadas_leer(o, max);
        cn = guardadas_leer(cg, 100); ct = ahora; cm = hay ? st.st_mtime : 0; cs = hay ? st.st_size : 0;
    }
    int n = cn < max ? cn : max; memcpy(o, cg, (size_t)n * sizeof *o); return n;
}
static int guardadas_leer(Guardada *o, int max) { /* audiolibros con posicion guardada, en el orden del archivo */
    FILE *f = fopen(POS, "r"); if (!f) return 0; char l[900], pre[320]; int n = 0;
    snprintf(pre, sizeof pre, "%s/Audiolibros/", LIBROS);
    while (n < max && fgets(l, sizeof l, f)) {
        char *t[5]; char *p = l; int k = 0; t[0] = p; while (k < 4 && (p = strchr(p, '\t'))) { *p++ = 0; t[++k] = p; }
        if (k < 3 || strncmp(t[0], pre, strlen(pre))) continue;
        struct stat st; if (stat(t[0], &st) || atol(t[1]) != (long)st.st_size || atol(t[2]) != (long)st.st_mtime) continue;
        double ps = atof(t[3]); if (ps <= 5) continue;
        Guardada *g = &o[n++]; snprintf(g->ruta, sizeof g->ruta, "%s", t[0]); g->pos = ps; g->dur = k >= 4 ? atof(t[4]) : 0;
        const char *b = strrchr(t[0], '/'); snprintf(g->nombre, sizeof g->nombre, "%s", b ? b + 1 : t[0]);
        char *x = strrchr(g->nombre, '.'); if (x) *x = 0;
    }
    fclose(f); return n;
}
static void quedan(double pos_, double dur_, char *b, int n) {
    if (dur_ <= 0) { char h[24]; hms(pos_, h, sizeof h); snprintf(b, n, "Retomar en %s", h); return; }
    int m = (int)((dur_ - pos_) / 60 + .5);
    if (m >= 60) snprintf(b, n, "quedan %d h %02d min", m / 60, m % 60); else snprintf(b, n, "quedan %d min", m);
}
int audio_historial(char *ruta, int nr, char *titulo, int nt, double *frac, int i) {
    static Guardada g[100]; int n = guardadas(g, 100);
    if (i < 0 || i >= n) return 0;
    Guardada *x = &g[n - 1 - i]; snprintf(ruta, nr, "%s", x->ruta); snprintf(titulo, nt, "%s", x->nombre); *frac = x->dur > 0 ? x->pos / x->dur : 0; return 1;
}
/* Para el mini reproductor de Inicio: lo que suena ahora o lo ultimo guardado. */
int musica_resumen(char *titulo, int nt, char *detalle, int nd, double *frac, int *sonando, char *ruta, int nr) {
    static Guardada g[100];
    estado_leer();
    if (vivo && cargado && ruta_act[0]) {
        const char *b = strrchr(ruta_act, '/'); snprintf(titulo, nt, "%s", b ? b + 1 : ruta_act); char *x = strrchr(titulo, '.'); if (x) *x = 0;
        quedan(pos, dur, detalle, nd); *frac = dur > 0 ? pos / dur : 0; *sonando = !pausa; snprintf(ruta, nr, "%s", ruta_act); return 1;
    }
    int n = guardadas(g, 100); if (!n) return 0;
    Guardada *x = &g[n - 1]; snprintf(titulo, nt, "%s", x->nombre); quedan(x->pos, x->dur, detalle, nd);
    *frac = x->dur > 0 ? x->pos / x->dur : 0; *sonando = 0; snprintf(ruta, nr, "%s", x->ruta); return 1;
}
static void reanudar_guardada(void);
void musica_alternar(void) {
    estado_leer();
    if (vivo && cargado) { alternar(); return; }
    reanudar_guardada();
}

/* ---------- velocidad y temporizador ---------- */
static const char *VEL[6] = { "1.0", "1.25", "1.5", "1.75", "2.0", "0.75" };
static const char *VEL_T[6] = { "1×", "1,25×", "1,5×", "1,75×", "2×", "0,75×" };
static int vel_i;
static const int DORMIR_MIN[] = { 0, 15, 30, 45 };
static int dormir_i, dormir_restante;

static void velocidad_ciclo(void) {
    int siguiente = (vel_i + 1) % 6;
    char c[100], r[128];
    snprintf(c, sizeof c, "{\"command\":[\"set_property\",\"speed\",%s],\"request_id\":7}", VEL[siguiente]);
    if (!ipc(c, r, sizeof r) && strstr(r, "\"error\":\"success\"")) {
        vel_i = siguiente;
        redibujar();
    }
}
static void dormir_ciclo(void) {
    if (arrancar()) { ui_mensaje("No se pudo iniciar el reproductor"); return; }
    int siguiente = (dormir_i + 1) % 4;
    char c[120], r[128];
    snprintf(c, sizeof c, "{\"command\":[\"script-message\",\"dormir\",\"%d\"],\"request_id\":7}", DORMIR_MIN[siguiente]);
    if (ipc(c, r, sizeof r) || !strstr(r, "\"error\":\"success\"")) {
        ui_mensaje("No se pudo enviar el temporizador");
        return;
    }
    dormir_i = siguiente;
    dormir_restante = DORMIR_MIN[siguiente];
    redibujar();
}
static void dormir_leer(void) {
    int indice = 0, restante = 0, minutos;
    long long plazo;
    FILE *f = fopen(RUTA_CONTROL("musica-sueno"), "r");
    if (f) {
        struct timespec ahora;
        if (fscanf(f, "%d %lld", &minutos, &plazo) == 2 && clock_gettime(CLOCK_MONOTONIC, &ahora) == 0) {
            long long falta = plazo - (ahora.tv_sec * 1000LL + ahora.tv_nsec / 1000000L);
            for (int i = 1; i < 4; i++) {
                if (minutos == DORMIR_MIN[i] && falta > 0 && falta <= minutos * 60000LL) {
                    indice = i;
                    restante = (int)((falta + 59999) / 60000);
                    break;
                }
            }
        }
        fclose(f);
    }
    if (indice != dormir_i || restante != dormir_restante) {
        dormir_i = indice;
        dormir_restante = restante;
        redibujar();
    }
}

/* ---------- Escuchar: lista ---------- */
static void ficha(int i, int y, int tono) {
    Pista *p = &pistas[i]; char b[100], h[24];
    ui_portada(24, y + 8, 64, 64, 4, NULL, "", "", tono);
    g_caja(g_inter(18, 1), 104, y + 4, 380, 28, 0, p->nombre, i == actual_i ? T->acc : T->tx);
    if (p->guardado > 5) { quedan(p->guardado, p->dur, b, sizeof b); if (p->carpeta[0]) { char c[160]; snprintf(c, sizeof c, "%s · %s", p->carpeta, b); snprintf(b, sizeof b, "%s", c); } }
    else if (p->carpeta[0]) snprintf(b, sizeof b, "%s", p->carpeta); else { hms(p->dur, h, sizeof h); snprintf(b, sizeof b, "%s", p->dur > 0 ? h : "Sin escuchar"); }
    g_caja(g_inter(15, 0), 104, y + 32, 380, 24, 0, b, T->tx2);
    if (p->guardado > 5 && p->dur > 0) { char pc[16]; ui_barra(104, y + 64, 380, 4, p->guardado / p->dur); snprintf(pc, sizeof pc, "%d %%", (int)(p->guardado * 100 / p->dur + .5)); g_caja(g_inter(15, 1), 496, y + 4, 80, 28, 2, pc, T->acc); }
}
static int tiene_retomar(void) { for (int i = 0; i < np; i++) if (pistas[i].guardado > 5) return 1; return actual_i >= 0 && cargado; }
static int mas_reciente(void) { /* la pista que suena o la ultima con posicion guardada */
    if (actual_i >= 0 && cargado) return actual_i;
    int r = -1, mo = -1; for (int i = 0; i < np; i++) if (pistas[i].guardado > 5 && pistas[i].orden > mo) { mo = pistas[i].orden; r = i; } return r;
}
static int lista_y(void) { return tiene_retomar() ? 392 : 184; }
static void m_dibujar(void) {
    char b[100], h[24], h2[24];
    ui_fondo(); ui_titulo("Escuchar");
    int y0 = lista_y(), base = y0 + 48;
    int alto = NAV_Y - base; desp.visible = alto; desp.contenido = np * RH; despl_limitar(&desp);
    for (int i = 0; i < np; i++) { int y = base + i * RH - desp.off; if (y + RH < base || y > NAV_Y) continue; ficha(i, y, i); g_rect(104, y + RH - 1, 472, 1, T->line); }
    if (!np) g_caja(g_inter(18, 0), 24, base + 60, 552, 40, 1, modo ? "No hay audiolibros en Audiolibros/" : "No hay música en Musica/", T->tx2);
    g_rect(0, 112, AN, base - 112, T->bg);
    const char *tn[2] = { "Audiolibros", "Música" }; ui_segmentos(24, 112, 552, tn, 2, modo ? 0 : 1);
    int r = mas_reciente();
    if (tiene_retomar() && r >= 0) {
        Pista *p = &pistas[r];
        ui_tarjeta(24, 184, 552, 192, 16);
        ui_portada(40, 200, 128, 128, 8, NULL, p->carpeta[0] ? p->carpeta : p->nombre, "", 0);
        g_caja(g_inter(15, 1), 188, 200, 372, 24, 0, cargado && !pausa && r == actual_i ? "Escuchando" : "Retomar", T->acc);
        g_caja(g_inter(22, 1), 188, 226, 372, 32, 0, p->nombre, T->tx);
        double ps = r == actual_i && cargado ? pos : p->guardado, du = r == actual_i && cargado && dur > 0 ? dur : p->dur;
        hms(ps, h, sizeof h); hms(du, h2, sizeof h2);
        if (du > 0) snprintf(b, sizeof b, "%s de %s", h, h2); else snprintf(b, sizeof b, "En %s", h);
        g_caja(g_inter(15, 0), 188, 260, 372, 24, 0, b, T->tx2);
        ui_barra(188, 290, 372, 6, du > 0 ? ps / du : 0);
        boton(188, 304, 372, 56, cargado && !pausa && r == actual_i ? "Pausar" : "Reanudar", B_PRIM, cargado && !pausa && r == actual_i ? 0xF04C : 0xF04B, 0);
    }
    g_caja(g_inter(20, 1), 24, y0, 400, 32, 0, modo ? "Audiolibros" : "Música", T->tx);
    nav_dibujar(2);
}
static void reproducir_pista(int i) { reproducir(i, pistas[i].guardado > 5 ? pistas[i].guardado : 0); ir(&P_reprod); }
static void reanudar_guardada(void) {
    static Guardada g[100]; int n = guardadas(g, 100); if (!n) return;
    modo = 1; escanear(); int k = -1; for (int i = 0; i < np; i++) if (!strcmp(pistas[i].ruta, g[n - 1].ruta)) k = i;
    if (k >= 0) reproducir_pista(k);
}
static void m_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    if (y >= 112 && y < 168) { int m = x < 300; if (m != modo) { modo = m; escanear(); desp.off = 0; } return; }
    int r = mas_reciente();
    if (tiene_retomar() && r >= 0 && y >= 184 && y < 376) {
        if (y >= 304 && x >= 188) { if (cargado && r == actual_i) { alternar(); } else reproducir_pista(r); }
        else ir(&P_reprod);
        return;
    }
    int base = lista_y() + 48, i = (y - base + desp.off) / RH;
    if (y < base || y >= NAV_Y || i < 0 || i >= np) return;
    reproducir_pista(i);
}
static void m_arr(int x, int y, int dx, int dy, int fase) { (void)x; (void)y; (void)dx; despl_arrastrar(&desp, dy, fase); }
static void m_reloj(void) { double p0 = pos; int c0 = cargado, a0 = actual_i, ps0 = pausa; estado_leer(); if (p0 != pos || c0 != cargado || a0 != actual_i || ps0 != pausa) redibujar(); }
static void m_entrar(void) { estado_leer(); if (!pistas) escanear(); desp.off = 0; }
Pantalla P_musica = { m_dibujar, m_tocar, m_arr, m_reloj, m_entrar, NULL };
void musica_abrir(int audiolibros) { if (modo != audiolibros || !pistas) { modo = audiolibros; escanear(); } else cargar_pos(); ir(&P_musica); }

/* ---------- Escuchar: reproductor ---------- */
static void r_dibujar(void) {
    char b[100], h[24];
    ui_fondo();
    g_icono(0xF053, 36, 76, 22, T->tx);
    g_caja(g_inter(18, 1), 80, 48, 440, 56, 1, "Escuchando", T->tx);
    g_icono(0xF03A, 548, 76, 22, T->tx);
    int ix = actual_i >= 0 && actual_i < np && cargado ? actual_i : mas_reciente();
    Pista *p = ix >= 0 ? &pistas[ix] : NULL;
    double ps = cargado && ix == actual_i ? pos : (p ? p->guardado : 0), du = cargado && ix == actual_i && dur > 0 ? dur : (p ? p->dur : 0);
    const char *obra = p ? (p->carpeta[0] ? p->carpeta : p->nombre) : "Nada en reproducción";
    ui_portada(120, 128, 360, 360, 8, NULL, obra, "", 0);
    g_caja(g_inter(26, 1), 24, 508, 552, 40, 1, obra, T->tx);
    g_caja(g_inter(18, 0), 24, 548, 552, 28, 1, modo ? "Audiolibro" : "Música", T->tx2);
    g_caja(g_inter(17, 1), 24, 580, 552, 26, 1, p && p->carpeta[0] ? p->nombre : "", T->acc);
    ui_deslizante(24, 650, 552, du > 0 ? ps / du : 0);
    hms(ps, h, sizeof h); g_caja(g_inter(15, 0), 24, 680, 200, 24, 0, h, T->tx2);
    hms(du > ps ? du - ps : 0, h, sizeof h); snprintf(b, sizeof b, "−%s", h); g_caja(g_inter(15, 0), 376, 680, 200, 24, 2, b, T->tx2);
    g_icono(0xF048, 112, 770, 26, T->tx);
    g_icono(0xF0E2, 200, 770, 34, T->tx); g_caja(g_inter(14, 1), 184, 756, 32, 28, 1, "30", T->tx);
    g_rr(256, 726, 88, 88, 44, T->acc); g_icono(pausa || !cargado ? 0xF04B : 0xF04C, 300 + (pausa || !cargado ? 2 : 0), 770, 34, T->onacc);
    g_icono(0xF01E, 400, 770, 34, T->tx); g_caja(g_inter(14, 1), 384, 756, 32, 28, 1, "30", T->tx);
    g_icono(0xF051, 488, 770, 26, T->tx);
    boton(24, 846, 168, 56, VEL_T[vel_i], B_SEC, 0, 0);
    if (dormir_i) snprintf(b, sizeof b, "%d min", dormir_restante);
    else snprintf(b, sizeof b, "Dormir");
    boton(216, 846, 168, 56, b, B_SEC, 0xF186, 0);
    boton(408, 846, 168, 56, "Capítulos", B_SEC, 0xF03A, 0);
    g_icono(0xF027, 36, 934, 18, T->tx2); g_icono(0xF028, 564, 934, 22, T->tx2);
    ui_deslizante(64, 934, 472, vol / 100.0);
    nav_dibujar(2);
}
static void r_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    if (y < 112) { if (x < 80 || x >= 500) ir(&P_musica); return; }
    if (y >= 626 && y < 674) { buscar_abs(x < 24 ? 0 : x > 576 ? 1 : (x - 24) / 552.0); return; }
    if (y >= 722 && y < 820) {
        if (x < 156) saltar(-1); else if (x < 250) buscar_rel(-30); else if (x < 350) alternar(); else if (x < 444) buscar_rel(30); else saltar(1);
        return;
    }
    if (y >= 846 && y < 902) { if (x < 200) velocidad_ciclo(); else if (x < 396) dormir_ciclo(); else ir(&P_musica); return; }
    if (y >= 910 && y < 956) { double v = (x - 64) / 472.0; if (v < 0) v = 0; if (v > 1) v = 1; vol = (int)(v * 100 + .5); volumen(0); }
}
static void r_arr(int x, int y, int dx, int dy, int fase) {
    static int que; (void)dx;
    if (fase == 0) { int y0 = y - dy; que = y0 >= 626 && y0 < 674 ? 1 : y0 >= 910 && y0 < 956 ? 2 : 0; }
    if (que == 1 && fase == 2) buscar_abs(x < 24 ? 0 : x > 576 ? 1 : (x - 24) / 552.0);
    else if (que == 2) { double v = (x - 64) / 472.0; if (v < 0) v = 0; if (v > 1) v = 1; vol = (int)(v * 100 + .5); volumen(0); }
}
static void r_reloj(void) { m_reloj(); dormir_leer(); }
static void r_entrar(void) { m_entrar(); dormir_leer(); }
Pantalla P_reprod = { r_dibujar, r_tocar, r_arr, r_reloj, r_entrar, NULL };
