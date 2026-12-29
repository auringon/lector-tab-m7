#include "memo.h"
#include "doc.h"
#include "indice_cache.h"
#include <mupdf/fitz.h>
#include <stdio.h>
#include <math.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

struct Doc {
    fz_context *ctx;
    fz_document *d;
    FILE *fp;
    int aw, ah, lw, em, reflujo, npag;
    char prefijo[256], layout[352];
    char titulo[256], autor[160];
};

static const char *FAM[3] = { "'DejaVu Serif',serif", "'DejaVu Sans',sans-serif", "'DejaVu Sans Mono',monospace" };
static char CSS[1000];
/* Fuentes de lectura: MuPDF las pide por nombre; se cargan de /usr/share/fonts/dejavu (o $LECTOR_FUENTES_LECTURA en la PC). */
static fz_font *cargar_fuente(fz_context *ctx, const char *nombre, int negrita, int cursiva, int exacta) {
    (void)exacta;
    const char *dir = getenv("LECTOR_FUENTES_LECTURA"); if (!dir) dir = "/usr/share/fonts/dejavu";
    const char *base = NULL;
    if (strstr(nombre, "Mono")) base = negrita ? (cursiva ? "DejaVuSansMono-BoldOblique" : "DejaVuSansMono-Bold") : (cursiva ? "DejaVuSansMono-Oblique" : "DejaVuSansMono");
    else if (strstr(nombre, "Sans") || strstr(nombre, "Arial") || strstr(nombre, "Helvetica")) base = negrita ? (cursiva ? "DejaVuSans-BoldOblique" : "DejaVuSans-Bold") : (cursiva ? "DejaVuSans-Oblique" : "DejaVuSans");
    else if (strstr(nombre, "Serif") || strstr(nombre, "serif") || strstr(nombre, "Times") || strstr(nombre, "Georgia") || strstr(nombre, "Garamond")) base = negrita ? (cursiva ? "DejaVuSerif-BoldItalic" : "DejaVuSerif-Bold") : (cursiva ? "DejaVuSerif-Italic" : "DejaVuSerif");
    if (!base) return NULL;
    char r[400]; snprintf(r, sizeof r, "%s/%s.ttf", dir, base);
    fz_font *f = NULL;
    fz_try(ctx) f = fz_new_font_from_file(ctx, NULL, r, 0, 0);
    fz_catch(ctx) f = NULL;
    return f;
}

static void ruta_layout(Doc *d) {
    if (d->prefijo[0])
        snprintf(d->layout, sizeof d->layout, "%s-%s-%dx%d-%d.acc", d->prefijo,
                 FZ_VERSION, d->lw, d->ah, d->em);
}

static void guardar_layout(Doc *d) {
    if (!d->layout[0] || !fz_document_supports_accelerator(d->ctx, d->d)) return;
    char tmp[384];
    snprintf(tmp, sizeof tmp, "%s.XXXXXX", d->layout);
    int fd = mkstemp(tmp);
    if (fd < 0) return;
    close(fd);
    fz_try(d->ctx) {
        fz_save_accelerator(d->ctx, d->d, tmp);
        if (rename(tmp, d->layout)) unlink(tmp);
    } fz_catch(d->ctx) { unlink(tmp); }
}

static fz_document *abrir_doc(Doc *d, const char *ruta) {
    fz_context *ctx = d->ctx;
    if (!d->fp) {
        if (d->layout[0] && !access(d->layout, R_OK)) {
            fz_document *acel = NULL;
            fz_try(ctx) { acel = fz_open_accelerated_document(ctx, ruta, d->layout); }
            fz_catch(ctx) { acel = NULL; unlink(d->layout); }
            if (acel) return acel;
        }
        return fz_open_document(ctx, ruta);
    }
    fz_stream *st = fz_open_file_ptr_no_close(ctx, d->fp);
    fz_document *r = NULL;
    fz_try(ctx) r = fz_open_document_with_stream(ctx, ruta, st);
    fz_always(ctx) fz_drop_stream(ctx, st);
    fz_catch(ctx) fz_rethrow(ctx);
    return r;
}

