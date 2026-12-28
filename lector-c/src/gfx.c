#include "memo.h"
#include "gfx.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

u32 *lienzo;
static const Tema PAPEL = { 0xF6F1E7, 0xFFFDF8, 0xEDE5D4, 0xD9CFBB, 0x221E18, 0x6A6152, 0xB04A22, 0xFFFFFF, 0xF8E9DE, 0xA39A88, 0x8A3917 };
static const Tema NOCHE = { 0x15110C, 0x1F1A13, 0x2B241A, 0x3D3426, 0xE8CF9E, 0xA8946B, 0xF2A93B, 0x15110C, 0x40311A, 0x6B5F47, 0xC98D2A };
const Tema *T = &PAPEL;
int sucio0 = AL, sucio1 = 0;
static FT_Library ft;
static char dirf[300] = "/usr/share/fonts/inter";

#define CACHE 512
typedef struct { u32 cp; int w, h, izq, arriba, av; uint8_t *bm; int lleno; } Glifo;
struct Fuente { FT_Face cara; int px; Glifo c[CACHE]; };

void g_iniciar(const char *d) {
    if (d) snprintf(dirf, sizeof dirf, "%s", d);
    lienzo = calloc((size_t)AN * AL, sizeof *lienzo);
    if (!lienzo || FT_Init_FreeType(&ft)) { fprintf(stderr, "lienzo/freetype\n"); exit(1); }
}
void g_tema(int noche) { T = noche ? &NOCHE : &PAPEL; }
void g_marcar(int y0, int y1) {
    if (y0 < 0) y0 = 0;
    if (y1 > AL) y1 = AL;
    if (y0 < sucio0) sucio0 = y0;
    if (y1 > sucio1) sucio1 = y1;
}

Fuente *g_fuente(const char *ruta, int px) {
    Fuente *f = XCALLOC(1, sizeof *f);
    if (FT_New_Face(ft, ruta, 0, &f->cara)) { fprintf(stderr, "sin fuente %s\n", ruta); free(f); return NULL; }
    FT_Set_Pixel_Sizes(f->cara, 0, px);
    f->px = px;
    return f;
}
typedef struct Tabla { Fuente *f[24]; int px[24], n; struct Tabla *otra; } Tabla;
static Fuente *buscar(const char *archivo, const char *dir2, int px, Tabla *t) {
    for (;;) {
        for (int i = 0; i < t->n; i++) if (t->px[i] == px) return t->f[i];
        if (t->n < 24) break;
        if (!t->otra) t->otra = XCALLOC(1, sizeof *t);
        t = t->otra;
    }
    char r[400]; snprintf(r, sizeof r, "%s/%s", dirf, archivo);
    Fuente *f = g_fuente(r, px);
    if (!f && dir2) { snprintf(r, sizeof r, "%s/%s", dir2, archivo); f = g_fuente(r, px); }
    if (f) { t->f[t->n] = f; t->px[t->n++] = px; }
    return f;
}
Fuente *g_inter(int px, int neg) { static Tabla t[2]; return buscar(neg ? "Inter_18pt-Bold.ttf" : "Inter_18pt-Regular.ttf", NULL, px, &t[!!neg]); }
Fuente *g_serif(int px, int neg) { static Tabla t[2]; return buscar(neg ? "DejaVuSerif-Bold.ttf" : "DejaVuSerif.ttf", "/usr/share/fonts/dejavu", px, &t[!!neg]); }
Fuente *g_mono(int px, int neg) { static Tabla t[2]; return buscar(neg ? "DejaVuSansMono-Bold.ttf" : "DejaVuSansMono.ttf", "/usr/share/fonts/dejavu", px, &t[!!neg]); }
Fuente *g_iconos(int px) { static Tabla t; return buscar("symbols.ttf", NULL, px, &t); }
int g_alto(Fuente *f) { return (int)((f->cara->size->metrics.height >> 6) + 1); }

