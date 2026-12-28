// Genera las maquetas PNG 600x1024 de la interfaz del lector y la parte de medidas de DISENO-UI.md.
// Uso: maquetas <dir_fuentes> <dir_png> <cabecera.md> <salida.md>
// Compilar: gcc -O2 -o maquetas maquetas.c -lfreetype -lpng -lm   (ver generar.sh)
#include "gfx.h"

typedef struct { const char *nombre; Col bg, surf, card, line, tx, tx2, acc, onacc, accsoft, dis, press; } Theme;
static Theme PAPEL = {"Papel", {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}};
static Theme NOCHE = {"Noche ámbar", {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}, {0}};
static const Theme *TH;
static Img *IM;
static Font FR, FB, FS, FSB, FI;
static FILE *SPEC;
static int LOG = 1;

static void themes_init(void) {
    PAPEL.bg = hex(0xF6F1E7); PAPEL.surf = hex(0xFFFDF8); PAPEL.card = hex(0xEDE5D4); PAPEL.line = hex(0xD9CFBB);
    PAPEL.tx = hex(0x221E18); PAPEL.tx2 = hex(0x6A6152); PAPEL.acc = hex(0xB04A22); PAPEL.onacc = hex(0xFFFFFF);
    PAPEL.accsoft = hex(0xF8E9DE); PAPEL.dis = hex(0xA39A88); PAPEL.press = hex(0x8A3917);
    NOCHE.bg = hex(0x15110C); NOCHE.surf = hex(0x1F1A13); NOCHE.card = hex(0x2B241A); NOCHE.line = hex(0x3D3426);
    NOCHE.tx = hex(0xE8CF9E); NOCHE.tx2 = hex(0xA8946B); NOCHE.acc = hex(0xF2A93B); NOCHE.onacc = hex(0x15110C);
    NOCHE.accsoft = hex(0x40311A); NOCHE.dis = hex(0x6B5F47); NOCHE.press = hex(0xC98D2A);
}
static const char *tok(Col c) {
    const Theme *t = TH;
    struct { const char *n; Col c; } a[] = {{"bg", t->bg}, {"surf", t->surf}, {"card", t->card}, {"line", t->line}, {"tx", t->tx}, {"tx2", t->tx2},
        {"acc", t->acc}, {"onacc", t->onacc}, {"accsoft", t->accsoft}, {"dis", t->dis}, {"press", t->press}};
    for (int i = 0; i < 11; i++) if (a[i].c.r == c.r && a[i].c.g == c.g && a[i].c.b == c.b) return a[i].n;
    return "";
}
static char *hx(Col c) { static char b[4][16]; static int k; k = (k + 1) & 3; snprintf(b[k], 16, "#%02X%02X%02X", c.r, c.g, c.b); return b[k]; }
static const char *fname(Font f) { return f.f == FR.f ? "Inter Regular" : f.f == FB.f ? "Inter Bold" : f.f == FS.f ? "DejaVu Serif" : f.f == FSB.f ? "DejaVu Serif Bold" : "Nerd"; }

// ---------- primitivas con registro ----------
static void box(const char *n, double x, double y, double w, double h, double r, Col fill, int bw, Col bc) {
    if (LOG && n && *n) fprintf(SPEC, "| %s | %g,%g | %gx%g | r%g | %s `%s` | %s |\n", n, x, y, w, h, r, hx(fill), tok(fill), bw ? hx(bc) : "-");
    if (bw) { rrect(IM, x, y, w, h, r, bc, 1); rrect(IM, x + bw, y + bw, w - 2 * bw, h - 2 * bw, r > bw ? r - bw : 0, fill, 1); }
    else rrect(IM, x, y, w, h, r, fill, 1);
}
// texto en caja (x,y,w,h), centrado vertical por altura de mayúscula; al=0 izq,1 centro,2 der
static double T(const char *n, Font f, int px, double x, double y, double w, double h, int al, Col c, const char *s) {
    char buf[512]; ellipsize(f, px, s, w, buf, sizeof buf);
    double tw = twidth(f, px, buf), x0 = al == 0 ? x : al == 1 ? x + (w - tw) / 2 : x + w - tw;
    int base = (int)floor(y + h / 2.0 + px * 0.364 + 0.5);
    drawstr(IM, f, px, x0, base, c, buf);
    if (LOG && n && *n) fprintf(SPEC, "| %s | %g,%g | %gx%g | %s %dpx | %s `%s` | \"%s\" %s |\n", n, x, y, w, h, fname(f), px, hx(c), tok(c), buf, al == 0 ? "izq" : al == 1 ? "centro" : "der");
    return tw;
}
static void IC(const char *n, int cp, int sz, double cx, double cy, Col c) {
    FT_Set_Pixel_Sizes(FI.f, 0, sz);
    if (FT_Load_Glyph(FI.f, FT_Get_Char_Index(FI.f, cp), FT_LOAD_NO_HINTING | FT_LOAD_NO_BITMAP) || !FT_Get_Char_Index(FI.f, cp)) { fprintf(stderr, "sin glifo %X\n", cp); return; }
    FT_GlyphSlot g = FI.f->glyph; FT_BBox bb; FT_Outline_Get_CBox(&g->outline, &bb);
    double gw = (bb.xMax - bb.xMin) / 64.0, gh = (bb.yMax - bb.yMin) / 64.0;
    double ox = cx - gw / 2 - bb.xMin / 64.0, oy = cy + gh / 2 + bb.yMin / 64.0;   // origen (baseline) para centrar el glifo
    FT_Outline_Translate(&g->outline, (FT_Pos)((ox - floor(ox)) * 64), (FT_Pos)((ceil(oy) - oy) * 64));
    FT_Render_Glyph(g, FT_RENDER_MODE_NORMAL);
    for (int j = 0; j < (int)g->bitmap.rows; j++) for (int i = 0; i < (int)g->bitmap.width; i++)
        put(IM, (int)floor(ox) + g->bitmap_left + i, (int)ceil(oy) - g->bitmap_top + j, c, g->bitmap.buffer[j * g->bitmap.pitch + i] / 255.0);
    if (LOG && n && *n) fprintf(SPEC, "| %s | centro %g,%g | %dpx | icono U+%04X | %s `%s` | |\n", n, cx, cy, sz, cp, hx(c), tok(c));
}
// párrafo: líneas de alto lh, hasta maxl líneas
static int P(const char *n, Font f, int px, int lh, double x, double y, double w, int maxl, int al, Col c, const char *s) {
    char words[80][64]; int nw = 0; const char *p = s;
    while (*p && nw < 80) { int k = 0; while (*p && *p != ' ' && k < 63) words[nw][k++] = *p++; words[nw][k] = 0; nw++; while (*p == ' ') p++; }
    char line[512] = ""; int ln = 0, i = 0;
    if (LOG && n && *n) fprintf(SPEC, "| %s | %g,%g | %gx%d | %s %dpx, interlineado %d | %s `%s` | máx %d líneas, %s |\n", n, x, y, w, lh * maxl, fname(f), px, lh, hx(c), tok(c), maxl, al == 0 ? "izq" : "centro");
    int sl = LOG; LOG = 0;
    while (i < nw && ln < maxl) {
        line[0] = 0;
        while (i < nw) { char t[512]; snprintf(t, 512, "%s%s%s", line, *line ? " " : "", words[i]); if (twidth(f, px, t) > w && *line) break; strcpy(line, t); i++; }
        if (i < nw && ln == maxl - 1) { char t[512]; snprintf(t, 512, "%s %s", line, words[i]); strcpy(line, t); }
        T(0, f, px, x, y + ln * lh, w, lh, al, c, line); ln++;
    }
    LOG = sl; return ln;
}
static void SEC(const char *t) { if (LOG) fprintf(SPEC, "\n**%s**\n\n| elemento | x,y | tamaño | estilo | color | notas |\n|---|---|---|---|---|---|\n", t); }

