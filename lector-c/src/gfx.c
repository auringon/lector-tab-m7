#include "gfx.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

u32 *lienzo;
u32 C_FONDO = 0xffffff, C_TEXTO = 0, C_TENUE = 0x6a6a6a, C_LINEA = 0xc8c8c8, C_PANEL = 0xf0f0f0, C_SEL = 0xd8d8d8;
int sucio0 = AL, sucio1 = 0; /* vacio: sucio0 > sucio1 */
static FT_Library ft;

#define CACHE 512
typedef struct { u32 cp; int w, h, izq, arriba, av; uint8_t *bm; int lleno; } Glifo;
struct Fuente { FT_Face cara; int px, alto, asc; Glifo c[CACHE]; };

void g_iniciar(void) {
    lienzo = calloc((size_t)AN * AL, sizeof *lienzo);
    if (!lienzo || FT_Init_FreeType(&ft)) { fprintf(stderr, "lienzo/freetype\n"); exit(1); }
}
void g_tema(int osc) {
    if (osc) { C_FONDO = 0x000000; C_TEXTO = 0xe8e8e8; C_TENUE = 0x9a9a9a; C_LINEA = 0x383838; C_PANEL = 0x161616; C_SEL = 0x303030; }
    else { C_FONDO = 0xffffff; C_TEXTO = 0x000000; C_TENUE = 0x6a6a6a; C_LINEA = 0xc8c8c8; C_PANEL = 0xf0f0f0; C_SEL = 0xd8d8d8; }
}
void g_marcar(int y0, int y1) {
    if (y0 < 0) y0 = 0;
    if (y1 > AL) y1 = AL;
    if (y0 < sucio0) sucio0 = y0;
    if (y1 > sucio1) sucio1 = y1;
}

Fuente *g_fuente(const char *ruta, int px) {
    Fuente *f = calloc(1, sizeof *f);
    if (FT_New_Face(ft, ruta, 0, &f->cara)) { fprintf(stderr, "sin fuente %s\n", ruta); free(f); return NULL; }
    FT_Set_Pixel_Sizes(f->cara, 0, px);
    f->px = px;
    f->asc = (int)(f->cara->size->metrics.ascender >> 6);
    f->alto = (int)((f->cara->size->metrics.height >> 6) + 1);
    return f;
}
int g_alto(Fuente *f) { return f->alto; }