static Glifo *glifo(Fuente *f, u32 cp) {
    Glifo *g = &f->c[(cp * 2654435761u >> 8) % CACHE];
    if (g->lleno && g->cp == cp) return g;
    free(g->bm); memset(g, 0, sizeof *g);
    g->cp = cp; g->lleno = 1;
    if (FT_Load_Char(f->cara, cp, FT_LOAD_RENDER | FT_LOAD_NO_HINTING) && FT_Load_Char(f->cara, '?', FT_LOAD_RENDER | FT_LOAD_NO_HINTING)) return g;
    FT_GlyphSlot s = f->cara->glyph;
    g->w = s->bitmap.width; g->h = s->bitmap.rows; g->izq = s->bitmap_left; g->arriba = s->bitmap_top;
    g->av = (int)s->advance.x; /* en 1/64 de pixel */
    if (g->w && g->h) {
        g->bm = XMALLOC((size_t)g->w * g->h);
        for (int y = 0; y < g->h; y++) memcpy(g->bm + y * g->w, s->bitmap.buffer + y * s->bitmap.pitch, g->w);
    }
    return g;
}
static u32 utf8(const char **p) {
    const unsigned char *s = (const unsigned char *)*p; u32 c = *s;
    if (c < 0x80) { (*p)++; return c; }
    int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
    if (!n) { (*p)++; return '?'; }
    c &= 0x3f >> n;
    for (int i = 1; i <= n; i++) { if ((s[i] & 0xc0) != 0x80) { *p += i; return '?'; } c = (c << 6) | (s[i] & 0x3f); }
    *p += n + 1; return c;
}
int g_ancho(Fuente *f, const char *s) { int w = 0; if (!f) return 0; while (*s) w += glifo(f, utf8(&s))->av; return (w + 32) >> 6; }

