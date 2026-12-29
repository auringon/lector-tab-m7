/* Pantalla de WiFi: habla con wpa_supplicant por su socket (/run/wpa/wlan0); no pasa claves por la linea de ordenes. */
#include "ui.h"
#include <errno.h>
#include <ctype.h>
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
    snprintf(a.sun_path, sizeof a.sun_path, RUTA_CONTROL("lector-c-wpa.%d"), (int)getpid());
    int s = socket(AF_UNIX, SOCK_DGRAM, 0); if (s < 0) return -1;
    unlink(a.sun_path);
    if (bind(s, (void *)&a, sizeof a) || chmod(a.sun_path, 0600) || connect(s, (void *)&b, sizeof b)) { close(s); unlink(a.sun_path); return -1; }
    struct timeval tv = { 1, 0 }; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    int r = -1;
    if (send(s, orden, strlen(orden), 0) > 0) {
        int k = (int)recv(s, resp, n - 1, MSG_TRUNC);
        if (k >= n && !strcmp(orden, "SCAN_RESULTS")) {
            /* Mostrar las filas completas aunque no quepan todos los AP. */
            k = n - 1;
            while (k && resp[k - 1] != '\n') k--;
        }
        if (k >= 0 && k < n) { resp[k] = 0; r = k; }
    }
    close(s); unlink(a.sun_path);
    return r;
}
static void hexdec(const char *s, char *o, int n) {
    int k = 0;
    while (*s && k < n - 1) {
        unsigned char c = *s++;
        if (c == '\\' && *s) {
            switch (*s++) {
            case 'x': {
                if (!isxdigit((unsigned char)s[0]) || !isxdigit((unsigned char)s[1])) { o[0] = 0; return; }
                char h[3] = { s[0], s[1], 0 };
                c = (unsigned char)strtol(h, NULL, 16); s += 2; break;
            }
            case 'n': c = '\n'; break;
            case 'r': c = '\r'; break;
            case 't': c = '\t'; break;
            case 'e': c = 27; break;
            default: c = s[-1]; break;
            }
        }
        if (!c) { o[0] = 0; return; }
        o[k++] = c;
    }
    o[k] = 0;
}

typedef struct { char ssid[80]; int dbm, clave, guardada, conectada, id; char marcas[120], bssid[24]; } Red;
static Red redes[40]; static int nredes;
static char fase[40], ip[40], essid[80], keym[40], bssid_st[24]; static int encendido, tick, id_activo = -1;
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
    if (wpa("LIST_NETWORKS", g, sizeof g) <= 0 || strncmp(g, "network id", 10)) return -1;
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
    if (purgar_abiertos(-1)) return -1;
    return wpa("SAVE_CONFIG", b, sizeof b) > 0 && !strncmp(b, "OK", 2) ? 0 : -1;
}

static int nivel(int dbm) { return dbm > -55 ? 4 : dbm > -67 ? 3 : dbm > -78 ? 2 : 1; }

