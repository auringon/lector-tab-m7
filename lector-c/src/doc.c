#include "doc.h"
#include <mupdf/fitz.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Doc {
    fz_context *ctx;
    fz_document *d;
    int aw, ah, lw, em, reflujo, npag;
    char titulo[256];
};

static const char *CSS = "body{margin:0;padding:0} p{margin-top:0.3em;margin-bottom:0.3em;text-align:justify} "
                         "img{max-width:100%}";

Doc *doc_abrir(const char *ruta, int ancho, int alto, int margen, int em) {
    Doc *d = calloc(1, sizeof *d);
    if (!d) return NULL;
    d->aw = ancho; d->ah = alto; d->em = em; d->lw = ancho - 2 * margen;
    d->ctx = fz_new_context(NULL, NULL, 12 << 20); /* cache de 12 MB: la tableta tiene 1 GB */
    if (!d->ctx) { free(d); return NULL; }
    fz_try(d->ctx) {
        fz_register_document_handlers(d->ctx);
#if FZ_VERSION_MAJOR == 1 && FZ_VERSION_MINOR < 28
        fz_set_use_document_css(d->ctx, 1); fz_set_user_css(d->ctx, CSS);
        d->d = fz_open_document(d->ctx, ruta);
#else
        d->d = fz_open_document(d->ctx, ruta);
        fz_style_document(d->ctx, d->d, 1, CSS);
#endif
        d->reflujo = fz_is_document_reflowable(d->ctx, d->d);
        if (d->reflujo) fz_layout_document(d->ctx, d->d, (float)d->lw, (float)alto, (float)em);
        d->npag = fz_count_pages(d->ctx, d->d);
        d->titulo[0] = 0;
        fz_lookup_metadata(d->ctx, d->d, FZ_META_INFO_TITLE, d->titulo, sizeof d->titulo);
    } fz_catch(d->ctx) {
        fprintf(stderr, "doc: no abre %s: %s\n", ruta, fz_caught_message(d->ctx));
        if (d->d) fz_drop_document(d->ctx, d->d);
        fz_drop_context(d->ctx); free(d);
        return NULL;
    }
    return d;
}

void doc_cerrar(Doc *d) {
    if (!d) return;
    fz_drop_document(d->ctx, d->d);
    fz_drop_context(d->ctx);
    free(d);
}

int doc_reflujo(Doc *d) { return d->reflujo; }
int doc_paginas(Doc *d) { return d->npag; }
const char *doc_titulo(Doc *d) { return d->titulo; }

void doc_maquetar(Doc *d, int em) {
    if (!d->reflujo) return;
    d->em = em;
    fz_try(d->ctx) {
        fz_layout_document(d->ctx, d->d, (float)d->lw, (float)d->ah, (float)em);
        d->npag = fz_count_pages(d->ctx, d->d);
    } fz_catch(d->ctx) {}
}

int doc_dibujar(Doc *d, int n, uint8_t *buf, int stride, int *w, int *h) {
    fz_context *c = d->ctx;
    fz_page *pg = NULL; fz_pixmap *pix = NULL; fz_device *dev = NULL;
    int ok = 0;
    if (n < 0 || n >= d->npag) return 0;
    fz_var(pg); fz_var(pix); fz_var(dev);
    fz_try(c) {
        pg = fz_load_page(c, d->d, n);
        fz_rect b = fz_bound_page(c, pg);
        float bw = b.x1 - b.x0, bh = b.y1 - b.y0, s = 1;
        if (!d->reflujo) { /* PDF y demas: ajustar al ancho, y si no entra a lo alto, al alto */
            s = d->aw / bw;
            if (bh * s > d->ah) s = d->ah / bh;
        }
        fz_matrix m = fz_concat(fz_translate(-b.x0, -b.y0), fz_scale(s, s));
        int pw = (int)(bw * s + .5), ph = (int)(bh * s + .5);
        if (pw > d->aw) pw = d->aw;
        if (ph > d->ah) ph = d->ah;
        fz_irect ib = { 0, 0, pw, ph };
        pix = fz_new_pixmap_with_bbox(c, fz_device_gray(c), ib, NULL, 0);
        fz_clear_pixmap_with_value(c, pix, 255);
        dev = fz_new_draw_device(c, m, pix);
        fz_run_page(c, pg, dev, fz_identity, NULL);
        fz_close_device(c, dev);
        
        for (int y = 0; y < ph; y++) memcpy(buf + (size_t)y * stride, pix->samples + (size_t)y * pix->stride, pw);
        *w = pw; *h = ph; ok = 1;
    } fz_always(c) {
        fz_drop_device(c, dev); fz_drop_pixmap(c, pix); fz_drop_page(c, pg);
    } fz_catch(c) {
        fprintf(stderr, "doc: pagina %d: %s\n", n, fz_caught_message(c));
    }
    return ok;
}