u32 g_mezcla(u32 a, u32 b, int t) {
    int r = (((a >> 16) & 255) * (255 - t) + ((b >> 16) & 255) * t + 127) / 255;
    int g = (((a >> 8) & 255) * (255 - t) + ((b >> 8) & 255) * t + 127) / 255;
    int bl = ((a & 255) * (255 - t) + (b & 255) * t + 127) / 255;
    return (u32)(r << 16 | g << 8 | bl);
}
static void pon(int x, int y, u32 c, int a) {
    if (x < 0 || x >= AN || y < 0 || y >= AL || a <= 0) return;
    u32 *d = &lienzo[y * AN + x]; *d = a >= 255 ? c : g_mezcla(*d, c, a);
}
static void dibujar_texto(Fuente *f, int x, int base, const char *s, u32 c) {
    g_marcar(base - f->px - 2, base + f->px / 3 + 2);
    int pen = x * 64;
    while (*s) {
        Glifo *g = glifo(f, utf8(&s));
        int gx = (pen + 32) >> 6;
        for (int j = 0; j < g->h; j++) for (int i = 0; i < g->w; i++) pon(gx + g->izq + i, base - g->arriba + j, c, g->bm[j * g->w + i]);
        pen += g->av;
    }
}
void g_caja(Fuente *f, int x, int y, int w, int h, int al, const char *s, u32 c) {
    if (!f) return;
    char b[520]; int tw = g_ancho(f, s);
    if (tw > w) {
        int n = 0, pw = 0, pu = g_ancho(f, "…"); const char *p = s;
        while (*p) { const char *q = p; u32 cp = utf8(&q); int av = glifo(f, cp)->av; if (((pw + av + 32) >> 6) + pu > w || n + (int)(q - p) > 500) break; memcpy(b + n, p, q - p); n += (int)(q - p); pw += av; p = q; }
        memcpy(b + n, "…", 4); s = b; tw = ((pw + 32) >> 6) + (pu);
    }
    int bx = al == 1 ? x + (w - tw) / 2 : al == 2 ? x + w - tw : x;
    int base = (int)(y + h / 2.0 + 0.364 * f->px + 0.5);
    dibujar_texto(f, bx, base, s, c);
}
/* Celda de terminal: relleno bg y un glifo (cp) pegado al origen de la celda; ch = alto de la celda */
void g_celda(Fuente *f, int x, int y, int cw, int ch, u32 cp, u32 fg, u32 bg, int subr) {
    g_marcar(y, y + ch);
    if (bg != 0xff000000u) g_rect(x, y, cw, ch, bg);
    if (f && cp > ' ') {
        Glifo *g = glifo(f, cp); int base = y + ch * 3 / 4;
        for (int j = 0; j < g->h; j++) for (int i = 0; i < g->w; i++) pon(x + g->izq + i, base - g->arriba + j, fg, g->bm[j * g->w + i]);
    }
    if (subr) g_rect(x, y + ch - 3, cw, 1, fg);
}
static int parrafo(Fuente *f, int x, int y, int w, int paso, int al, const char *s, u32 c, int max, int dibujar) {
    if (!f) return 0;
    int lineas = 0;
    while (*s && lineas < max) {
        const char *p = s, *fin = s, *sig = s, *esp = NULL; int ancho = 0;
        while (*p) {
            const char *q = p; u32 cp = utf8(&q);
            if (cp == '\n') { fin = p; sig = q; break; }
            int av = glifo(f, cp)->av;
            if (((ancho + av + 32) >> 6) > w && p > s) { if (esp) { fin = esp; sig = esp + 1; } else { fin = p; sig = p; } break; }
            if (cp == ' ') esp = p;
            ancho += av; p = q; fin = p; sig = p;
        }
        char b[520]; int n = (int)(fin - s); if (n > 500) n = 500;
        memcpy(b, s, n); b[n] = 0;
        if (lineas == max - 1 && *sig) { if (n > 496) n = 496; memcpy(b + n, "…", 4); }
        if (dibujar) g_caja(f, x, y + lineas * paso, w, paso, al, b, c);
        lineas++; s = sig; while (*s == ' ') s++;
    }
    return lineas;
}
int g_parrafo(Fuente *f, int x, int y, int w, int paso, int al, const char *s, u32 c, int max) { return parrafo(f, x, y, w, paso, al, s, c, max, 1); }
int g_lineas(Fuente *f, int w, const char *s, int max) { return parrafo(f, 0, 0, w, 0, 0, s, 0, max, 0); }
void g_icono(unsigned cp, int cx, int cy, int px, u32 col) {
    Fuente *f = g_iconos(px); if (!f) return;
    Glifo *g = glifo(f, cp);
    int gx = cx - g->w / 2, gy = cy - g->h / 2;
    g_marcar(gy - 1, gy + g->h + 1);
    for (int j = 0; j < g->h; j++) for (int i = 0; i < g->w; i++) pon(gx + i, gy + j, col, g->bm[j * g->w + i]);
}