#ifdef SIN_X
/* Solo para las pruebas en la PC (sin wpa_supplicant): redes de ejemplo para ver la pantalla. */
static void leer(void) {
    static const struct { const char *n, *m; int d; } R[] = { { "Casa-5G", "[WPA2-PSK-CCMP]", -45 }, { "Vecinos_2.4", "[WPA2-PSK-CCMP]", -60 }, { "Fibertel-A1B2", "[WPA2-PSK-CCMP]", -70 },
        { "Cafe del Centro", "[ESS]", -58 }, { "TP-Link_7C3A", "[WPA2-PSK-CCMP]", -80 }, { "Oficina", "[WPA2-PSK-CCMP]", -82 }, { "Invitados", "[ESS]", -85 } };
    encendido = !getenv("LECTOR_WIFI_APAGADO"); snprintf(fase, sizeof fase, "COMPLETED"); snprintf(ip, sizeof ip, "192.168.1.34"); snprintf(essid, sizeof essid, "Casa-5G"); snprintf(keym, sizeof keym, "WPA2-PSK");
    nredes = 0; if (!encendido) return;
    for (int i = 0; i < 7; i++) { Red *r = &redes[nredes++]; memset(r, 0, sizeof *r); snprintf(r->ssid, sizeof r->ssid, "%s", R[i].n); snprintf(r->marcas, sizeof r->marcas, "%s", R[i].m); r->dbm = R[i].d; r->clave = strstr(R[i].m, "PSK") != NULL; r->conectada = i == 0; r->guardada = i == 0; r->id = -1; }
}
#else
static void leer(void) {
    static char b[16384]; fase[0] = ip[0] = essid[0] = keym[0] = bssid_st[0] = 0;
    id_activo = -1;
    encendido = wpa("STATUS", b, sizeof b) >= 0;
    nredes = 0; if (!encendido) return;
    for (char *l = strtok(b, "\n"); l; l = strtok(NULL, "\n")) {
        if (!strncmp(l, "wpa_state=", 10)) snprintf(fase, sizeof fase, "%s", l + 10);
        else if (!strncmp(l, "ip_address=", 11)) snprintf(ip, sizeof ip, "%s", l + 11);
        else if (!strncmp(l, "ssid=", 5)) hexdec(l + 5, essid, sizeof essid);
        else if (!strncmp(l, "key_mgmt=", 9)) snprintf(keym, sizeof keym, "%s", l + 9);
        else if (!strncmp(l, "id=", 3)) id_activo = atoi(l + 3);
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
            if (ab && !(en_intento && intento.id == n) && !(activa_abierta && n == id_activo)) { char o[60], bb[100]; snprintf(o, sizeof o, "REMOVE_NETWORK %d", n); wpa(o, bb, sizeof bb); continue; }
            if (ng < 40) { snprintf(ids[ng][0], 80, "%s", id); snprintf(ids[ng][1], 80, "%s", ss); abierta[ng] = ab; ng++; }
        }
    }
    if (wpa("SCAN_RESULTS", b, sizeof b) <= 0) b[0] = 0;
    int hay_activa = 0;
    char *sp; for (char *l = strtok_r(b, "\n", &sp); l; l = strtok_r(NULL, "\n", &sp)) {
        char *t[5], *p = l; int k = 0; t[0] = p;
        while (k < 4 && (p = strchr(p, '\t'))) { *p++ = 0; t[++k] = p; }
        if (k < 4) continue;
        Red r; memset(&r, 0, sizeof r); hexdec(t[4], r.ssid, sizeof r.ssid); r.dbm = atoi(t[2]); snprintf(r.marcas, sizeof r.marcas, "%s", t[3]); snprintf(r.bssid, sizeof r.bssid, "%s", t[0]);
        if (!r.ssid[0] || (unsigned char)r.ssid[0] < 32 || !strncmp(r.ssid, "NVRAM WARNING", 13)) continue;
        r.clave = strstr(r.marcas, "WPA") || strstr(r.marcas, "RSN") || strstr(r.marcas, "SAE") || strstr(r.marcas, "WEP");
        r.id = -1; /* un perfil guardado solo se asocia si coinciden SSID y tipo de seguridad */
        for (int i = 0; i < ng; i++) if (!strcmp(ids[i][1], r.ssid) && abierta[i] == !r.clave) { r.guardada = 1; r.id = atoi(ids[i][0]); }
        /* conectada: BSSID, SSID y tipo de seguridad deben coincidir con STATUS */
        r.conectada = !strcmp(fase, "COMPLETED") && bssid_st[0] && !strcasecmp(r.bssid, bssid_st) &&
                      !strcmp(r.ssid, essid) && r.clave == !activa_abierta;
        if (r.conectada) {
            r.id = id_activo;
            r.guardada = !activa_abierta;
            snprintf(r.marcas, sizeof r.marcas, "%s", keym);
        }
        int dup = -1; /* misma red = mismo SSID y mismo tipo de seguridad: una abierta nunca reemplaza a una protegida */
        for (int i = 0; i < nredes; i++) if (!strcmp(redes[i].ssid, r.ssid) && redes[i].clave == r.clave) dup = i;
        if (dup >= 0) { /* entre varios AP de la misma red se queda el que esta en uso, o el de mas senal */
            int uso_nuevo = bssid_st[0] && !strcasecmp(r.bssid, bssid_st), uso_viejo = bssid_st[0] && !strcasecmp(redes[dup].bssid, bssid_st);
            if (uso_nuevo || (!uso_viejo && redes[dup].dbm < r.dbm)) redes[dup] = r; continue; }
        if (nredes < 40) redes[nredes++] = r;
    }
    for (int i = 0; i < nredes; i++) if (redes[i].conectada) hay_activa = 1;
    if (!hay_activa && !strcmp(fase, "COMPLETED") && essid[0]) {
        Red *r = &redes[nredes < 40 ? nredes++ : 39];
        memset(r, 0, sizeof *r);
        snprintf(r->ssid, sizeof r->ssid, "%s", essid);
        snprintf(r->marcas, sizeof r->marcas, "%s", keym);
        r->dbm = -100; r->clave = !activa_abierta; r->guardada = r->clave;
        r->id = id_activo; r->conectada = 1;
    }
    for (int i = 0; i < nredes; i++) for (int j = i + 1; j < nredes; j++) {
        Red *a = &redes[i], *b2 = &redes[j]; int sw = 0;
        if (a->conectada != b2->conectada) sw = b2->conectada; else if (nivel(a->dbm) != nivel(b2->dbm)) sw = nivel(b2->dbm) > nivel(a->dbm); else sw = strcmp(a->ssid, b2->ssid) > 0;
        if (sw) { Red t = *a; *a = *b2; *b2 = t; }
    }
}

