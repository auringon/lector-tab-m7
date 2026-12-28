// Mini motor de dibujo para las maquetas (FreeType + libpng). Solo PC.
#ifndef GFX_H
#define GFX_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H
#include <png.h>

#define W 600
#define H 1024
typedef struct { int r, g, b; } Col;
static Col hex(unsigned v) { Col c = {(v >> 16) & 255, (v >> 8) & 255, v & 255}; return c; }
static Col mix(Col a, Col b, double t) { Col c = {(int)(a.r + (b.r - a.r) * t + .5), (int)(a.g + (b.g - a.g) * t + .5), (int)(a.b + (b.b - a.b) * t + .5)}; return c; }

typedef struct { uint8_t *p; int w, h; } Img;
static Img *img_new(int w, int h) { Img *i = malloc(sizeof *i); i->w = w; i->h = h; i->p = calloc(w * h, 3); return i; }
static void put(Img *im, int x, int y, Col c, double a) {
    if (x < 0 || y < 0 || x >= im->w || y >= im->h || a <= 0) return;
    uint8_t *q = im->p + (y * im->w + x) * 3;
    if (a >= 1) { q[0] = c.r; q[1] = c.g; q[2] = c.b; return; }
    q[0] = q[0] + (c.r - q[0]) * a + .5; q[1] = q[1] + (c.g - q[1]) * a + .5; q[2] = q[2] + (c.b - q[2]) * a + .5;
}
static int img_png(Img *im, const char *f) {
    FILE *o = fopen(f, "wb"); if (!o) return -1;
    png_structp s = png_create_write_struct(PNG_LIBPNG_VER_STRING, 0, 0, 0); png_infop in = png_create_info_struct(s);
    png_init_io(s, o); png_set_IHDR(s, in, im->w, im->h, 8, PNG_COLOR_TYPE_RGB, 0, 0, 0);
    png_set_compression_level(s, 9); png_write_info(s, in);
    for (int y = 0; y < im->h; y++) png_write_row(s, im->p + y * im->w * 3);
    png_write_end(s, 0); png_destroy_write_struct(&s, &in); fclose(o); return 0;
}
// caja rectangular redondeada con antialias; a = opacidad
static void rrect(Img *im, double x, double y, double w, double h, double r, Col c, double a) {
    if (r > w / 2) r = w / 2; if (r > h / 2) r = h / 2;
    int x0 = floor(x), y0 = floor(y), x1 = ceil(x + w), y1 = ceil(y + h);
    double cx = x + w / 2, cy = y + h / 2, hx = w / 2 - r, hy = h / 2 - r;
    for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) {
        double dx = fabs(i + .5 - cx) - hx, dy = fabs(j + .5 - cy) - hy;
        double ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0;
        double d = sqrt(ox * ox + oy * oy) - r + (dx < 0 && dy < 0 ? (dx > dy ? dx : dy) : 0);
        double cov = 0.5 - d; if (cov > 1) cov = 1;
        put(im, i, j, c, cov * a);
    }
}
static void rect(Img *im, int x, int y, int w, int h, Col c) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) put(im, i, j, c, 1); }

// ---- texto ----
typedef struct { FT_Face f; } Font;
static FT_Library ftl;
static Font font_load(const char *path) {
    if (!ftl) FT_Init_FreeType(&ftl);
    Font o; if (FT_New_Face(ftl, path, 0, &o.f)) { fprintf(stderr, "no abre %s\n", path); exit(1); } return o;
}
static int u8next(const char **s) {
    const unsigned char *p = (const unsigned char *)*s; int c = *p++;
    if (c < 0x80) {} else if (c < 0xE0) { c = ((c & 31) << 6) | (p[0] & 63); p += 1; }
    else if (c < 0xF0) { c = ((c & 15) << 12) | ((p[0] & 63) << 6) | (p[1] & 63); p += 2; }
    else { c = ((c & 7) << 18) | ((p[0] & 63) << 12) | ((p[1] & 63) << 6) | (p[2] & 63); p += 3; }
    *s = (const char *)p; return c;
}
static double adv(Font f, int px, int cp) {
    FT_Set_Pixel_Sizes(f.f, 0, px);
    if (FT_Load_Glyph(f.f, FT_Get_Char_Index(f.f, cp), FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP)) return 0;
    return f.f->glyph->linearHoriAdvance / 65536.0;
}
static double twidth(Font f, int px, const char *s) { double w = 0; while (*s) w += adv(f, px, u8next(&s)); return w; }
static void glyph(Img *im, Font f, int px, int cp, double x, int base, Col c) {
    FT_Set_Pixel_Sizes(f.f, 0, px);
    if (FT_Load_Glyph(f.f, FT_Get_Char_Index(f.f, cp), FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP)) return;
    FT_GlyphSlot g = f.f->glyph; double fx = x - floor(x);
    FT_Outline_Translate(&g->outline, (FT_Pos)(fx * 64), 0);
    if (FT_Render_Glyph(g, FT_RENDER_MODE_NORMAL)) return;
    for (int j = 0; j < (int)g->bitmap.rows; j++) for (int i = 0; i < (int)g->bitmap.width; i++)
        put(im, (int)floor(x) + g->bitmap_left + i, base - g->bitmap_top + j, c, g->bitmap.buffer[j * g->bitmap.pitch + i] / 255.0);
}
// dibuja cadena en baseline base; devuelve ancho
static double drawstr(Img *im, Font f, int px, double x, int base, Col c, const char *s) {
    double x0 = x; while (*s) { int cp = u8next(&s); glyph(im, f, px, cp, x, base, c); x += adv(f, px, cp); } return x - x0;
}
// recorta con puntos suspensivos a maxw; escribe en out
static void ellipsize(Font f, int px, const char *s, double maxw, char *out, int n) {
    if (twidth(f, px, s) <= maxw) { snprintf(out, n, "%s", s); return; }
    int len = strlen(s);
    for (int k = len; k > 0; k--) {
        while (k > 0 && (((unsigned char)s[k]) & 0xC0) == 0x80) k--;
        char t[512]; memcpy(t, s, k); t[k] = 0;
        while (k > 0 && t[k - 1] == ' ') t[--k] = 0;
        strcat(t, "…");
        if (twidth(f, px, t) <= maxw) { snprintf(out, n, "%s", t); return; }
    }
    snprintf(out, n, "…");
}
#endif