void g_rect(int x, int y, int w, int h, u32 c) {
    if (w <= 0 || h <= 0 || x >= AN || y >= AL) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (w > AN - x) w = AN - x;
    if (h > AL - y) h = AL - y;
    if (w <= 0 || h <= 0) return;
    g_marcar(y, y + h);
    for (int j = 0; j < h; j++) { u32 *d = &lienzo[(y + j) * AN + x]; for (int i = 0; i < w; i++) d[i] = c; }
}
/* cobertura (0..255) de un pixel en las esquinas de un rectangulo redondeado; esq: 1 arriba-izq, 2 arriba-der, 4 abajo-izq, 8 abajo-der */
static int cobertura(int i, int j, int w, int h, int r, int esq) {
    int cx, cy;
    if (i < r && j < r && (esq & 1)) { cx = r; cy = r; }
    else if (i >= w - r && j < r && (esq & 2)) { cx = w - r; cy = r; }
    else if (i < r && j >= h - r && (esq & 4)) { cx = r; cy = h - r; }
    else if (i >= w - r && j >= h - r && (esq & 8)) { cx = w - r; cy = h - r; }
    else return 255;
    float px = i + 0.5f - cx, py = j + 0.5f - cy;
    float d = (float)r - sqrtf(px * px + py * py);
    int a = (int)((d + 0.5f) * 255.0f); return a < 0 ? 0 : a > 255 ? 255 : a;
}
static void rr(int x, int y, int w, int h, int r, u32 c, int esq) {
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    if (w <= 0 || h <= 0) return;
    g_marcar(y, y + h);
    for (int j = 0; j < h; j++) {
        int py = y + j; if (py < 0 || py >= AL) continue;
        for (int i = 0; i < w; i++) { int px = x + i; if (px < 0 || px >= AN) continue; pon(px, py, c, (j < r || j >= h - r) && (i < r || i >= w - r) ? cobertura(i, j, w, h, r, esq) : 255); }
    }
}
void g_rr(int x, int y, int w, int h, int r, u32 c) { rr(x, y, w, h, r, c, 15); }
void g_rr_arriba(int x, int y, int w, int h, int r, u32 c) { rr(x, y, w, h, r, c, 3); }
void g_rr_borde(int x, int y, int w, int h, int r, u32 rel, u32 borde) { rr(x, y, w, h, r, borde, 15); rr(x + 1, y + 1, w - 2, h - 2, r > 1 ? r - 1 : 0, rel, 15); }
void g_velo(int x, int y, int w, int h, int a) {
    if (w <= 0 || h <= 0 || x >= AN || y >= AL) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (w > AN - x) w = AN - x;
    if (h > AL - y) h = AL - y;
    if (w <= 0 || h <= 0) return;
    g_marcar(y, y + h);
    for (int j = 0; j < h; j++) { u32 *d = &lienzo[(y + j) * AN + x]; for (int i = 0; i < w; i++) d[i] = g_mezcla(d[i], 0, a); }
}

void g_gris(const uint8_t *src, int sw, int sh, int ss, int dx, int dy, int dw, int dh, u32 papel, u32 tinta, int r) {
    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
    if (sw == dw && sh == dh && !r) {
        if (dx <= -dw || dy <= -dh || dx >= AN || dy >= AL) return;
        u32 tonos[256];
        for (int v = 0; v < 256; v++) tonos[v] = g_mezcla(tinta, papel, v);
        int x0 = dx < 0 ? -dx : 0, x1 = (int64_t)dx + dw > AN ? AN - dx : dw;
        int y0 = dy < 0 ? -dy : 0, y1 = (int64_t)dy + dh > AL ? AL - dy : dh;
        g_marcar(dy + y0, dy + y1);
        for (int j = y0; j < y1; j++) {
            int y = dy + j;
            for (int i = x0; i < x1; i++) lienzo[y * AN + (dx + i)] = tonos[src[(size_t)j * ss + i]];
        }
        return;
    }
    double e = fmin((double)dw / sw, (double)dh / sh);
    double ox = (sw - dw / e) / 2, oy = (sh - dh / e) / 2;
    g_marcar(dy, dy + dh);
    for (int j = 0; j < dh; j++) {
        int py = dy + j; if (py < 0 || py >= AL) continue;
        for (int i = 0; i < dw; i++) {
            int px = dx + i; if (px < 0 || px >= AN) continue;
            int cov = (r && (j < r || j >= dh - r) && (i < r || i >= dw - r)) ? cobertura(i, j, dw, dh, r, 15) : 255;
            if (!cov) continue;
            int x0 = (int)floor(ox + i / e), x1 = (int)(ox + (i + 1) / e), y0 = (int)floor(oy + j / e), y1 = (int)(oy + (j + 1) / e);
            if (x1 <= x0) x1 = x0 + 1;
            if (y1 <= y0) y1 = y0 + 1;
            if (x0 < 0) x0 = 0;
            if (y0 < 0) y0 = 0;
            if (x1 > sw) x1 = sw;
            if (y1 > sh) y1 = sh;
            unsigned sum = 0, n = 0;
            for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) { sum += src[(size_t)yy * ss + xx]; n++; }
            int v = n ? (int)(sum / n) : 255;
            pon(px, py, g_mezcla(tinta, papel, v), cov);
        }
    }
}