#endif
static void aviso_w(const char *s) { snprintf(aviso_txt, sizeof aviso_txt, "%s", s); ui_mensaje(s); }
static void conectar(Red *r, const char *clave) {
    char o[400], b[200]; int id = r->id, nueva = 0;
    if (id < 0) {
        if (wpa("ADD_NETWORK", b, sizeof b) <= 0 || !(b[0] >= '0' && b[0] <= '9')) { aviso_w("No se pudo conectar"); return; }
        id = atoi(b); nueva = 1;
        char hex[200] = ""; for (const char *p = r->ssid; *p; p++) { char h[4]; snprintf(h, sizeof h, "%02x", (unsigned char)*p); strcat(hex, h); }
        snprintf(o, sizeof o, "SET_NETWORK %d ssid %s", id, hex); int a = wpa(o, b, sizeof b) > 0 && !strncmp(b, "OK", 2);
        if (clave) snprintf(o, sizeof o, "SET_NETWORK %d psk \"%s\"", id, clave); else snprintf(o, sizeof o, "SET_NETWORK %d key_mgmt NONE", id);
        int c = wpa(o, b, sizeof b) > 0 && !strncmp(b, "OK", 2);
        if (clave) { volatile char *p = o; for (size_t i = 0; i < sizeof o; i++) p[i] = 0; }
        if (!clave && a && c) { /* red abierta: fijada al AP elegido, para que no se una sola a otro con el mismo nombre */
            snprintf(o, sizeof o, "SET_NETWORK %d bssid %s", id, r->bssid); c = wpa(o, b, sizeof b) > 0 && !strncmp(b, "OK", 2); hubo_abierta = 1;
        }
        if (!a || !c) { snprintf(o, sizeof o, "REMOVE_NETWORK %d", id); wpa(o, b, sizeof b); aviso_w("No se pudo usar esa clave"); return; }
    }
    snprintf(o, sizeof o, "SELECT_NETWORK %d", id);
    if (wpa(o, b, sizeof b) <= 0 || strncmp(b, "OK", 2)) {
        if (nueva) { snprintf(o, sizeof o, "REMOVE_NETWORK %d", id); wpa(o, b, sizeof b); }
        aviso_w("No se pudo conectar"); return;
    }
    intento = *r; intento.id = id; intento_nueva = nueva; en_intento = 1; n_intento = 0; intento_t = time(NULL); redibujar();
}
static Red elegida;
static void clave_ok(const char *c) { if (strlen(c) < 8 || strlen(c) > 63) { aviso_w("La clave tiene entre 8 y 63 caracteres"); return; } conectar(&elegida, c); }
static void olvidar_si(void) {
    char o[60], b[100];
    leer();
    if (elegida.id < 0 || id_activo != elegida.id || strcmp(essid, elegida.ssid)) {
        aviso_w("La conexión cambió. Volvé a elegir la red."); return;
    }
    snprintf(o, sizeof o, "REMOVE_NETWORK %d", elegida.id);
    if (wpa(o, b, sizeof b) <= 0 || strncmp(b, "OK", 2)) aviso_w("No se pudo olvidar la red");
    else if (elegida.clave && guardar_config()) aviso_w("Se quitó la red, pero puede volver al reiniciar");
    else aviso_w(elegida.clave ? "Red olvidada" : "Red desconectada");
    leer();
}
static void conectar_guardada(void) { conectar(&elegida, NULL); }
static void conectar_abierta(void) { conectar(&elegida, NULL); }