// iconos (Nerd Font, rango Font Awesome)
enum { I_HOME = 0xF015, I_BOOK = 0xF02D, I_PHONES = 0xF025, I_HIST = 0xF1DA, I_COG = 0xF013, I_WIFI = 0xF1EB, I_SUN = 0xF185, I_GLOBE = 0xF0AC,
       I_FOLDER = 0xF07B, I_TERM = 0xF120, I_POWER = 0xF011, I_MUSIC = 0xF001, I_PLAY = 0xF04B, I_PAUSE = 0xF04C, I_PREV = 0xF048, I_NEXT = 0xF051,
       I_BACK = 0xF053, I_FWD = 0xF054, I_SEARCH = 0xF002, I_LIST = 0xF03A, I_GRID = 0xF00A, I_FONT = 0xF031, I_BATT = 0xF240, I_MARK = 0xF02E,
       I_UNDO = 0xF0E2, I_REDO = 0xF01E, I_MOON = 0xF186, I_LOCK = 0xF023, I_CLOSE = 0xF00D, I_CHECK = 0xF00C, I_CLOCK = 0xF017, I_REFRESH = 0xF021 };

// ---------- componentes ----------
static void status(void) {
    rect(IM, 0, 0, W, 40, TH->bg);
    T("barra-estado-hora", FB, 16, 24, 0, 100, 40, 0, TH->tx, "21:47");
    IC("barra-estado-wifi", I_WIFI, 18, 462, 20, TH->tx);
    T("barra-estado-bateria-%", FR, 16, 482, 0, 64, 40, 2, TH->tx, "86 %");
    IC("barra-estado-bateria-icono", I_BATT, 22, 566, 20, TH->tx);
}
static void header(const char *t) { T("titulo-pantalla", FB, 28, 24, 48, 360, 56, 0, TH->tx, t); }
static void nav(int act) {
    SEC("Barra inferior (5 pestañas, 120x72, fija)");
    rect(IM, 0, 952, W, 72, TH->surf); rect(IM, 0, 952, W, 1, TH->line);
    if (LOG) fprintf(SPEC, "| nav-fondo | 0,952 | 600x72 | - | %s `surf` | línea superior 1px `line` |\n", hx(TH->surf));
    const char *lb[] = {"Inicio", "Biblioteca", "Escuchar", "Historial", "Ajustes"}; int ic[] = {I_HOME, I_BOOK, I_PHONES, I_HIST, I_COG};
    for (int i = 0; i < 5; i++) {
        int cx = i * 120 + 60, a = i == act; char nm[64];
        if (a) { snprintf(nm, 64, "nav-%d-pastilla-activa", i); box(nm, cx - 32, 959, 64, 32, 16, TH->accsoft, 0, TH->line); }
        snprintf(nm, 64, "nav-%d-icono", i); IC(nm, ic[i], 22, cx, 975, a ? TH->acc : TH->tx2);
        snprintf(nm, 64, "nav-%d-etiqueta", i); T(nm, a ? FB : FR, 14, i * 120, 994, 120, 20, 1, a ? TH->acc : TH->tx2, lb[i]);
    }
}
static void sw(const char *n, int x, int y, int on) {  // caja 80x56, pista 56x32
    char nm[96]; snprintf(nm, 96, "%s-pista", n);
    box(nm, x + 12, y + 12, 56, 32, 16, on ? TH->acc : TH->card, on ? 0 : 2, TH->line);
    snprintf(nm, 96, "%s-perilla", n);
    box(nm, on ? x + 12 + 28 : x + 12 + 4, y + 16, 24, 24, 12, on ? TH->onacc : TH->tx2, 0, TH->line);
}
static void slider(const char *n, int x, int y, int w, double v) {  // área 56 de alto
    char nm[96]; int cy = y + 28; snprintf(nm, 96, "%s-pista", n);
    box(nm, x, cy - 3, w, 6, 3, TH->line, 0, TH->line);
    snprintf(nm, 96, "%s-relleno", n); box(nm, x, cy - 3, (w - 28) * v + 14, 6, 3, TH->acc, 0, TH->line);
    snprintf(nm, 96, "%s-perilla", n); double tx = x + (w - 28) * v;
    rrect(IM, tx - 3, cy - 17, 34, 34, 17, TH->bg, 1);
    box(nm, tx, cy - 14, 28, 28, 14, TH->acc, 0, TH->line);
}
// kind: 0 primario, 1 secundario, 2 texto; st: 0 normal, 1 presionado, 2 deshabilitado
static void btn(const char *n, int x, int y, int w, int h, int kind, int st, const char *lab, int icon) {
    Col fill, tc, bc = TH->line; int bw = 0;
    if (kind == 0) { fill = st == 1 ? TH->press : st == 2 ? TH->card : TH->acc; tc = st == 2 ? TH->dis : TH->onacc; }
    else if (kind == 1) { fill = st == 1 ? TH->line : TH->card; tc = st == 2 ? TH->dis : TH->tx; bw = 1; if (st == 2) bc = TH->card; }
    else { fill = st == 1 ? TH->accsoft : TH->bg; tc = st == 2 ? TH->dis : TH->acc; }
    if (kind == 2) { if (st == 1) box(n, x, y, w, h, 12, fill, 0, bc); }
    else box(n, x, y, w, h, 12, fill, bw, bc);
    double tw = twidth(FB, 18, lab), total = tw + (icon ? 30 : 0), x0 = x + (w - total) / 2;
    char nm[96];
    if (icon) { snprintf(nm, 96, "%s-icono", n); IC(nm, icon, 20, x0 + 10, y + h / 2.0, tc); }
    snprintf(nm, 96, "%s-texto", n); T(nm, FB, 18, x0 + (icon ? 30 : 0), y, tw + 4, h, 0, tc, lab);
}
static int chip(const char *n, int x, int y, const char *lab, int act) {
    int w = (int)twidth(FB, 16, lab) + 36;
    box(n, x, y, w, 48, 24, act ? TH->acc : TH->card, act ? 0 : 1, TH->line);
    T(0, FB, 16, x, y, w, 48, 1, act ? TH->onacc : TH->tx, lab); return w;
}
static const unsigned CT_L[] = {0xCFC8BA, 0xBDB6A8, 0xD9D3C6, 0xAFA99B, 0xE0DACD, 0xB9B3A5, 0xC6BFB0, 0xA7A193};
static const unsigned CT_D[] = {0x4A4232, 0x3C3527, 0x544B39, 0x40382A, 0x5B523F, 0x363024, 0x4E4635, 0x453D2D};
static void cover(const char *n, int x, int y, int w, int h, int idx, const char *title, const char *autor, double prog) {
    Col bgc = hex((TH == &NOCHE ? CT_D : CT_L)[idx & 7]); Col ink = TH == &NOCHE ? hex(0xE8CF9E) : hex(0x2B2822);
    if (LOG && n && *n) fprintf(SPEC, "| %s | %d,%d | %dx%d | r%d | portada real o gris `%s` (rotar 8 tonos) | borde 1px `line`; progreso %s |\n", n, x, y, w, h, w > 100 ? 8 : 4, hx(bgc), prog > 0 ? "barra 4px" : "no");
    int sl = LOG; LOG = 0;
    box(0, x, y, w, h, w > 100 ? 8 : 4, bgc, 1, TH->line);
    if (w >= 100) {
        int px = w >= 150 ? 20 : 15; rect(IM, x + w / 8, y + h / 7, w * 3 / 4, 2, ink);
        P(0, FSB, px, px + 6, x + 12, y + h / 7 + 12, w - 24, 5, 1, ink, title);
        T(0, FR, w >= 150 ? 14 : 12, x + 8, y + h - (w >= 150 ? 40 : 30), w - 16, 20, 1, ink, autor);
    }
    if (prog > 0) { rrect(IM, x + 8, y + h - 12, w - 16, 4, 2, TH->bg, 0.8); rrect(IM, x + 8, y + h - 12, (w - 16) * prog, 4, 2, TH->acc, 1); }
    LOG = sl;
}
static void bar(const char *n, int x, int y, int w, double v, int hgt) {
    box(n, x, y, w, hgt, hgt / 2.0, TH->line, 0, TH->line);
    if (v > 0) rrect(IM, x, y, w * v < hgt ? hgt : w * v, hgt, hgt / 2.0, TH->acc, 1);
}
static void scrim(double a) { for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) put(IM, x, y, hex(0), a); }
static void fondo(void) { rect(IM, 0, 0, W, H, TH->bg); }

