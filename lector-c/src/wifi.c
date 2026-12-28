/* Pantalla de WiFi: habla con wpa_supplicant por su socket (/run/wpa/wlan0); no pasa claves por la linea de ordenes. */
#include "ui.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

void teclado_abrir(const char *t, const char *inicial, int clave, void (*ok)(const char *), void (*cancelar)(void));
#define SOCK_WPA "/run/wpa/wlan0"

/* ---- cliente wpa ---- */
static int wpa(const char *orden, char *resp, int n) {
    struct sockaddr_un a = { AF_UNIX }, b = { AF_UNIX };
    snprintf(b.sun_path, sizeof b.sun_path, "%s", SOCK_WPA);
    snprintf(a.sun_path, sizeof a.sun_path, "/tmp/lector-c-wpa.%d", (int)getpid());
    int s = socket(AF_UNIX, SOCK_DGRAM, 0); if (s < 0) return -1;
    unlink(a.sun_path);
    if (bind(s, (void *)&a, sizeof a) || chmod(a.sun_path, 0600) || connect(s, (void *)&b, sizeof b)) { close(s); unlink(a.sun_path); return -1; }
    struct timeval tv = { 1, 0 }; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    int r = -1;
    if (send(s, orden, strlen(orden), 0) > 0) { int k = (int)recv(s, resp, n - 1, 0); if (k >= 0) { resp[k] = 0; r = k; } }
    close(s); unlink(a.sun_path);
    return r;
}
static void hexdec(const char *s, char *o, int n) { /* \xNN del ssid */
    int k = 0;
    while (*s && k < n - 1) {
        if (s[0] == '\\' && s[1] == 'x' && s[2] && s[3]) { char h[3] = { s[2], s[3], 0 }; o[k++] = (char)strtol(h, NULL, 16); s += 4; }
        else o[k++] = *s++;
    }
    o[k] = 0;
}

typedef struct { char ssid[80]; int dbm, clave, guardada, conectada, id; char marcas[120], bssid[24]; } Red;
static Red redes[40]; static int nredes;
static char fase[40], ip[40], essid[80], keym[40], bssid_st[24]; static int encendido, tick;
static Despl desp; static char aviso_txt[100];
static Red intento; static int en_intento, n_intento, intento_nueva; static time_t intento_t;

/* Perfiles de redes abiertas: solo viven mientras se usan. Nunca deben llegar a SAVE_CONFIG. */
static int hubo_abierta; /* se creo algun perfil abierto en esta sesion: hay que vigilarlo */
/* 1 abierto, 0 protegido, -1 error o desconocido (en ese caso no se asocia a nada ni se guarda nada) */
static int perfil_abierto(int id) {
    char o[60], b[100]; snprintf(o, sizeof o, "GET_NETWORK %d key_mgmt", id);
    int n = wpa(o, b, sizeof b); if (n <= 0) return -1;
    if (!strncmp(b, "NONE", 4)) return 1;
    if (!strncmp(b, "WPA-PSK", 7) || !strncmp(b, "WPA2-PSK", 8) || !strncmp(b, "SAE", 3) || !strncmp(b, "WPA-EAP", 7) || !strncmp(b, "WPA-PSK-SHA256", 14)) return 0;
    return -1;
}
/* Quita todos los perfiles abiertos (menos "salvo"). 0 = todo bien; -1 = algo fallo (no se debe guardar la config). */
static int purgar_abiertos(int salvo) {
    static char g[4096], c[4096]; char o[60], b[100]; int ok = 0;
    if (wpa("LIST_NETWORKS", g, sizeof g) <= 0) return -1;
    snprintf(c, sizeof c, "%s", g);
    char *sp; for (char *l = strtok_r(c, "\n", &sp); l; l = strtok_r(NULL, "\n", &sp)) {
        if (!(*l >= '0' && *l <= '9')) continue; int id = atoi(l); if (id == salvo) continue;
        int ab = perfil_abierto(id);
        if (ab < 0) { ok = -1; continue; }
        if (ab) { snprintf(o, sizeof o, "REMOVE_NETWORK %d", id); if (wpa(o, b, sizeof b) <= 0 || strncmp(b, "OK", 2)) ok = -1; }
    }
    if (ok == 0 && salvo < 0) hubo_abierta = 0;
    return ok;
}
static int guardar_config(void) {
    char b[100];
    if (purgar_abiertos(-1)) { ui_mensaje("No se guardó: no se pudieron limpiar redes abiertas"); return -1; }
    return wpa("SAVE_CONFIG", b, sizeof b) > 0 && !strncmp(b, "OK", 2) ? 0 : -1;
}

