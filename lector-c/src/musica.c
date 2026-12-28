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

#define SOCK "/tmp/musica.sock"
#define POS "/root/.config/koreader/musica-posiciones.tsv"
#define RH 72
#define PANEL 200
typedef struct { char ruta[700], nombre[260], carpeta[120]; double guardado; } Pista;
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
    int ok = write(s, m, l) == l, got = 0;
    static char buf[16384]; int bl = 0;
    while (ok && bl < (int)sizeof buf - 1) {
        int k = (int)read(s, buf + bl, sizeof buf - 1 - bl); if (k <= 0) break; bl += k; buf[bl] = 0;
        char *p = strstr(buf, "\"request_id\":7"); if (p) { char *i0 = p; while (i0 > buf && i0[-1] != '\n') i0--; char *e = strchr(p, '\n'); if (e) *e = 0; if (resp) snprintf(resp, n, "%s", i0); got = 1; break; }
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
static const char *AUD[] = { "mp3", "m4a", "aac", "ogg", "oga", "opus", "flac", "wav", NULL };
static int es_audio(const char *n) { const char *e = strrchr(n, '.'); if (!e) return 0; for (int i = 0; AUD[i]; i++) if (!strcasecmp(e + 1, AUD[i])) return 1; return 0; }
static int cmp(const void *a, const void *b) { return strcasecmp(((const Pista *)a)->ruta, ((const Pista *)b)->ruta); }
static void rec(const char *dir, const char *rel) {
    DIR *d = opendir(dir); if (!d) return; struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char r[700]; snprintf(r, sizeof r, "%s/%s", dir, e->d_name); struct stat st; if (stat(r, &st)) continue;
        if (S_ISDIR(st.st_mode)) { char rr[300]; snprintf(rr, sizeof rr, "%s%s%s", rel, *rel ? "/" : "", e->d_name); rec(r, rr); }
        else if (es_audio(e->d_name)) {
            if (np == cap) { cap = cap ? cap * 2 : 64; pistas = realloc(pistas, cap * sizeof *pistas); }
            Pista *p = &pistas[np++]; memset(p, 0, sizeof *p); snprintf(p->ruta, sizeof p->ruta, "%s", r);
            snprintf(p->nombre, sizeof p->nombre, "%s", e->d_name); char *x = strrchr(p->nombre, '.'); if (x) *x = 0;
            snprintf(p->carpeta, sizeof p->carpeta, "%s", rel);
        }
    }
    closedir(d);
}
static void cargar_pos(void) {
    FILE *f = fopen(POS, "r"); if (!f) return; char l[900];
    while (fgets(l, sizeof l, f)) {
        char *t[5]; char *p = l; int k = 0; t[0] = p; while (k < 4 && (p = strchr(p, '\t'))) { *p++ = 0; t[++k] = p; } if (k < 3) continue;
        for (int i = 0; i < np; i++) if (!strcmp(pistas[i].ruta, t[0])) {
            struct stat st; if (!stat(pistas[i].ruta, &st) && atol(t[1]) == (long)st.st_size && atol(t[2]) == (long)st.st_mtime) pistas[i].guardado = atof(t[3]);
        }
    }
    fclose(f);
}
static void escanear(void) {
    np = 0; char d[700];
    snprintf(d, sizeof d, "%s/%s", LIBROS, modo ? "Audiolibros" : "Musica"); rec(d, "");
    qsort(pistas, np, sizeof *pistas, cmp); cargar_pos(); actual_i = -1;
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
    char m3u[800] = "", *buf = malloc((size_t)np * 720 + 8); if (!buf) return; buf[0] = 0;
    for (int k = 0; k < np; k++) { strcat(buf, pistas[k].ruta); strcat(buf, "\n"); }
    ctl_escribir(RUTA_CONTROL("musica.m3u"), buf); free(buf); (void)m3u;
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

/* ---------- pantalla ---------- */
#define PY (AL - NAV_H - PANEL)
static void icono(int cx, int cy, int tipo, u32 c) { /* 0 anterior 1 atras 2 play 3 pausa 4 adelante 5 siguiente */
    switch (tipo) {
    case 0: g_rect(cx - 14, cy - 12, 4, 24, c); g_flecha(cx, cy, 13, 0, c); break;
    case 5: g_rect(cx + 10, cy - 12, 4, 24, c); g_flecha(cx, cy, 13, 1, c); break;
    case 2: g_flecha(cx + 2, cy, 17, 1, c); break;
    case 3: g_rect(cx - 10, cy - 14, 7, 28, c); g_rect(cx + 3, cy - 14, 7, 28, c); break;
    case 1: g_flecha(cx - 8, cy, 11, 0, c); g_flecha(cx + 6, cy, 11, 0, c); break;
    case 4: g_flecha(cx - 6, cy, 11, 1, c); g_flecha(cx + 8, cy, 11, 1, c); break;
    }
}
static void m_dibujar(void) {
    char b[80], b2[40];
    g_rect(0, 0, AN, AL, C_FONDO);
    cab_dibujar(modo ? "Audiolibros" : "Música", NULL);
    int y0 = TOP_H, vis = PY - y0;
    desp.visible = vis; desp.contenido = np * RH; despl_limitar(&desp);
    for (int i = 0; i < np; i++) {
        int y = y0 + i * RH - desp.off; if (y + RH < y0 || y > y0 + vis) continue;
        if (i == actual_i) g_rect(0, y, AN, RH, C_SEL);
        g_texto_ajustado(i == actual_i ? F_NEG : F_UI, 22, y + 10, AN - 44, pistas[i].nombre, C_TEXTO);
        if (pistas[i].guardado > 5) { hms(pistas[i].guardado, b2, sizeof b2); snprintf(b, sizeof b, "Retomar en %s", b2); }
        else snprintf(b, sizeof b, "%s", pistas[i].carpeta);
        g_texto_ajustado(F_PEQ, 22, y + 42, AN - 44, b, C_TENUE);
        g_rect(22, y + RH - 1, AN - 44, 1, C_LINEA);
    }
    if (!np) g_texto_c(F_UI, AN / 2, 240, "No hay archivos de audio", C_TENUE);
    barra_despl(&desp, y0, vis);
    /* reproductor */
    g_rect(0, PY, AN, PANEL, C_PANEL); g_rect(0, PY, AN, 2, C_LINEA);
    const char *t = actual_i >= 0 ? pistas[actual_i].nombre : "Nada en reproducción";
    g_texto_ajustado(F_NEG, 22, PY + 12, AN - 44, t, C_TEXTO);
    barra_progreso(22, PY + 58, AN - 44, 8, dur > 0 ? pos / dur : 0);
    hms(pos, b2, sizeof b2); g_texto(F_PEQ, 22, PY + 72, b2, C_TENUE);
    hms(dur, b2, sizeof b2); g_texto(F_PEQ, AN - 22 - g_ancho(F_PEQ, b2), PY + 72, b2, C_TENUE);
    int cy = PY + 135; int xs[5] = { 70, 185, 300, 415, 530 }; (void)xs;
    icono(60, cy, 0, C_TEXTO); icono(160, cy, 1, C_TEXTO); icono(300, cy, pausa || !cargado ? 2 : 3, C_TEXTO);
    icono(440, cy, 4, C_TEXTO); icono(540, cy, 5, C_TEXTO);
    g_texto(F_MINI, 22, PY + 176, modo ? "−15 s / +30 s" : "", C_TENUE);
    snprintf(b, sizeof b, "Vol %d", vol); g_texto(F_MINI, AN - 22 - g_ancho(F_MINI, b), PY + 176, b, C_TENUE);
    nav_dibujar(-1);
}
static void m_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    if (y >= PY) {
        int r = y - PY;
        if (r >= 40 && r < 100) { buscar_abs((x - 22) / (double)(AN - 44) < 0 ? 0 : (x - 22) / (double)(AN - 44)); return; }
        if (r >= 100 && r < 170) {
            if (x < 110) saltar(-1); else if (x < 230) buscar_rel(-15); else if (x < 370) alternar(); else if (x < 490) buscar_rel(30); else saltar(1);
            return;
        }
        if (r >= 170) { volumen(x < AN / 2 ? -10 : 10); }
        return;
    }
    int i = (y - TOP_H + desp.off) / RH; if (y < TOP_H || i < 0 || i >= np) return;
    reproducir(i, pistas[i].guardado > 5 ? pistas[i].guardado : 0);
}
static void m_arr(int x, int y, int dx, int dy, int fase) {
    static int es_barra; (void)dx;
    if (fase == 0) es_barra = (y - dy >= PY + 40 && y - dy < PY + 100);
    if (es_barra) { if (fase == 2) buscar_abs(x < 22 ? 0 : x > AN - 22 ? 1 : (x - 22) / (double)(AN - 44)); return; }
    if (y - dy < PY) despl_arrastrar(&desp, dy, fase);
}
static void m_reloj(void) { double p0 = pos; int c0 = cargado, a0 = actual_i; estado_leer(); if (p0 != pos || c0 != cargado || a0 != actual_i) redibujar(); }
static void m_entrar(void) { estado_leer(); desp.off = 0; if (actual_i > 3) desp.off = (actual_i - 2) * RH; }
Pantalla P_musica = { m_dibujar, m_tocar, m_arr, m_reloj, m_entrar, NULL };
void musica_abrir(int audiolibros) { if (modo != audiolibros || !pistas) { modo = audiolibros; escanear(); } else cargar_pos(); ir(&P_musica); }