intptr_t doc_marca(Doc *d, int n) {
    intptr_t r = n;
    if (!d->reflujo) return r;
    fz_try(d->ctx) { r = (intptr_t)fz_make_bookmark(d->ctx, d->d, fz_location_from_page_number(d->ctx, d->d, n)); }
    fz_catch(d->ctx) { r = -1; }
    return r;
}

int doc_desde_marca(Doc *d, intptr_t m) {
    int r = 0;
    if (!d->reflujo) return (int)m < d->npag ? (int)m : 0;
    fz_try(d->ctx) { r = fz_page_number_from_location(d->ctx, d->d, fz_lookup_bookmark(d->ctx, d->d, (fz_bookmark)m)); }
    fz_catch(d->ctx) { r = 0; }
    return r < 0 ? 0 : r;
}

static void aplanar(fz_context *c, fz_document *doc, fz_outline *o, int nivel, Indice **l, int *n, int *cap) {
    for (; o; o = o->next) {
        if (*n == *cap) { *cap = *cap ? *cap * 2 : 64; *l = realloc(*l, *cap * sizeof **l); }
        int pag = 0;
        if (o->uri) {
            fz_try(c) { pag = fz_page_number_from_location(c, doc, fz_resolve_link(c, doc, o->uri, NULL, NULL)); }
            fz_catch(c) { pag = 0; }
        }
        (*l)[*n].titulo = strdup(o->title ? o->title : "");
        (*l)[*n].nivel = nivel; (*l)[*n].pagina = pag < 0 ? 0 : pag; (*n)++;
        aplanar(c, doc, o->down, nivel + 1, l, n, cap);
    }
}

int doc_indice(Doc *d, Indice **lista) {
    int n = 0, cap = 0; *lista = NULL;
    fz_outline *o = NULL;
    fz_try(d->ctx) {
        o = fz_load_outline(d->ctx, d->d);
        aplanar(d->ctx, d->d, o, 0, lista, &n, &cap);
    } fz_always(d->ctx) { fz_drop_outline(d->ctx, o); } fz_catch(d->ctx) {}
    return n;
}

void doc_indice_liberar(Indice *l, int n) {
    for (int i = 0; i < n; i++) free(l[i].titulo);
    free(l);
}

int doc_tapa(Doc *d, uint8_t *buf, int tw, int thmax) {
    fz_context *c = d->ctx; fz_page *pg = NULL; fz_pixmap *pix = NULL; fz_device *dev = NULL; int th = 0;
    fz_var(pg); fz_var(pix); fz_var(dev);
    fz_try(c) {
        pg = fz_load_page(c, d->d, 0);
        fz_rect b = fz_bound_page(c, pg);
        float s = tw / (b.x1 - b.x0);
        if ((b.y1 - b.y0) * s > thmax) s = thmax / (b.y1 - b.y0);
        int pw = (int)((b.x1 - b.x0) * s + .5), ph = (int)((b.y1 - b.y0) * s + .5);
        if (pw > tw) pw = tw;
        fz_irect ib = { 0, 0, pw, ph };
        pix = fz_new_pixmap_with_bbox(c, fz_device_gray(c), ib, NULL, 0);
        fz_clear_pixmap_with_value(c, pix, 255);
        dev = fz_new_draw_device(c, fz_concat(fz_translate(-b.x0, -b.y0), fz_scale(s, s)), pix);
        fz_run_page(c, pg, dev, fz_identity, NULL);
        fz_close_device(c, dev);
        for (int y = 0; y < ph; y++) memcpy(buf + (size_t)y * tw, pix->samples + (size_t)y * pix->stride, pw);
        th = ph;
    } fz_always(c) { fz_drop_device(c, dev); fz_drop_pixmap(c, pix); fz_drop_page(c, pg); } fz_catch(c) { th = 0; }
    return th;
}

long doc_rss_kb(void) {
    FILE *f = fopen("/proc/self/statm", "r"); long a = 0, r = 0;
    if (f) { if (fscanf(f, "%ld %ld", &a, &r) != 2) r = 0; fclose(f); }
    return r * 4;
}