static void alternar(void) {
    char c[160]; snprintf(c, sizeof c, "if [ -x /root/tableta ]; then /root/tableta red %s; else sh /root/red.sh %s; fi > /root/red.txt 2>&1 &", encendido ? "no" : "si", encendido ? "no" : "si");
    ui_correr(c); snprintf(aviso_txt, sizeof aviso_txt, encendido ? "Apagando…" : "Encendiendo…");
    tick = -6; encendido = !encendido; redibujar();
}

#define RH 80
static const char *NIVEL_TXT[5] = { "sin señal", "débil", "regular", "buena", "excelente" };
static const char *seguridad(const Red *r) {
    if (!r->clave) return "Abierta";
    if (strstr(r->marcas, "SAE") && !strstr(r->marcas, "PSK")) return "WPA3";
    if (strstr(r->marcas, "WEP")) return "WEP";
    if (strstr(r->marcas, "RSN") || strstr(r->marcas, "WPA2")) return "WPA2";
    return "WPA";
}
void wifi_refrescar(void) { leer(); }
const char *wifi_ssid_actual(void) { return encendido && !strcmp(fase, "COMPLETED") ? essid : ""; }
static int lista_vis(int *v) { int n = 0; for (int i = 0; i < nredes; i++) if (!redes[i].conectada) v[n++] = i; return n; }
static Red *conectada_red(void) { for (int i = 0; i < nredes; i++) if (redes[i].conectada) return &redes[i]; return NULL; }
static void w_dibujar(void) {
    char b[200]; int vis[40], nv = lista_vis(vis);
    ui_fondo(); ui_titulo("WiFi");
    int y0 = 376, alto = NAV_Y - y0;
    desp.visible = alto; desp.contenido = nv * RH + 16; despl_limitar(&desp);
    if (encendido) for (int k = 0; k < nv; k++) {
        Red *r = &redes[vis[k]]; int y = y0 + 18 + k * RH - desp.off; if (y + RH < y0 || y > NAV_Y) continue;
        int nl = nivel(r->dbm);
        g_caja(g_inter(19, 1), 24, y, 400, 28, 0, r->ssid, T->tx);
        snprintf(b, sizeof b, "%s%s · Señal %s", r->guardada ? "Guardada · " : "", seguridad(r), NIVEL_TXT[nl]);
        g_caja(g_inter(15, 0), 24, y + 30, 400, 24, 0, b, T->tx2);
        if (r->clave) g_icono(0xF023, 520, y + 30, 18, T->tx2);
        g_icono(0xF1EB, 556, y + 30, 22, nl >= 2 ? T->tx : T->tx2);
        g_rect(24, y + 69, 552, 1, T->line);
    }
    g_rect(0, 112, AN, y0 - 112, T->bg);
    ui_interruptor(508, 60, encendido);
    Red *c = conectada_red();
    ui_tarjeta(24, 128, 552, (encendido && c && !en_intento) ? 176 : 88 + 24, 16);
    g_rr(40, 144, 56, 56, 28, T->accsoft);
    g_icono(0xF1EB, 68, 172, 26, T->acc);
    if (!encendido) {
        g_caja(g_inter(22, 1), 112, 144, 440, 32, 0, "WiFi apagado", T->tx);
        g_caja(g_inter(16, 0), 112, 176, 440, 24, 0, aviso_txt[0] && tick < 0 ? aviso_txt : "Tocá el interruptor para encenderlo", T->tx2);
    } else if (en_intento) {
        g_caja(g_inter(22, 1), 112, 144, 440, 32, 0, intento.ssid, T->tx);
        g_caja(g_inter(16, 0), 112, 176, 440, 24, 0, "Conectando…", T->acc);
    } else if (c) {
        g_caja(g_inter(22, 1), 112, 144, 440, 32, 0, c->ssid, T->tx);
        snprintf(b, sizeof b, "Conectado · %s", c->clave ? (strcmp(seguridad(c), "Abierta") ? "Segura" : "Abierta") : "Abierta");
        if (c->clave) snprintf(b, sizeof b, "Conectado · Segura (%s)", seguridad(c));
        else snprintf(b, sizeof b, "Conectado · Red abierta (sin clave)");
        g_caja(g_inter(16, 0), 112, 176, 440, 24, 0, b, T->acc);
        snprintf(b, sizeof b, "%s%sSeñal %s", ip, ip[0] ? " · " : "", NIVEL_TXT[nivel(c->dbm)]);
        g_caja(g_inter(15, 0), 112, 202, 440, 24, 0, b, T->tx2);
        boton(40, 232, 252, 56, "Detalles", B_SEC, 0, 0); boton(308, 232, 252, 56, "Olvidar", B_SEC, 0, 0);
    } else {
        g_caja(g_inter(22, 1), 112, 144, 440, 32, 0, "Sin conexión", T->tx);
        g_caja(g_inter(16, 0), 112, 176, 440, 24, 0, nredes ? "Elegí una red de la lista" : "Buscando redes…", T->tx2);
    }
    if (encendido) {
        g_caja(g_inter(20, 1), 24, 316, 300, 56, 0, "Redes disponibles", T->tx);
        g_caja(g_inter(18, 1), 470, 316, 70, 56, 0, "Buscar", T->acc);
        g_icono(0xF021, 450, 344, 20, T->acc);
    }
    nav_dibujar(4);
}
static void w_tocar(int x, int y) {
    if (nav_tocar(x, y)) return;
    if (y >= 48 && y < 112 && x >= 480) { if (!en_intento) alternar(); return; }
    if (!encendido || en_intento) return;
    Red *c = conectada_red();
    if (c && y >= 232 && y < 288) {
        elegida = *c;
        if (x >= 308) ui_confirmar(c->clave ? "Estás conectado a esta red. ¿Olvidarla?" : "Conectado a una red abierta. ¿Desconectar y olvidarla?", c->clave ? "Olvidar" : "Desconectar", olvidar_si);
        else if (x < 292) { char t[260]; snprintf(t, sizeof t, "Red: %s\nDirección: %s\nSeguridad: %s\nSeñal: %d dBm", c->ssid, ip[0] ? ip : "sin asignar", seguridad(c), c->dbm); ui_dialogo(0xF1EB, "Detalles de la red", t, "Cerrar", NULL, NULL, NULL); }
        return;
    }
    if (y >= 316 && y < 372 && x >= 400) { char b[100]; wpa("SCAN", b, sizeof b); leer(); aviso_w("Buscando redes…"); return; }
    if (y < 376 || y >= NAV_Y) return;
    int vis[40], nv = lista_vis(vis), k = (y - 376 - 18 + desp.off) / RH;
    if (y - 376 - 18 + desp.off < 0 || k < 0 || k >= nv) return;
    Red *r = &redes[vis[k]]; elegida = *r;
    if (r->guardada) ui_confirmar("Red guardada: ¿conectar?", "Conectar", conectar_guardada);
    else if (strstr(r->marcas, "WEP") || (strstr(r->marcas, "EAP") && !strstr(r->marcas, "PSK"))) aviso_w("Ese tipo de red no está soportado");
    else if (strstr(r->marcas, "SAE") && !strstr(r->marcas, "PSK")) aviso_w("Esa red exige WPA3 y la tablet no lo soporta");
    else if (r->clave) { char t[120]; snprintf(t, sizeof t, "Clave de %s", r->ssid); teclado_abrir(t, "", 1, clave_ok, NULL); }
    else {
        int gemela = 0; for (int j = 0; j < nredes; j++) if (redes[j].clave && !strcmp(redes[j].ssid, r->ssid)) gemela = 1;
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
            if (!strcmp(fase, "COMPLETED") && id_activo == intento.id && !strcmp(essid, intento.ssid) && (ip[0] || n_intento > 10)) {
                en_intento = 0; wpa("ENABLE_NETWORK all", b, sizeof b);
                if (intento_nueva && intento.clave && guardar_config()) aviso_w("Conectó, pero no se pudo guardar la red");
                else if (!ip[0]) aviso_w("Conectó, pero el router no dio dirección");
            } else if (n_intento > 14) {
                en_intento = 0; char o[60]; if (intento_nueva) { snprintf(o, sizeof o, "REMOVE_NETWORK %d", intento.id); wpa(o, b, sizeof b); }
                wpa("ENABLE_NETWORK all", b, sizeof b); leer();
                if (intento_nueva && intento.clave) { elegida = intento; elegida.id = -1; char t[120]; snprintf(t, sizeof t, "Clave de %s (revisala)", intento.ssid); teclado_abrir(t, "", 1, clave_ok, NULL); }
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
        int conectado = !strcmp(fase, "COMPLETED") && id_activo == intento.id && !strcmp(essid, intento.ssid);
        if (intento_nueva && !conectado) { snprintf(o, sizeof o, "REMOVE_NETWORK %d", intento.id); wpa(o, b, sizeof b); }
        wpa("ENABLE_NETWORK all", b, sizeof b); en_intento = 0;
        if (conectado && intento_nueva && intento.clave && guardar_config()) aviso_w("Conectó, pero no se pudo guardar la red");
    }
    if (!hubo_abierta || en_intento) return;
    static char b[2048]; int activa = 0;
    if (wpa("STATUS", b, sizeof b) <= 0) return;
    {
        char ks[40] = "", st[40] = ""; for (char *l = strtok(b, "\n"); l; l = strtok(NULL, "\n")) { if (!strncmp(l, "key_mgmt=", 9)) snprintf(ks, sizeof ks, "%s", l + 9); else if (!strncmp(l, "wpa_state=", 10)) snprintf(st, sizeof st, "%s", l + 10); }
        if (!st[0] || (!strcmp(st, "COMPLETED") && !ks[0])) return;
        activa = !strcmp(st, "COMPLETED") && !strcmp(ks, "NONE");
    }
    if (!activa) purgar_abiertos(-1);
}
void wifi_cerrar(void) { if (hubo_abierta) purgar_abiertos(-1); }
Pantalla P_wifi = { w_dibujar, w_tocar, w_arr, w_reloj, w_entrar, NULL };