static Doc *abrir(const char *ruta, FILE *fp, int ancho, int alto, int margen, int em, int familia) {
    Doc *d = calloc(1, sizeof *d);
    if (!d) { if (fp) fclose(fp); return NULL; }
    d->fp = fp;
    d->aw = ancho; d->ah = alto; d->em = em; d->lw = ancho - 2 * margen;
    snprintf(CSS, sizeof CSS, "@page{margin:0} html,body,p,div,li,span,td,h1,h2,h3,h4,h5,h6,blockquote{font-family:%s !important} body{margin:0 !important;padding:0 !important} "
             "body,div,p,blockquote,dd,dl,li,section,article{margin-left:0 !important;margin-right:0 !important;padding-left:0 !important;padding-right:0 !important} p,div,li,blockquote{text-indent:0 !important;text-align:justify !important;line-height:1.57 !important} "
             "p{margin-top:0.25em;margin-bottom:0.25em} img{max-width:100%%}", FAM[familia >= 0 && familia < 3 ? familia : 0]);
    if (!fp) { epub_prefijo(d->prefijo, ruta, CSS); ruta_layout(d); }
    d->ctx = fz_new_context(NULL, NULL, 12 << 20); /* cache de 12 MB: la tableta tiene 1 GB */
    if (!d->ctx) { if (fp) fclose(fp); free(d); return NULL; }
    fz_try(d->ctx) {
        fz_register_document_handlers(d->ctx);
        fz_install_load_system_font_funcs(d->ctx, cargar_fuente, NULL, NULL);
#if FZ_VERSION_MAJOR == 1 && FZ_VERSION_MINOR < 28
        fz_set_use_document_css(d->ctx, !getenv("LECTOR_SIN_CSS_DOC")); fz_set_user_css(d->ctx, CSS);
        d->d = abrir_doc(d, ruta);
#else
        d->d = abrir_doc(d, ruta);
        fz_style_document(d->ctx, d->d, !getenv("LECTOR_SIN_CSS_DOC"), CSS);
#endif
        d->reflujo = fz_is_document_reflowable(d->ctx, d->d);
        if (d->reflujo) fz_layout_document(d->ctx, d->d, (float)d->lw, (float)alto, (float)em);
        d->npag = fz_count_pages(d->ctx, d->d);
        if (d->npag <= 0) fz_throw(d->ctx, FZ_ERROR_GENERIC, "documento sin páginas");
        if (d->layout[0] && access(d->layout, F_OK)) guardar_layout(d);
        d->titulo[0] = 0;
        fz_lookup_metadata(d->ctx, d->d, FZ_META_INFO_TITLE, d->titulo, sizeof d->titulo);
        d->autor[0] = 0; fz_lookup_metadata(d->ctx, d->d, FZ_META_INFO_AUTHOR, d->autor, sizeof d->autor);
    } fz_catch(d->ctx) {
        fprintf(stderr, "doc: no abre %s: %s\n", ruta, fz_caught_message(d->ctx));
        doc_cerrar(d);
        return NULL;
    }
    return d;
}

void doc_cerrar(Doc *d) {
    if (!d) return;
    fz_drop_document(d->ctx, d->d);
    fz_drop_context(d->ctx);
    if (d->fp) fclose(d->fp);
    free(d);
}

int doc_reflujo(Doc *d) { return d->reflujo; }
int doc_paginas(Doc *d) { return d->npag; }
const char *doc_titulo(Doc *d) { return d->titulo; }
const char *doc_autor(Doc *d) { return d->autor; }