static int nivel(int dbm) { return dbm > -55 ? 4 : dbm > -67 ? 3 : dbm > -78 ? 2 : 1; }

static void leer(void) {
    static char b[16384]; fase[0] = ip[0] = essid[0] = keym[0] = bssid_st[0] = 0;
    encendido = wpa("STATUS", b, sizeof b) >= 0;
    nredes = 0; if (!encendido) return;
    for (char *l = strtok(b, "\n"); l; l = strtok(NULL, "\n")) {
        if (!strncmp(l, "wpa_state=", 10)) snprintf(fase, sizeof fase, "%s", l + 10);
        else if (!strncmp(l, "ip_address=", 11)) snprintf(ip, sizeof ip, "%s", l + 11);
        else if (!strncmp(l, "ssid=", 5)) hexdec(l + 5, essid, sizeof essid);
        else if (!strncmp(l, "key_mgmt=", 9)) snprintf(keym, sizeof keym, "%s", l + 9);
        else if (!strncmp(l, "bssid=", 6)) snprintf(bssid_st, sizeof bssid_st, "%s", l + 6);
    }
    int activa_abierta = !strcmp(fase, "COMPLETED") && !strcmp(keym, "NONE");
    static char g[8192]; static char ids[40][2][80]; static int abierta[40]; int ng = 0;
    if (wpa("LIST_NETWORKS", g, sizeof g) > 0) {
        char *sp; for (char *l = strtok_r(g, "\n", &sp); l; l = strtok_r(NULL, "\n", &sp)) {
            char *id = l, *t1 = strchr(l, '\t'); if (!t1 || !(*id >= '0' && *id <= '9')) continue; *t1++ = 0;
            char *t2 = strchr(t1, '\t'); if (t2) *t2 = 0;
            char ss[80]; hexdec(t1, ss, sizeof ss); int n = atoi(id), ab = perfil_abierto(n);
            if (ab < 0) continue; /* tipo desconocido: no se asocia a ninguna red */
            /* un perfil abierto solo se conserva mientras esta en uso: si no, se borra solo (nunca se une sin que lo pidan) */
            if (ab && !(en_intento && intento.id == n) && !(activa_abierta && !strcmp(ss, essid))) { char o[60], bb[100]; snprintf(o, sizeof o, "REMOVE_NETWORK %d", n); wpa(o, bb, sizeof bb); continue; }
            if (ng < 40) { snprintf(ids[ng][0], 80, "%s", id); snprintf(ids[ng][1], 80, "%s", ss); abierta[ng] = ab; ng++; }
        }
    }
    if (wpa("SCAN_RESULTS", b, sizeof b) <= 0) return;
    char *sp; for (char *l = strtok_r(b, "\n", &sp); l; l = strtok_r(NULL, "\n", &sp)) {
        char *t[5], *p = l; int k = 0; t[0] = p;
        while (k < 4 && (p = strchr(p, '\t'))) { *p++ = 0; t[++k] = p; }
        if (k < 4) continue;
        Red r; memset(&r, 0, sizeof r); hexdec(t[4], r.ssid, sizeof r.ssid); r.dbm = atoi(t[2]); snprintf(r.marcas, sizeof r.marcas, "%s", t[3]); snprintf(r.bssid, sizeof r.bssid, "%s", t[0]);
        if (!r.ssid[0] || r.ssid[0] < 32 || !strncmp(r.ssid, "NVRAM WARNING", 13)) continue;
        r.clave = strstr(r.marcas, "WPA") || strstr(r.marcas, "RSN") || strstr(r.marcas, "SAE") || strstr(r.marcas, "WEP");
        r.id = -1; /* un perfil guardado solo se asocia si coinciden SSID y tipo de seguridad */
        for (int i = 0; i < ng; i++) if (!strcmp(ids[i][1], r.ssid) && abierta[i] == !r.clave) { r.guardada = 1; r.id = atoi(ids[i][0]); }
        /* conectada: SSID, tipo de seguridad (key_mgmt) y, si se conoce, el BSSID del STATUS */
        r.conectada = !strcmp(fase, "COMPLETED") && !strcmp(r.ssid, essid) && (!strcmp(keym, "NONE") == !r.clave);
        int dup = -1; /* misma red = mismo SSID y mismo tipo de seguridad: una abierta nunca reemplaza a una protegida */
        for (int i = 0; i < nredes; i++) if (!strcmp(redes[i].ssid, r.ssid) && redes[i].clave == r.clave) dup = i;
        if (dup >= 0) { /* entre varios AP de la misma red se queda el que esta en uso, o el de mas senal */
            int uso_nuevo = bssid_st[0] && !strcasecmp(r.bssid, bssid_st), uso_viejo = bssid_st[0] && !strcasecmp(redes[dup].bssid, bssid_st);
            if (uso_nuevo || (!uso_viejo && redes[dup].dbm < r.dbm)) redes[dup] = r; continue; }
        if (nredes < 40) redes[nredes++] = r;
    }
    for (int i = 0; i < nredes; i++) for (int j = i + 1; j < nredes; j++) {
        Red *a = &redes[i], *b2 = &redes[j]; int sw = 0;
        if (a->conectada != b2->conectada) sw = b2->conectada; else if (nivel(a->dbm) != nivel(b2->dbm)) sw = nivel(b2->dbm) > nivel(a->dbm); else sw = strcmp(a->ssid, b2->ssid) > 0;
        if (sw) { Red t = *a; *a = *b2; *b2 = t; }
    }
}