// ---------- pantallas ----------
static void s_inicio(void) {
    fondo(); status();
    SEC("Cabecera"); T("saludo", FR, 18, 24, 52, 400, 28, 0, TH->tx2, "Buenas noches"); T("fecha", FB, 28, 24, 80, 552, 44, 0, TH->tx, "Domingo 27 de diciembre");
    SEC("Tarjeta Continuar leyendo");
    box("tarjeta-continuar", 24, 144, 552, 232, 16, TH->surf, 1, TH->line);
    cover("tarjeta-portada", 40, 160, 120, 180, 0, "Don Quijote de la Mancha", "M. de Cervantes", 0);
    T("tarjeta-rotulo", FB, 15, 184, 160, 376, 24, 0, TH->acc, "Continuar leyendo");
    T("tarjeta-titulo", FB, 22, 184, 188, 376, 32, 0, TH->tx, "Don Quijote de la Mancha");
    T("tarjeta-autor", FR, 17, 184, 220, 376, 26, 0, TH->tx2, "Miguel de Cervantes");
    bar("tarjeta-progreso", 184, 262, 376, 0.42, 6);
    T("tarjeta-detalle", FR, 16, 184, 274, 376, 24, 0, TH->tx2, "Capítulo 7 · 42 %");
    btn("tarjeta-boton-continuar", 184, 304, 376, 56, 0, 0, "Continuar", I_PLAY);
    SEC("Mini reproductor");
    box("mini-fondo", 24, 392, 552, 96, 16, TH->surf, 1, TH->line);
    cover("mini-portada", 40, 408, 64, 64, 3, "", "", 0);
    T("mini-titulo", FB, 18, 120, 404, 370, 28, 0, TH->tx, "Cartas desde el faro");
    T("mini-detalle", FR, 15, 120, 432, 370, 24, 0, TH->tx2, "Cap. 3 · quedan 3 h 41 min");
    bar("mini-progreso", 120, 462, 370, 0.25, 4);
    box("mini-boton-play", 504, 412, 56, 56, 28, TH->acc, 0, TH->line); IC("mini-icono-play", I_PLAY, 22, 534, 440, TH->onacc);
    SEC("Accesos (cuadrícula 3x3, tarjeta 176x112, separación 12)");
    T("accesos-rotulo", FB, 20, 24, 504, 300, 32, 0, TH->tx, "Accesos");
    const char *nm[] = {"Biblioteca", "Audiolibros", "Música", "WiFi", "Brillo", "Navegador", "Archivos", "Terminal", "Apagar"};
    int ic[] = {I_BOOK, I_PHONES, I_MUSIC, I_WIFI, I_SUN, I_GLOBE, I_FOLDER, I_TERM, I_POWER};
    for (int i = 0; i < 9; i++) {
        int x = 24 + (i % 3) * 188, y = 548 + (i / 3) * 124; char n[64];
        snprintf(n, 64, "acceso-%s", nm[i]); box(n, x, y, 176, 112, 16, TH->surf, 1, TH->line);
        snprintf(n, 64, "acceso-%s-icono", nm[i]); IC(n, ic[i], 32, x + 36, y + 40, i == 8 ? TH->acc : TH->tx);
        snprintf(n, 64, "acceso-%s-etiqueta", nm[i]); T(n, FB, 17, x + 16, y + 68, 144, 28, 0, TH->tx, nm[i]);
    }
    nav(0);
}
static const char *LIB[][2] = {{"Don Quijote de la Mancha", "Miguel de Cervantes"}, {"Cartas desde el faro", "Ismael Duarte"}, {"Atlas de nubes menores", "Lía Ferraz"},
    {"Manual de la paciencia", "Tomás Arce"}, {"Los años de sal", "Irene Valdés"}, {"Pequeña historia del tiempo", "Camilo Rey"}, {"La casa de los espejos", "Nora Beltrán"}, {"Memorias de un cartógrafo", "Álvaro Lugo"}};