static Glifo *glifo(Fuente *f, u32 cp) {
    Glifo *g = &f->c[(cp * 2654435761u >> 8) % CACHE];
    if (g->lleno && g->cp == cp) return g;
    free(g->bm); memset(g, 0, sizeof *g);
    g->cp = cp; g->lleno = 1;
    if (FT_Load_Char(f->cara, cp, FT_LOAD_RENDER | FT_LOAD_TARGET_LIGHT) && FT_Load_Char(f->cara, '?', FT_LOAD_RENDER)) return g;
    FT_GlyphSlot s = f->cara->glyph;
    g->w = s->bitmap.width; g->h = s->bitmap.rows; g->izq = s->bitmap_left; g->arriba = s->bitmap_top;
    g->av = (int)((s->advance.x + 32) >> 6);
    if (g->w && g->h) {
        g->bm = malloc((size_t)g->w * g->h);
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

int g_ancho_n(Fuente *f, const char *s, int n) {
    int w = 0; if (n > (int)strlen(s)) n = (int)strlen(s); const char *e = s + n;
    while (*s && s < e) w += glifo(f, utf8(&s))->av;
    return w;
}
int g_ancho(Fuente *f, const char *s) { return g_ancho_n(f, s, 1 << 30); }

u32 g_mezcla(u32 a, u32 b, int t) {
    int r = (((a >> 16) & 255) * (255 - t) + ((b >> 16) & 255) * t) / 255;
    int g = (((a >> 8) & 255) * (255 - t) + ((b >> 8) & 255) * t) / 255;
    int bl = ((a & 255) * (255 - t) + (b & 255) * t) / 255;
    return (u32)(r << 16 | g << 8 | bl);
}

int g_texto(Fuente *f, int x, int y, const char *s, u32 c) {
    int x0 = x; int base = y + f->asc;
    g_marcar(y, y + f->alto + 2);
    while (*s) {
        Glifo *g = glifo(f, utf8(&s));
        int gx = x + g->izq, gy = base - g->arriba;
        for (int j = 0; j < g->h; j++) {
            int py = gy + j; if (py < 0 || py >= AL) continue;
            for (int i = 0; i < g->w; i++) {
                int px = gx + i, a = g->bm[j * g->w + i]; if (px < 0 || px >= AN || !a) continue;
                u32 *d = &lienzo[py * AN + px];
                *d = a == 255 ? c : g_mezcla(*d, c, a);
            }
        }
        x += g->av;
    }
    return x - x0;
}
void g_texto_c(Fuente *f, int cx, int y, const char *s, u32 c) { g_texto(f, cx - g_ancho(f, s) / 2, y, s, c); }

void g_texto_ajustado(Fuente *f, int x, int y, int w, const char *s, u32 c) {
    if (g_ancho(f, s) <= w) { g_texto(f, x, y, s, c); return; }
    char b[512]; int n = 0, pw = 0, pu = g_ancho(f, "...");
    const char *p = s;
    while (*p) {
        const char *q = p; u32 cp = utf8(&q); int av = glifo(f, cp)->av;
        if (pw + av + pu > w || n + (int)(q - p) > 500) break;
        memcpy(b + n, p, q - p); n += (int)(q - p); pw += av; p = q;
    }
    memcpy(b + n, "...", 4);
    g_texto(f, x, y, b, c);
}

/* Ajuste de linea por palabras. Devuelve las lineas dibujadas. */
int g_parrafo(Fuente *f, int x, int y, int w, const char *s, u32 c, int max) {
    int lineas = 0;
    while (*s && lineas < max) {
        const char *ini = s, *fin = s, *p = s; int ancho = 0;
        while (*p) {
            const char *q = p; u32 cp = utf8(&q);
            if (cp == '\n') { fin = p; p = q; break; }
            int av = glifo(f, cp)->av;
            if (ancho + av > w && fin > ini) { break; }
            ancho += av;
            if (cp == ' ') fin = p; else if (ancho <= w) fin = q;
            p = q;
            if (!*p) fin = p;
        }
        if (!*p) fin = p;
        if (fin == ini) fin = p > ini ? p : ini + 1;
        char b[512]; int n = (int)(fin - ini); if (n > 500) n = 500;
        memcpy(b, ini, n); b[n] = 0;
        if (lineas == max - 1 && *p && *fin) { if (n > 497) n = 497; memcpy(b + n, "...", 4); }
        g_texto(f, x, y + lineas * f->alto, b, c);
        lineas++;
        s = fin; while (*s == ' ' || *s == '\n') s++;
    }
    return lineas;
}

void g_rect(int x, int y, int w, int h, u32 c) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > AN) w = AN - x;
    if (y + h > AL) h = AL - y;
    if (w <= 0 || h <= 0) return;
    g_marcar(y, y + h);
    for (int j = 0; j < h; j++) { u32 *d = &lienzo[(y + j) * AN + x]; for (int i = 0; i < w; i++) d[i] = c; }
}
void g_marco(int x, int y, int w, int h, int e, u32 c) {
    g_rect(x, y, w, e, c); g_rect(x, y + h - e, w, e, c); g_rect(x, y, e, h, c); g_rect(x + w - e, y, e, h, c);
}
static int dentro(int i, int j, int w, int h, int r) { /* (i,j) dentro del rectangulo redondeado? */
    int cx = i < r ? r : i >= w - r ? w - r - 1 : i, cy = j < r ? r : j >= h - r ? h - r - 1 : j;
    int dx = i - cx, dy = j - cy; return dx * dx + dy * dy <= r * r;
}
void g_redondo(int x, int y, int w, int h, int r, u32 c) {
    if (r * 2 > h) r = h / 2;
    g_marcar(y, y + h);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        int px = x + i, py = y + j; if (px < 0 || px >= AN || py < 0 || py >= AL) continue;
        if (dentro(i, j, w, h, r)) lienzo[py * AN + px] = c;
    }
}
void g_redondo_borde(int x, int y, int w, int h, int r, int e, u32 c, u32 rel) {
    g_redondo(x, y, w, h, r, c);
    g_redondo(x + e, y + e, w - 2 * e, h - 2 * e, r > e ? r - e : 0, rel);
}

void g_gris(const uint8_t *src, int sw, int sh, int ss, int dx, int dy, int inv) {
    g_marcar(dy, dy + sh);
    for (int j = 0; j < sh; j++) {
        int py = dy + j; if (py < 0 || py >= AL) continue;
        const uint8_t *s = src + (size_t)j * ss; u32 *d = &lienzo[py * AN];
        for (int i = 0; i < sw; i++) {
            int px = dx + i; if (px < 0 || px >= AN) continue;
            unsigned v = inv ? 255 - s[i] : s[i];
            d[px] = v << 16 | v << 8 | v;
        }
    }
}

void g_flecha(int cx, int cy, int r, int dir, u32 c) { /* triangulo relleno */
    for (int k = 0; k <= r; k++) {
        switch (dir) {
        case 0: g_rect(cx - r / 2 + k, cy - k, 1, 2 * k + 1, c); break;
        case 1: g_rect(cx + r / 2 - k, cy - k, 1, 2 * k + 1, c); break;
        case 2: g_rect(cx - k, cy - r / 2 + k, 2 * k + 1, 1, c); break;
        default: g_rect(cx - k, cy + r / 2 - k, 2 * k + 1, 1, c); break;
        }
    }
}