static void aviso_w(const char *s) { snprintf(aviso_txt, sizeof aviso_txt, "%s", s); ui_mensaje(s); }
static void conectar(Red *r, const char *clave) {
    char o[400], b[200]; int id = r->id, nueva = 0;
    if (id < 0) {
        if (wpa("ADD_NETWORK", b, sizeof b) <= 0 || !(b[0] >= '0' && b[0] <= '9')) { aviso_w("No se pudo conectar"); return; }
        id = atoi(b); nueva = 1;
        char hex[200] = ""; for (const char *p = r->ssid; *p; p++) { char h[4]; snprintf(h, sizeof h, "%02x", (unsigned char)*p); strcat(hex, h); }
        snprintf(o, sizeof o, "SET_NETWORK %d ssid %s", id, hex); int a = wpa(o, b, sizeof b) > 0 && !strncmp(b, "OK", 2);
        if (clave) snprintf(o, sizeof o, "SET_NETWORK %d psk \"%s\"", id, clave); else snprintf(o, sizeof o, "SET_NETWORK %d key_mgmt NONE", id);
        int c = wpa(o, b, sizeof b) > 0 && !strncmp(b, "OK", 2); memset(o, 0, sizeof o);
        if (!clave && a && c) { /* red abierta: fijada al AP elegido, para que no se una sola a otro con el mismo nombre */
            snprintf(o, sizeof o, "SET_NETWORK %d bssid %s", id, r->bssid); c = wpa(o, b, sizeof b) > 0 && !strncmp(b, "OK", 2); hubo_abierta = 1;
        }
        if (!a || !c) { snprintf(o, sizeof o, "REMOVE_NETWORK %d", id); wpa(o, b, sizeof b); aviso_w("No se pudo usar esa clave"); return; }
    }
    snprintf(o, sizeof o, "SELECT_NETWORK %d", id); wpa(o, b, sizeof b);
    intento = *r; intento.id = id; intento_nueva = nueva; en_intento = 1; n_intento = 0; intento_t = time(NULL); redibujar();
}
static Red elegida;
static void clave_ok(const char *c) { if (strlen(c) < 8 || strlen(c) > 63) { aviso_w("La clave tiene entre 8 y 63 caracteres"); return; } conectar(&elegida, c); }
static void olvidar_si(void) { char o[60], b[100]; snprintf(o, sizeof o, "REMOVE_NETWORK %d", elegida.id); wpa(o, b, sizeof b); guardar_config(); leer(); }
static void conectar_guardada(void) { conectar(&elegida, NULL); }
static void conectar_abierta(void) { conectar(&elegida, NULL); }