static const double LIBP[] = {0.42, 0.25, 0, 0.8, 0, 0.1, 1, 0};
static void filtros(int act) {
    SEC("Filtros (chips 48 de alto, área táctil 56)");
    int x = 24; const char *f[] = {"Todos 24", "Leyendo 3", "Sin leer 17", "Terminados 4"};
    for (int i = 0; i < 4; i++) { char n[48]; snprintf(n, 48, "filtro-%d", i); x += chip(n, x, 184, f[i], i == act) + 8; }
}
static void s_bib(int lista) {
    fondo(); status(); header("Biblioteca");
    SEC("Cabecera"); box("alternar-vista", 464, 48, 112, 56, 12, TH->card, 1, TH->line);
    box("alternar-activo", lista ? 520 : 468, 52, 52, 48, 8, TH->accsoft, 0, TH->line);
    IC("alternar-icono-grilla", I_GRID, 22, 494, 76, lista ? TH->tx2 : TH->acc); IC("alternar-icono-lista", I_LIST, 22, 548, 76, lista ? TH->acc : TH->tx2);
    box("busqueda", 24, 112, 552, 56, 12, TH->card, 1, TH->line); IC("busqueda-icono", I_SEARCH, 20, 52, 140, TH->tx2);
    T("busqueda-texto", FR, 18, 80, 112, 480, 56, 0, TH->tx2, "Buscar título o autor");
    filtros(0);
    if (!lista) {
        SEC("Grilla de portadas (3 columnas de 168x252, separación horizontal 24, vertical 16; título 2 líneas + autor)");
        for (int i = 0; i < 6; i++) {
            int x = 24 + (i % 3) * 192, y = 252 + (i / 3) * 334; char n[64];
            snprintf(n, 64, "grilla-%d-portada", i); cover(n, x, y, 168, 252, i, LIB[i][0], LIB[i][1], LIBP[i]);
            if (i == 2 || i == 4) { box(0, x + 8, y + 8, 64, 24, 12, TH->acc, 0, TH->line); T(0, FB, 14, x + 8, y + 8, 64, 24, 1, TH->onacc, "Nuevo"); }
            snprintf(n, 64, "grilla-%d-titulo", i); P(n, FB, 16, 20, x, y + 260, 168, 2, 0, TH->tx, LIB[i][0]);
            snprintf(n, 64, "grilla-%d-autor", i); T(n, FR, 14, x, y + 300, 168, 18, 0, TH->tx2, LIB[i][1]);
        }
    } else {
        SEC("Lista (filas de 96, portada 56x84, separador 1px desde x=96)");
        for (int i = 0; i < 7; i++) {
            int y = 248 + i * 96; char n[64], m[64];
            snprintf(n, 64, "fila-%d-portada", i); cover(n, 24, y + 6, 56, 84, i, "", "", LIBP[i] < 1 ? LIBP[i] : 0);
            snprintf(n, 64, "fila-%d-titulo", i); T(n, FB, 19, 96, y + 12, 392, 28, 0, TH->tx, LIB[i][0]);
            snprintf(n, 64, "fila-%d-autor", i); T(n, FR, 16, 96, y + 40, 392, 24, 0, TH->tx2, LIB[i][1]);
            snprintf(m, 64, "%s · %s", i % 3 == 1 ? "PDF" : "EPUB", LIBP[i] >= 1 ? "Terminado" : LIBP[i] > 0 ? "Leyendo" : "Sin leer");
            snprintf(n, 64, "fila-%d-meta", i); T(n, FR, 15, 96, y + 64, 392, 22, 0, TH->tx2, m);
            if (LIBP[i] > 0 && LIBP[i] < 1) { snprintf(m, 64, "%d %%", (int)(LIBP[i] * 100)); snprintf(n, 64, "fila-%d-porcentaje", i); T(n, FB, 17, 496, y + 12, 80, 28, 2, TH->acc, m); }
            else if (LIBP[i] >= 1) IC(0, I_CHECK, 20, 556, y + 26, TH->tx2);
            rect(IM, 96, y + 95, 480, 1, TH->line);
        }
    }
    nav(1);
}
static const char *QUIJOTE = "En un lugar de la Mancha, de cuyo nombre no quiero acordarme, no ha mucho tiempo que vivía un hidalgo de los de lanza en astillero, adarga antigua, rocín flaco y galgo corredor. Una olla de algo más vaca que carnero, salpicón las más noches, duelos y quebrantos los sábados, lentejas los viernes, algún palomino de añadidura los domingos, consumían las tres partes de su hacienda. El resto della concluían sayo de velarte, calzas de velludo para las fiestas con sus pantuflos de lo mismo, y los días de entresemana se honraba con su vellorí de lo más fino. Tenía en su casa una ama que pasaba de los cuarenta, y una sobrina que no llegaba a los veinte, y un mozo de campo y plaza, que así ensillaba el rocín como tomaba la podadera. Frisaba la edad de nuestro hidalgo con los cincuenta años; era de complexión recia, seco de carnes, enjuto de rostro, gran madrugador y amigo de la caza. Quieren decir que tenía el sobrenombre de Quijada, o Quesada, que en esto hay alguna diferencia en los autores que deste caso escriben.";
static void s_lectura(int px, int lh) {
    fondo(); LOG = LOG;
    SEC("Página de lectura (sin barras)");
    T("pagina-cabecera", FR, 14, 40, 20, 520, 24, 0, TH->tx2, "Capítulo I · Que trata de la condición del famoso hidalgo");
    // texto justificado
    char words[400][64]; int nw = 0; const char *p = QUIJOTE;
    while (*p && nw < 400) { int k = 0; while (*p && *p != ' ' && k < 63) words[nw][k++] = *p++; words[nw][k] = 0; nw++; while (*p == ' ') p++; }
    int i = 0, ln = 0; double mw = 520;
    if (LOG) fprintf(SPEC, "| pagina-texto | 40,64 | 520x912 | DejaVu Serif %dpx, interlineado %d | %s `tx` | justificado, última línea a la izquierda; sangría de párrafo 0 |\n", px, lh, hx(TH->tx));
    while (i < nw && 64 + (ln + 1) * lh <= 976) {
        int a = i; double tw = 0; int cnt = 0;
        while (i < nw) { double w = twidth(FS, px, words[i]); double sp = cnt ? adv(FS, px, ' ') : 0; if (tw + sp + w > mw && cnt) break; tw += sp + w; i++; cnt++; }
        int last = i >= nw; double gap = (cnt > 1 && !last) ? (mw - (tw - (cnt - 1) * adv(FS, px, ' '))) / (cnt - 1) : adv(FS, px, ' ');
        double x = 40; int base = 64 + ln * lh + lh / 2 + (int)(px * 0.364 + .5);
        for (int k = a; k < i; k++) { x += drawstr(IM, FS, px, x, base, TH->tx, words[k]) + gap; }
        ln++;
    }
    T("pie-pagina", FR, 14, 40, 992, 300, 24, 0, TH->tx2, "pág. 142 de 338");
    T("pie-porcentaje", FR, 14, 460, 992, 100, 24, 2, TH->tx2, "42 %");
    rect(IM, 0, 1021, W, 3, TH->line); rect(IM, 0, 1021, 252, 3, TH->acc);
    if (LOG) fprintf(SPEC, "| pie-progreso | 0,1021 | 600x3 (relleno 42 %% = 252px) | - | `line` / `acc` | |\n");
}
static void s_lectura_barras(void) {
    int sl = LOG; LOG = 0; s_lectura(23, 36); LOG = sl;
    SEC("Barra superior (aparece al tocar el centro; 600x72)");
    rect(IM, 0, 0, W, 72, TH->surf); rect(IM, 0, 72, W, 1, TH->line);
    IC("sup-volver", I_BACK, 22, 36, 36, TH->tx); T("sup-titulo", FB, 18, 80, 0, 376, 72, 1, TH->tx, "Don Quijote de la Mancha");
    IC("sup-marcador", I_MARK, 22, 492, 36, TH->acc); IC("sup-indice", I_LIST, 22, 548, 36, TH->tx);
    SEC("Barra inferior (600x168 desde y=856)");
    rect(IM, 0, 856, W, 168, TH->surf); rect(IM, 0, 856, W, 1, TH->line);
    slider("inf-pagina", 24, 864, 552, 0.42);
    T("inf-capitulo", FR, 15, 24, 920, 400, 24, 0, TH->tx2, "Capítulo I · pág. 142 de 338"); T("inf-porcentaje", FB, 15, 476, 920, 100, 24, 2, TH->tx, "42 %");
    const char *lb[] = {"Índice", "Buscar", "Brillo", "Texto"}; int ic[] = {I_LIST, I_SEARCH, I_SUN, I_FONT};
    for (int i = 0; i < 4; i++) { char n[48]; snprintf(n, 48, "inf-%s-icono", lb[i]); IC(n, ic[i], 24, i * 150 + 75, 972, i == 3 ? TH->acc : TH->tx);
        snprintf(n, 48, "inf-%s-etiqueta", lb[i]); T(n, FR, 14, i * 150, 994, 150, 20, 1, i == 3 ? TH->acc : TH->tx2, lb[i]); }
}
static void s_lectura_ajustes(void) {
    int sl = LOG; LOG = 0; s_lectura(23, 36); LOG = sl; scrim(0.45);
    SEC("Hoja inferior de ajustes de lectura (y=520..1024, esquinas superiores r24, escrim negro 45 %)");
    rrect(IM, 0, 520, W, 560, 24, TH->surf, 1); if (LOG) fprintf(SPEC, "| hoja-fondo | 0,520 | 600x504 | r24 arriba | %s `surf` | |\n", hx(TH->surf));
    rrect(IM, 276, 532, 48, 5, 2.5, TH->line, 1);
    T("hoja-titulo", FB, 20, 24, 548, 400, 44, 0, TH->tx, "Ajustes de lectura"); IC("hoja-cerrar", I_CLOSE, 22, 548, 570, TH->tx2);
    T("brillo-rotulo", FB, 17, 24, 600, 300, 28, 0, TH->tx, "Brillo"); T("brillo-valor", FR, 17, 436, 600, 140, 28, 2, TH->tx2, "62 %");
    IC("brillo-icono-min", I_SUN, 14, 36, 654, TH->tx2); IC("brillo-icono-max", I_SUN, 26, 564, 654, TH->tx2);
    slider("brillo", 64, 626, 472, 0.62);
    T("tam-rotulo", FB, 17, 24, 692, 300, 28, 0, TH->tx, "Tamaño de letra"); T("tam-valor", FR, 17, 436, 692, 140, 28, 2, TH->tx2, "23 px");
    box("tam-menos", 24, 722, 72, 56, 12, TH->card, 1, TH->line); T("tam-menos-texto", FB, 18, 24, 722, 72, 56, 1, TH->tx, "A−");
    box("tam-mas", 504, 722, 72, 56, 12, TH->card, 1, TH->line); T("tam-mas-texto", FB, 24, 504, 722, 72, 56, 1, TH->tx, "A+");
    for (int k = 0; k < 7; k++) { double cx = 128 + k * 57.33; box(0, cx - (k == 3 ? 9 : 4), 750 - (k == 3 ? 9 : 4), k == 3 ? 18 : 8, k == 3 ? 18 : 8, 9, k == 3 ? TH->acc : TH->line, 0, TH->line); }
    if (LOG) fprintf(SPEC, "| tam-pasos | centros x=128+57.33*k, y=750 | 7 puntos (8px; activo 18px `acc`) | tamaños 17,19,21,23,26,29,33 px | | |\n");
    T("fuente-rotulo", FB, 17, 24, 796, 300, 28, 0, TH->tx, "Tipografía");
    chip("fuente-serif", 24, 828, "Serif", 1); chip("fuente-sans", 24 + 100, 828, "Sans", 0); chip("fuente-mono", 24 + 100 + 96, 828, "Mono", 0);
    T("tema-rotulo", FB, 17, 24, 892, 300, 28, 0, TH->tx, "Tema");
    const char *tm[] = {"Papel", "Noche ámbar", "Automático"};
    box("tema-fondo", 24, 924, 552, 56, 14, TH->card, 1, TH->line);
    for (int i = 0; i < 3; i++) { char n[48]; snprintf(n, 48, "tema-%d", i);
        if (i == (TH == &NOCHE ? 1 : 0)) box(n, 28 + i * 181, 928, 181, 48, 10, TH->acc, 0, TH->line);
        T(0, FB, 17, 24 + i * 184, 924, 184, 56, 1, i == (TH == &NOCHE ? 1 : 0) ? TH->onacc : TH->tx, tm[i]); }
    if (LOG) fprintf(SPEC, "| tema-segmentos | 24,924 | 3 x 184 x 56 | Inter Bold 17px | activo `acc`/`onacc` | |\n");
}
static void s_escuchar(void) {
    fondo(); status();
    SEC("Cabecera"); IC("volver", I_BACK, 22, 36, 76, TH->tx); T("titulo", FB, 18, 80, 48, 440, 56, 1, TH->tx, "Escuchando"); IC("capitulos", I_LIST, 22, 548, 76, TH->tx);
    SEC("Portada y datos");
    cover("portada", 120, 128, 360, 360, 1, "Cartas desde el faro", "Ismael Duarte", 0);
    T("titulo-obra", FB, 26, 24, 508, 552, 40, 1, TH->tx, "Cartas desde el faro");
    T("autor", FR, 18, 24, 548, 552, 28, 1, TH->tx2, "Ismael Duarte · voz de Lucía Pons");
    T("capitulo", FB, 17, 24, 580, 552, 26, 1, TH->acc, "Capítulo 3 · El primer invierno");
    SEC("Progreso"); slider("progreso", 24, 622, 552, 0.25);
    T("tiempo-actual", FR, 15, 24, 680, 200, 24, 0, TH->tx2, "1:12:08"); T("tiempo-restante", FR, 15, 376, 680, 200, 24, 2, TH->tx2, "−3:41:20");
    SEC("Controles (centros y=770)");
    IC("anterior", I_PREV, 26, 112, 770, TH->tx);
    IC("atras30", I_UNDO, 34, 200, 770, TH->tx); T("atras30-num", FB, 14, 184, 756, 32, 28, 1, TH->tx, "30");
    box("play", 256, 726, 88, 88, 44, TH->acc, 0, TH->line); IC("play-icono", I_PAUSE, 34, 300, 770, TH->onacc);
    IC("adelante30", I_REDO, 34, 400, 770, TH->tx); T("adelante30-num", FB, 14, 384, 756, 32, 28, 1, TH->tx, "30");
    IC("siguiente", I_NEXT, 26, 488, 770, TH->tx);
    SEC("Atajos (3 botones 168x56)");
    btn("velocidad", 24, 846, 168, 56, 1, 0, "1,25×", 0); btn("dormir", 216, 846, 168, 56, 1, 0, "Dormir", I_MOON); btn("capitulos-btn", 408, 846, 168, 56, 1, 0, "Capítulos", I_LIST);
    nav(2);
}
static void s_escuchar_lista(void) {
    fondo(); status(); header("Escuchar");
    SEC("Pestañas Audiolibros | Música (segmentado 552x56)");
    box("tabs-fondo", 24, 112, 552, 56, 14, TH->card, 1, TH->line); box("tabs-activa", 28, 116, 270, 48, 10, TH->acc, 0, TH->line);
    T("tab-audiolibros", FB, 17, 28, 112, 270, 56, 1, TH->onacc, "Audiolibros"); T("tab-musica", FB, 17, 300, 112, 272, 56, 1, TH->tx, "Música");
    SEC("Tarjeta Retomar");
    box("retomar-fondo", 24, 184, 552, 192, 16, TH->surf, 1, TH->line); cover("retomar-portada", 40, 200, 128, 128, 1, "Cartas desde el faro", "", 0);
    T("retomar-rotulo", FB, 15, 188, 200, 372, 24, 0, TH->acc, "Retomar"); T("retomar-titulo", FB, 22, 188, 226, 372, 32, 0, TH->tx, "Cartas desde el faro");
    T("retomar-detalle", FR, 15, 188, 260, 372, 24, 0, TH->tx2, "Cap. 3 · 1:12:08 de 4:53:28"); bar("retomar-progreso", 188, 290, 372, 0.25, 6);
    btn("retomar-boton", 188, 304, 372, 56, 0, 0, "Reanudar", I_PLAY);
    T("lista-rotulo", FB, 20, 24, 392, 400, 32, 0, TH->tx, "Audiolibros");
    const char *tt[] = {"Cartas desde el faro", "Los años de sal", "Manual de la paciencia", "Atlas de nubes menores", "Memorias de un cartógrafo"};
    const char *au[] = {"Ismael Duarte · 4 h 53 min", "Irene Valdés · 7 h 10 min", "Tomás Arce · 3 h 02 min", "Lía Ferraz · 6 h 41 min", "Álvaro Lugo · 9 h 25 min"}; double pg[] = {0.25, 0, 0.8, 0.1, 0};
    SEC("Filas (88 de alto, portada 64x64)");
    for (int i = 0; i < 5; i++) { int y = 436 + i * 88; char n[48], m[16];
        snprintf(n, 48, "fila-%d-portada", i); cover(n, 24, y + 12, 64, 64, i + 1, "", "", 0);
        snprintf(n, 48, "fila-%d-titulo", i); T(n, FB, 18, 104, y + 8, 380, 28, 0, TH->tx, tt[i]);
        snprintf(n, 48, "fila-%d-autor", i); T(n, FR, 15, 104, y + 36, 380, 24, 0, TH->tx2, au[i]);
        snprintf(n, 48, "fila-%d-progreso", i); bar(n, 104, y + 68, 380, pg[i], 4);
        if (pg[i] > 0) { snprintf(m, 16, "%d %%", (int)(pg[i] * 100)); T(0, FB, 15, 496, y + 8, 80, 28, 2, TH->acc, m); }
        rect(IM, 104, y + 87, 472, 1, TH->line); }
    nav(2);
}
static void s_wifi(void) {
    fondo(); status(); header("WiFi"); sw("wifi-interruptor", 496, 48, 1);
    SEC("Red conectada");
    box("conectada-fondo", 24, 128, 552, 176, 16, TH->surf, 1, TH->line); box("conectada-circulo", 40, 144, 56, 56, 28, TH->accsoft, 0, TH->line); IC("conectada-icono", I_WIFI, 26, 68, 172, TH->acc);
    T("conectada-nombre", FB, 22, 112, 144, 440, 32, 0, TH->tx, "Casa-5G"); T("conectada-estado", FR, 16, 112, 176, 440, 24, 0, TH->acc, "Conectado · Segura (WPA2)");
    T("conectada-ip", FR, 15, 112, 202, 440, 24, 0, TH->tx2, "192.168.1.34 · Señal excelente");
    btn("conectada-detalles", 40, 232, 252, 56, 1, 0, "Detalles", 0); btn("conectada-olvidar", 308, 232, 252, 56, 1, 0, "Olvidar", 0);
    SEC("Redes disponibles"); T("redes-rotulo", FB, 20, 24, 316, 300, 56, 0, TH->tx, "Redes disponibles"); btn("redes-buscar", 396, 316, 180, 56, 2, 0, "Buscar", I_REFRESH);
    const char *rd[][2] = {{"Vecinos_2.4", "WPA2 · Señal buena"}, {"Fibertel-A1B2", "WPA2 · Señal regular"}, {"Cafe del Centro", "Abierta · Señal buena"}, {"TP-Link_7C3A", "WPA2 · Señal débil"}, {"Oficina", "WPA3 · Señal débil"}, {"Invitados", "Abierta · Señal débil"}};
    for (int i = 0; i < 6; i++) { int y = 384 + i * 80; char n[48]; int open = rd[i][1][0] == 'A';
        snprintf(n, 48, "red-%d-nombre", i); T(n, FB, 19, 24, y + 10, 400, 28, 0, TH->tx, rd[i][0]);
        snprintf(n, 48, "red-%d-detalle", i); T(n, FR, 15, 24, y + 40, 400, 24, 0, TH->tx2, rd[i][1]);
        if (!open) { snprintf(n, 48, "red-%d-candado", i); IC(n, I_LOCK, 18, 520, y + 40, TH->tx2); }
        snprintf(n, 48, "red-%d-senal", i); IC(n, I_WIFI, 22, 556, y + 40, i < 3 ? TH->tx : TH->tx2); rect(IM, 24, y + 79, 552, 1, TH->line); }
    nav(4);
}
static void s_ajustes(void) {
    fondo(); status(); header("Ajustes");
    T("grupo-pantalla", FB, 15, 24, 112, 300, 24, 0, TH->tx2, "PANTALLA");
    box("pantalla-tarjeta", 24, 144, 552, 312, 16, TH->surf, 1, TH->line);
    T("brillo-rotulo", FB, 18, 44, 156, 300, 32, 0, TH->tx, "Brillo"); T("brillo-valor", FR, 17, 436, 156, 120, 32, 2, TH->tx2, "62 %");
    IC("brillo-min", I_SUN, 14, 56, 224, TH->tx2); IC("brillo-max", I_SUN, 26, 544, 224, TH->tx2); slider("brillo", 80, 196, 440, 0.62);
    rect(IM, 44, 256, 512, 1, TH->line);
    T("noche-rotulo", FB, 18, 44, 262, 360, 32, 0, TH->tx, "Noche ámbar automática"); T("noche-detalle", FR, 15, 44, 292, 360, 24, 0, TH->tx2, "De 20:00 a 07:00");
    sw("noche-interruptor", 480, 266, 1); rect(IM, 44, 344, 512, 1, TH->line);
    T("tema-rotulo", FB, 18, 44, 352, 300, 32, 0, TH->tx, "Tema"); box("tema-fondo", 44, 392, 512, 56, 14, TH->card, 1, TH->line);
    const char *tm[] = {"Papel", "Noche", "Automático"}; box("tema-activo", 48, 396, 166, 48, 10, TH->acc, 0, TH->line);
    for (int i = 0; i < 3; i++) T(i == 0 ? "tema-opcion-0" : 0, FB, 17, 44 + i * 170, 392, 170, 56, 1, i == 0 ? TH->onacc : TH->tx, tm[i]);
    T("grupo-sistema", FB, 15, 24, 480, 300, 24, 0, TH->tx2, "SISTEMA");
    box("sistema-tarjeta", 24, 512, 552, 288, 16, TH->surf, 1, TH->line);
    const char *sr[][2] = {{"WiFi", "Casa-5G"}, {"Almacenamiento", "12,4 GB libres"}, {"Batería", "86 %"}, {"Acerca de la tableta", "Lenovo Tab M7"}}; int si[] = {I_WIFI, I_FOLDER, I_BATT, I_COG};
    for (int i = 0; i < 4; i++) { int y = 512 + i * 72; char n[48];
        snprintf(n, 48, "sistema-%d-icono", i); IC(n, si[i], 22, 56, y + 36, TH->tx2); snprintf(n, 48, "sistema-%d-rotulo", i); T(n, FB, 18, 88, y, 280, 72, 0, TH->tx, sr[i][0]);
        snprintf(n, 48, "sistema-%d-valor", i); T(n, FR, 16, 330, y, 190, 72, 2, TH->tx2, sr[i][1]); IC(0, I_FWD, 16, 540, y + 36, TH->tx2);
        if (i < 3) rect(IM, 44, y + 71, 512, 1, TH->line); }
    btn("apagar-boton", 24, 832, 552, 56, 1, 0, "Apagar o reiniciar", I_POWER);
    nav(4);
}
static void s_apagar(void) {
    int sl = LOG; LOG = 0; s_inicio(); LOG = sl; scrim(0.55);
    SEC("Diálogo de confirmación (escrim negro 55 % sobre Inicio)");
    int dy = 316; box("dialogo", 48, dy, 504, 396, 24, TH->surf, 0, TH->line);
    box("dialogo-circulo", 264, dy + 28, 72, 72, 36, TH->accsoft, 0, TH->line); IC("dialogo-icono", I_POWER, 32, 300, dy + 64, TH->acc);
    T("dialogo-titulo", FB, 24, 72, dy + 116, 456, 40, 1, TH->tx, "¿Apagar la tableta?");
    P("dialogo-texto", FR, 17, 26, 72, dy + 164, 456, 2, 1, TH->tx2, "Se guardará la posición de lectura y la música se detendrá.");
    btn("dialogo-apagar", 72, dy + 244, 456, 64, 0, 0, "Apagar", I_POWER); btn("dialogo-reiniciar", 72, dy + 320, 222, 56 + 0, 1, 0, "Reiniciar", 0); btn("dialogo-cancelar", 306, dy + 320, 222, 56, 1, 0, "Cancelar", 0);
}
static void s_historial(void) {
    fondo(); status(); header("Historial");
    SEC("Filtros"); int x = 24; const char *f[] = {"Todo", "Libros", "Audio"}; for (int i = 0; i < 3; i++) { char n[32]; snprintf(n, 32, "filtro-%d", i); x += chip(n, x, 112, f[i], i == 0) + 8; }
    struct { const char *g, *t, *s; int au, pc; } r[] = {{"Hoy", "Don Quijote de la Mancha", "Pág. 142 de 338 · hace 2 h", 0, 42}, {0, "Cartas desde el faro", "Audio · Cap. 3 · hace 5 h", 1, 25}, {0, "Manual de la paciencia", "Pág. 201 de 252 · hace 6 h", 0, 80},
        {"Ayer", "Los años de sal", "Audio · Cap. 1 · ayer 22:10", 1, 4}, {0, "Atlas de nubes menores", "Pág. 37 de 360 · ayer 19:32", 0, 10}, {"Esta semana", "La casa de los espejos", "Terminado · jueves", 0, 100}, {0, "Pequeña historia del tiempo", "Pág. 32 de 320 · miércoles", 0, 10}};
    SEC("Filas (88 de alto; rótulo de grupo 36)"); int y = 176;
    for (int i = 0; i < 7; i++) { char n[48], m[16];
        if (r[i].g) { snprintf(n, 48, "grupo-%s", r[i].g); T(n, FB, 15, 24, y, 400, 36, 0, TH->tx2, r[i].g); y += 36; }
        snprintf(n, 48, "fila-%d-portada", i); if (r[i].au) cover(n, 24, y + 12, 64, 64, i, "", "", 0); else cover(n, 28, y + 8, 48, 72, i, "", "", 0);
        snprintf(n, 48, "fila-%d-titulo", i); T(n, FB, 18, 104, y + 10, 380, 28, 0, TH->tx, r[i].t);
        snprintf(n, 48, "fila-%d-detalle", i); T(n, FR, 15, 104, y + 40, 380, 24, 0, TH->tx2, r[i].s);
        
        if (r[i].pc < 100) { snprintf(m, 16, "%d %%", r[i].pc); snprintf(n, 48, "fila-%d-porcentaje", i); T(n, FB, 17, 496, y + 10, 80, 28, 2, TH->acc, m); } else IC(0, I_CHECK, 20, 556, y + 24, TH->tx2);
        rect(IM, 104, y + 87, 472, 1, TH->line); y += 88; }
    nav(3);
}
static void s_componentes(void) {
    fondo(); status(); header("Componentes");
    SEC("Botones (alto 56 mín., radio 12, Inter Bold 18)");
    T("botones-rotulo", FB, 15, 24, 112, 500, 24, 0, TH->tx2, "BOTONES: normal · presionado · deshabilitado");
    const char *st[] = {"Normal", "Presionado", "Inactivo"};
    for (int k = 0; k < 3; k++) { char n[48]; snprintf(n, 48, "boton-primario-%d", k); btn(n, 24 + k * 188, 144, 176, 56, 0, k, st[k], 0);
        snprintf(n, 48, "boton-secundario-%d", k); btn(n, 24 + k * 188, 212, 176, 56, 1, k, st[k], 0);
        snprintf(n, 48, "boton-texto-%d", k); btn(n, 24 + k * 188, 280, 176, 56, 2, k, st[k], 0); }
    T("ctl-rotulo", FB, 15, 24, 360, 500, 24, 0, TH->tx2, "INTERRUPTOR · CONTROL DESLIZANTE · CHIPS");
    sw("interruptor-on", 24, 392, 1); sw("interruptor-off", 120, 392, 0); slider("deslizante", 216, 392, 360, 0.55);
    int x = 24; x += chip("chip-activo", x, 464, "Activo", 1) + 8; x += chip("chip-normal", x, 464, "Normal", 0) + 8;
    T("tarjetas-rotulo", FB, 15, 24, 536, 500, 24, 0, TH->tx2, "TARJETAS Y FILAS");
    box("tarjeta-ejemplo", 24, 568, 552, 112, 16, TH->surf, 1, TH->line); T("tarjeta-ejemplo-titulo", FB, 18, 44, 584, 500, 32, 0, TH->tx, "Tarjeta sobre papel"); T("tarjeta-ejemplo-sub", FR, 16, 44, 618, 500, 28, 0, TH->tx2, "Superficie, borde de 1 px, sin sombra");
    box("fila-presionada", 24, 700, 552, 72, 12, TH->card, 0, TH->line); T("fila-presionada-texto", FB, 18, 44, 700, 500, 72, 0, TH->tx, "Fila presionada (fondo card)");
    box("foco", 24, 792, 552, 72, 12, TH->surf, 3, TH->acc); T("foco-texto", FB, 18, 44, 792, 500, 72, 0, TH->tx, "Elemento enfocado (borde acc 3 px)");
    for (int i = 0; i < 6; i++) { int ic[] = {I_HOME, I_BOOK, I_PHONES, I_WIFI, I_SUN, I_POWER}; IC(0, ic[i], 28, 60 + i * 96, 900, i == 0 ? TH->acc : TH->tx); }
    T("iconos-nota", FR, 15, 24, 918, 552, 24, 0, TH->tx2, "Iconos 28 px (Nerd Font Symbols / Font Awesome)");
    nav(0);
}
static void s_sistema(void) {
    LOG = 0; TH = &PAPEL; fondo(); LOG = 0;
    for (int t = 0; t < 2; t++) {
        const Theme *th = t ? &NOCHE : &PAPEL; int y0 = 24 + t * 300; Col cs[] = {th->bg, th->surf, th->card, th->line, th->tx, th->tx2, th->acc, th->onacc, th->accsoft, th->dis, th->press};
        const char *nn[] = {"bg", "surf", "card", "line", "tx", "tx2", "acc", "onacc", "accsoft", "dis", "press"};
        rrect(IM, 16, y0 - 8, 568, 280, 16, t ? th->bg : th->surf, 1); rrect(IM, 16, y0 - 8, 568, 280, 16, th->line, 0.0);
        T(0, FB, 20, 32, y0, 400, 32, 0, th->tx, th->nombre);
        for (int i = 0; i < 11; i++) { int x = 32 + (i % 6) * 90, y = y0 + 48 + (i / 6) * 112;
            rrect(IM, x, y, 80, 56, 10, th->line, 1); rrect(IM, x + 1, y + 1, 78, 54, 9, cs[i], 1);
            T(0, FB, 14, x - 4, y + 60, 88, 20, 1, th->tx, nn[i]); T(0, FR, 13, x - 4, y + 80, 88, 18, 1, th->tx2, hx(cs[i])); }
    }
    rrect(IM, 16, 620, 568, 388, 16, PAPEL.surf, 1); TH = &PAPEL;
    struct { Font *f; int px; const char *n, *s; } e[] = {{&FB, 40, "Display 40", "Bienvenido"}, {&FB, 28, "Título 28", "Biblioteca"}, {&FB, 22, "Subtítulo 22", "Cartas desde el faro"}, {&FB, 20, "Sección 20", "Accesos"},
        {&FB, 18, "Énfasis 18", "Continuar leyendo"}, {&FR, 17, "Cuerpo 17", "Miguel de Cervantes · 42 %"}, {&FR, 15, "Detalle 15", "Pág. 142 de 338 · hace 2 h"}, {&FR, 14, "Mínimo 14", "Etiquetas de navegación"}};
    int y = 636; for (int i = 0; i < 8; i++) { int h = e[i].px + 12; T(0, *e[i].f, e[i].px, 32, y, 380, h, 0, PAPEL.tx, e[i].s); T(0, FR, 14, 430, y, 140, h, 2, PAPEL.tx2, e[i].n); y += h + 4; }
    T(0, FS, 20, 32, y + 4, 536, 30, 0, PAPEL.tx, "Lectura: DejaVu Serif 20–33 px"); LOG = 1;
}