void doc_maquetar(Doc *d, int em) {
    if (!d->reflujo) return;
    d->em = em;
    ruta_layout(d);
    fz_try(d->ctx) {
        fz_layout_document(d->ctx, d->d, (float)d->lw, (float)d->ah, (float)em);
        d->npag = fz_count_pages(d->ctx, d->d);
        guardar_layout(d);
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
        if (!(bw > 0 && bh > 0 && isfinite(bw) && isfinite(bh)))
            fz_throw(c, FZ_ERROR_GENERIC, "dimensiones de página inválidas");
        if (!d->reflujo) { /* PDF y demas: ajustar al ancho, y si no entra a lo alto, al alto */
            s = d->aw / bw;
            if (bh * s > d->ah) s = d->ah / bh;
        }
        if (!(s > 0 && isfinite(s))) fz_throw(c, FZ_ERROR_GENERIC, "escala inválida");
        fz_matrix m = fz_concat(fz_translate(-b.x0, -b.y0), fz_scale(s, s));
        int pw = bw * s >= d->aw ? d->aw : (int)(bw * s + .5);
        int ph = bh * s >= d->ah ? d->ah : (int)(bh * s + .5);
        if (!pw || !ph || pw > stride) fz_throw(c, FZ_ERROR_GENERIC, "tamaño de página inválido");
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
    int r = -1;
    if (m == -1) return -1;
    if (!d->reflujo) return m >= 0 && m < d->npag ? (int)m : -1;
    fz_try(d->ctx) { r = fz_page_number_from_location(d->ctx, d->d, fz_lookup_bookmark(d->ctx, d->d, (fz_bookmark)m)); }
    fz_catch(d->ctx) { r = -1; }
    return r >= 0 && r < d->npag ? r : -1;
}

static void aplanar(fz_context *c, fz_document *doc, fz_outline *o, int nivel, Indice **l, int *n, int *cap) {
    for (; o; o = o->next) {
        if (*n == *cap) { *cap = *cap ? *cap * 2 : 64; *l = XREALLOC(*l, *cap * sizeof **l); }
        int pag = 0;
        if (o->uri) {
            fz_try(c) { pag = fz_page_number_from_location(c, doc, fz_resolve_link(c, doc, o->uri, NULL, NULL)); }
            fz_catch(c) { pag = 0; }
        }
        (*l)[*n].titulo = mem_ok(strdup(o->title ? o->title : ""));
        (*l)[*n].nivel = nivel; (*l)[*n].pagina = pag < 0 ? 0 : pag; (*n)++;
        aplanar(c, doc, o->down, nivel + 1, l, n, cap);
    }
}

int doc_indice(Doc *d, Indice **lista) {
    int n = 0, cap = 0; *lista = NULL;
    char archivo[368];
    if (d->layout[0]) {
        snprintf(archivo, sizeof archivo, "%s.idx", d->layout);
        int leidos = indice_leer(archivo, d->npag, lista);
        if (leidos >= 0) {
            fprintf(stderr, "lector: indice EPUB en cache (%d entradas)\n", leidos);
            return leidos;
        }
    }
    fz_outline *o = NULL;
    fz_var(o); fz_var(n);
    fz_try(d->ctx) {
        o = fz_load_outline(d->ctx, d->d);
        aplanar(d->ctx, d->d, o, 0, lista, &n, &cap);
        if (d->layout[0]) indice_escribir(archivo, *lista, n);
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
        float bw = b.x1 - b.x0, bh = b.y1 - b.y0;
        if (!(bw > 0 && bh > 0 && isfinite(bw) && isfinite(bh)))
            fz_throw(c, FZ_ERROR_GENERIC, "dimensiones de tapa inválidas");
        float s = tw / bw;
        if (bh * s > thmax) s = thmax / bh;
        if (!(s > 0 && isfinite(s))) fz_throw(c, FZ_ERROR_GENERIC, "escala inválida");
        int pw = bw * s >= tw ? tw : (int)(bw * s + .5);
        int ph = bh * s >= thmax ? thmax : (int)(bh * s + .5);
        if (!pw || !ph) fz_throw(c, FZ_ERROR_GENERIC, "tamaño de tapa inválido");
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

/* Busca el texto en las paginas siguientes a "desde" (y da la vuelta); devuelve la pagina o -1. */
int doc_buscar(Doc *d, int desde, const char *aguja) {
    fz_context *c = d->ctx; int res = -1;
    for (int k = 1; k <= d->npag && res < 0; k++) {
        int n = (desde + k) % d->npag; fz_quad q[1]; int hit = 0;
        fz_try(c) { hit = fz_search_page_number(c, d->d, n, aguja, NULL, q, 1); }
        fz_catch(c) { hit = 0; }
        if (hit > 0) res = n;
    }
    return res;
}

/* Abre un libro ya abierto (solo lectura) por su descriptor; "nombre" solo sirve para reconocer el formato. El descriptor pasa a ser del Doc. */
Doc *doc_abrir_fd(int fd, const char *nombre, int ancho, int alto, int margen, int em, int familia) {
    FILE *fp = fdopen(fd, "rb");
    if (!fp) { close(fd); return NULL; }
    return abrir(nombre, fp, ancho, alto, margen, em, familia);
}

Doc *doc_abrir(const char *ruta, int ancho, int alto, int margen, int em, int familia) {
    return abrir(ruta, NULL, ancho, alto, margen, em, familia);
}