static void alternar(void) {
    char c[80]; snprintf(c, sizeof c, "if [ -x /root/tableta ]; then /root/tableta red %s; else sh /root/red.sh %s; fi > /root/red.txt 2>&1 &", encendido ? "no" : "si", encendido ? "no" : "si");
    ui_correr(c); snprintf(aviso_txt, sizeof aviso_txt, encendido ? "Apagando…" : "Encendiendo…");
    tick = -6; encendido = !encendido; redibujar();
}

#define RH 74
static void w_dibujar(void) {
    char b[200];
    g_rect(0, 0, AN, AL, C_FONDO);
    cab_dibujar("WiFi", NULL);
    g_redondo_borde(22, 76, AN - 44, 84, 14, 2, C_LINEA, C_PANEL);
    g_texto(F_NEG, 42, 88, encendido ? "WiFi encendido" : "WiFi apagado", C_TEXTO);
    if (en_intento) snprintf(b, sizeof b, "Conectando a %s…", intento.ssid);
    else if (!encendido) snprintf(b, sizeof b, "%s", aviso_txt[0] && tick < 0 ? aviso_txt : "Tocá para encenderlo");
    else if (!strcmp(fase, "COMPLETED")) snprintf(b, sizeof b, "%s %s", ip[0] ? "Conectado a" : "Buscando dirección en", essid);
    else snprintf(b, sizeof b, "%s", nredes ? "Tocá una red para conectarte" : "Buscando redes…");
    g_texto_ajustado(F_PEQ, 42, 122, AN - 150, b, C_TENUE);
    g_redondo(AN - 22 - 84, 100, 64, 36, 18, encendido ? C_TEXTO : C_LINEA);
    g_redondo(AN - 22 - 84 + (encendido ? 32 : 4), 104, 28, 28, 14, encendido ? C_FONDO : C_TENUE);
    int y0 = 176, vis = AL - NAV_H - y0;
    desp.visible = vis; desp.contenido = nredes * RH; despl_limitar(&desp);
    for (int i = 0; i < nredes; i++) {
        int y = y0 + i * RH - desp.off; if (y + RH < y0 || y > y0 + vis) continue;
        Red *r = &redes[i];
        for (int k = 0; k < 4; k++) g_rect(32 + k * 8, y + 44 - k * 6, 5, 6 + k * 6, k < nivel(r->dbm) ? C_TEXTO : C_LINEA);
        g_texto_ajustado(r->conectada ? F_NEG : F_UI, 88, y + 10, AN - 130, r->ssid, C_TEXTO);
        g_texto(F_PEQ, 88, y + 40, r->conectada ? "Conectada" : r->guardada ? "Guardada" : r->clave ? "Con clave" : "Abierta", C_TENUE);
        g_rect(22, y + RH - 1, AN - 44, 1, C_LINEA);
    }
    barra_despl(&desp, y0, vis);
    nav_dibujar(-1);
}
static void w_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    if (y >= 76 && y < 160) { if (!en_intento) alternar(); return; }
    if (!encendido || en_intento || y < 176) return;
    int i = (y - 176 + desp.off) / RH; if (i < 0 || i >= nredes) return;
    Red *r = &redes[i]; elegida = *r;
    if (r->guardada) {
        if (r->conectada) ui_confirmar(r->clave ? "Estás conectado a esta red. ¿Olvidarla?" : "Conectado a una red abierta. ¿Desconectar y olvidarla?", r->clave ? "Olvidar" : "Desconectar", olvidar_si);
        else ui_confirmar("Red guardada: ¿conectar?", "Conectar", conectar_guardada);
    } else if (strstr(r->marcas, "WEP") || (strstr(r->marcas, "EAP") && !strstr(r->marcas, "PSK"))) aviso_w("Ese tipo de red no está soportado");
    else if (strstr(r->marcas, "SAE") && !strstr(r->marcas, "PSK")) aviso_w("Esa red exige WPA3 y la tablet no lo soporta");
    else if (r->clave) { char t[120]; snprintf(t, sizeof t, "Clave de %s", r->ssid); teclado_abrir(t, "", 1, clave_ok, NULL); }
    else {
        int gemela = 0; for (int k = 0; k < nredes; k++) if (redes[k].clave && !strcmp(redes[k].ssid, r->ssid)) gemela = 1;
        ui_confirmar(gemela ? "ATENCIÓN: hay una red protegida con este mismo nombre y esta es ABIERTA: podría ser una red falsa. ¿Conectar igual?"
                            : "Red abierta, sin clave: lo que envíes puede ser visto por otros. ¿Conectar?", gemela ? "Conectar igual" : "Conectar", conectar_abierta);
    }
}
static void w_arr(int x, int y, int dx, int dy, int fase_) { (void)x; (void)y; (void)dx; despl_arrastrar(&desp, dy, fase_); }
static void w_reloj(void) {
    tick++;
    if (tick < 0) return;
    if (tick % 3 == 0 || en_intento) {
        char b[100]; if (encendido && !en_intento && tick % 15 == 0) wpa("SCAN", b, sizeof b);
        leer();
        if (en_intento) {
            n_intento++;
            if (!strcmp(fase, "COMPLETED") && !strcmp(essid, intento.ssid) && (ip[0] || n_intento > 10)) {
                en_intento = 0; wpa("ENABLE_NETWORK all", b, sizeof b); if (intento.clave) guardar_config(); /* las abiertas no se guardan: guardar_config tambien borra sus perfiles */
                if (!ip[0]) aviso_w("Conectó, pero el router no dio dirección");
            } else if (n_intento > 14) {
                en_intento = 0; char o[60]; if (intento_nueva) { snprintf(o, sizeof o, "REMOVE_NETWORK %d", intento.id); wpa(o, b, sizeof b); }
                wpa("ENABLE_NETWORK all", b, sizeof b); leer();
                if (intento_nueva && intento.clave) { elegida = intento; char t[120]; snprintf(t, sizeof t, "Clave de %s (revisala)", intento.ssid); teclado_abrir(t, "", 1, clave_ok, NULL); }
                else aviso_w("No se pudo conectar");
            }
        }
        redibujar();
    }
}
static void w_entrar(void) { char b[100]; leer(); if (encendido) wpa("SCAN", b, sizeof b); tick = 0; desp.off = 0; }
/* Vigilancia (se llama desde el bucle principal, este o no la pantalla WiFi a la vista) y cierre */
void wifi_vigilar(void) {
    if (en_intento && time(NULL) - intento_t > 20) { /* el intento no avanza si no se mira la pantalla WiFi: vence solo */
        char b[200], o[60]; leer();
        int conectado = !strcmp(fase, "COMPLETED") && !strcmp(essid, intento.ssid);
        if (intento_nueva && !conectado) { snprintf(o, sizeof o, "REMOVE_NETWORK %d", intento.id); wpa(o, b, sizeof b); }
        wpa("ENABLE_NETWORK all", b, sizeof b); en_intento = 0;
        if (conectado && intento.clave) guardar_config();
    }
    if (!hubo_abierta || en_intento) return;
    static char b[2048]; int activa = 0;
    if (wpa("STATUS", b, sizeof b) > 0) {
        char ks[40] = "", st[40] = ""; for (char *l = strtok(b, "\n"); l; l = strtok(NULL, "\n")) { if (!strncmp(l, "key_mgmt=", 9)) snprintf(ks, sizeof ks, "%s", l + 9); else if (!strncmp(l, "wpa_state=", 10)) snprintf(st, sizeof st, "%s", l + 10); }
        activa = !strcmp(st, "COMPLETED") && !strcmp(ks, "NONE");
    }
    if (!activa) purgar_abiertos(-1);
}
void wifi_cerrar(void) { if (hubo_abierta) purgar_abiertos(-1); }
Pantalla P_wifi = { w_dibujar, w_tocar, w_arr, w_reloj, w_entrar, NULL };