// ---------- hoja de contacto ----------
static Img *reduce(Img *a, int w, int h) {
    Img *o = img_new(w, h);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int sx0 = x * a->w / w, sx1 = (x + 1) * a->w / w, sy0 = y * a->h / h, sy1 = (y + 1) * a->h / h; int r = 0, g = 0, b = 0, n = 0;
        for (int j = sy0; j < sy1; j++) for (int i = sx0; i < sx1; i++) { uint8_t *q = a->p + (j * a->w + i) * 3; r += q[0]; g += q[1]; b += q[2]; n++; }
        uint8_t *q = o->p + (y * w + x) * 3; q[0] = r / n; q[1] = g / n; q[2] = b / n; }
    return o;
}

typedef struct { const char *file, *titulo; const Theme *th; void (*fn)(void); int a, b; } Pant;
static void f_bib0(void) { s_bib(0); } static void f_bib1(void) { s_bib(1); }
static void f_lec(void) { s_lectura(23, 36); } static void f_lecb(void) { s_lectura_barras(); } static void f_leca(void) { s_lectura_ajustes(); }
int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "uso: maquetas dir_fuentes dir_png cabecera.md salida.md\n"); return 2; }
    char p[512]; themes_init();
    snprintf(p, 512, "%s/Inter_18pt-Regular.ttf", argv[1]); FR = font_load(p); snprintf(p, 512, "%s/Inter_18pt-Bold.ttf", argv[1]); FB = font_load(p);
    snprintf(p, 512, "%s/DejaVuSerif.ttf", argv[1]); FS = font_load(p); snprintf(p, 512, "%s/DejaVuSerif-Bold.ttf", argv[1]); FSB = font_load(p);
    snprintf(p, 512, "%s/symbols.ttf", argv[1]); FI = font_load(p);
    Pant ps[] = {
        {"01-inicio", "Inicio", &PAPEL, s_inicio}, {"02-biblioteca-grilla", "Biblioteca (grilla)", &PAPEL, f_bib0}, {"03-biblioteca-lista", "Biblioteca (lista)", &PAPEL, f_bib1},
        {"04-lectura", "Lectura (sin barras)", &PAPEL, f_lec}, {"05-lectura-barras", "Lectura (barras visibles)", &PAPEL, f_lecb}, {"06-lectura-ajustes", "Lectura (brillo y tamaño de letra)", &PAPEL, f_leca},
        {"07-escuchar-reproductor", "Escuchar: reproductor", &PAPEL, s_escuchar}, {"08-escuchar-biblioteca", "Escuchar: audiolibros y retomar", &PAPEL, s_escuchar_lista},
        {"09-wifi", "WiFi", &PAPEL, s_wifi}, {"10-ajustes", "Ajustes (brillo y sistema)", &PAPEL, s_ajustes}, {"11-apagar", "Apagar (confirmación)", &PAPEL, s_apagar}, {"12-historial", "Historial", &PAPEL, s_historial},
        {"13-componentes", "Componentes y estados", &PAPEL, s_componentes}, {"14-sistema", "Sistema: paleta y tipografía", &PAPEL, s_sistema},
        {"15-inicio-noche", "Inicio (noche ámbar)", &NOCHE, s_inicio}, {"16-lectura-noche", "Lectura (noche ámbar, barras)", &NOCHE, f_lecb}, {"17-reproductor-noche", "Escuchar (noche ámbar)", &NOCHE, s_escuchar},
        {"18-biblioteca-noche", "Biblioteca (noche ámbar)", &NOCHE, f_bib0}, {"19-ajustes-lectura-noche", "Lectura: ajustes (noche ámbar)", &NOCHE, f_leca}, {"20-componentes-noche", "Componentes (noche ámbar)", &NOCHE, s_componentes},
    };
    int n = sizeof ps / sizeof *ps;
    SPEC = fopen(argv[4], "w"); if (!SPEC) return 1;
    FILE *hd = fopen(argv[3], "r"); if (hd) { char b[4096]; size_t k; while ((k = fread(b, 1, sizeof b, hd)) > 0) fwrite(b, 1, k, SPEC); fclose(hd); }
    fprintf(SPEC, "\n---\n\n# Medidas por pantalla\n\nGenerado por `pc/ui-maquetas/maquetas.c` a partir de las mismas llamadas que dibujan las maquetas PNG: lo que dice aquí es exactamente lo que se ve en `lector-c/maquetas/`. Origen (0,0) arriba a la izquierda, píxeles lógicos de 600x1024. Texto: la caja (x,y,w,h) se centra en vertical por la altura de mayúscula (línea base = y + h/2 + 0,364·tamaño); `izq`/`centro`/`der` alinean dentro de la caja y se recorta con «…» si no cabe. Iconos: el glifo se centra por su caja en el punto indicado. Las pantallas en tema noche usan los mismos tokens con la paleta Noche ámbar.\n");
    Img **all = malloc(n * sizeof *all);
    for (int i = 0; i < n; i++) {
        TH = ps[i].th; IM = img_new(W, H);
        // el detalle de medidas solo se escribe para las pantallas del tema papel (las de noche son idénticas con otra paleta)
        LOG = ps[i].th == &PAPEL && i != 13 && i != 12 ? 1 : (i == 12 ? 1 : 0);
        if (LOG) fprintf(SPEC, "\n## %s — `%s.png`\n", ps[i].titulo, ps[i].file);
        ps[i].fn();
        char out[600]; snprintf(out, 600, "%s/%s.png", argv[2], ps[i].file); img_png(IM, out); all[i] = IM;
    }
    // hoja de contacto: 5 columnas
    int cols = 5, rows = (n + cols - 1) / cols, cw = 240, ch = 410, g = 16;
    Img *hoja = img_new(g + cols * (cw + g), g + rows * (ch + 36 + g)); rect(hoja, 0, 0, hoja->w, hoja->h, hex(0x3A3630)); IM = hoja; TH = &NOCHE;
    for (int i = 0; i < n; i++) { Img *r = reduce(all[i], cw, ch); int x = g + (i % cols) * (cw + g), y = g + (i / cols) * (ch + 36 + g);
        for (int j = 0; j < ch; j++) memcpy(hoja->p + ((y + j) * hoja->w + x) * 3, r->p + j * cw * 3, cw * 3);
        LOG = 0; char t[96]; snprintf(t, 96, "%s", ps[i].titulo); T(0, FB, 14, x, y + ch + 4, cw, 28, 1, hex(0xF0E6D2), t); }
    char out[600]; snprintf(out, 600, "%s/00-hoja-de-contacto.png", argv[2]); img_png(hoja, out);
    fclose(SPEC); printf("%d maquetas OK\n", n); return 0;
}
