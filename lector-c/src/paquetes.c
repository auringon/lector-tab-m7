/* Actualizaciones de apk. El script publica el estado por reemplazo atómico. */
#include "ui.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define DIRECTORIO RUTA_CONTROL("paquetes")
#define ESTADO_Y 280
#define LISTA_Y 368
#define FILA 28

static pid_t hijo;
static unsigned secuencia;
static char id[64], fase[16], resumen[256];
static FILE *resultado;
static long cuerpo;
static Despl lista;

static int linea(FILE *f, char *s, size_t n) {
    if (!fgets(s, n, f)) return 0;
    char *fin = strchr(s, '\n');
    if (!fin) return 0;
    *fin = 0;
    return 1;
}

static int leer_estado(void) {
    struct stat st;
    int dir = open(DIRECTORIO, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (dir < 0) return 0;
    int fd = -1;
    if (!fstat(dir, &st) && st.st_uid == geteuid() && (st.st_mode & 0777) == 0700)
        fd = openat(dir, "estado", O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    close(dir);
    if (fd < 0) return 0;
    FILE *f = NULL;
    if (!fstat(fd, &st) && st.st_uid == geteuid() && S_ISREG(st.st_mode)) f = fdopen(fd, "r");
    if (!f) { close(fd); return 0; }

    char trabajo[64], campo[128], nueva[sizeof fase], mensaje[sizeof resumen];
    if (!linea(f, trabajo, sizeof trabajo) || strcmp(trabajo, id) ||
        !linea(f, campo, sizeof campo) || !linea(f, nueva, sizeof nueva) ||
        !linea(f, campo, sizeof campo) || !linea(f, campo, sizeof campo) ||
        !linea(f, mensaje, sizeof mensaje)) {
        fclose(f); return 0;
    }
    if (resultado) fclose(resultado);
    resultado = f;
    cuerpo = ftell(f);
    snprintf(fase, sizeof fase, "%s", nueva);
    snprintf(resumen, sizeof resumen, "%s", mensaje);
    return 1;
}

void paquetes_tick(void) {
    if (!hijo) return;
    pid_t fin = waitpid(hijo, NULL, WNOHANG);
    if (fin < 0 && errno == EINTR) return;
    int tiene_estado = leer_estado();
    if (fin != 0) {
        hijo = 0;
        if (!tiene_estado || !strcmp(fase, "activo")) {
            snprintf(fase, sizeof fase, "error");
            snprintf(resumen, sizeof resumen, "La operación terminó sin resultado. Puede haber otro trabajo en curso.");
        }
    }
    if (actual == &P_paquetes) redibujar();
}

static void iniciar(const char *orden, const char *anterior) {
    char confirmado[sizeof id];
    snprintf(confirmado, sizeof confirmado, "%s", anterior);
    snprintf(id, sizeof id, "%lld-%ld-%u", (long long)time(NULL), (long)getpid(), ++secuencia);
    pid_t p = fork();
    if (p < 0) { ui_mensaje("No se pudo iniciar la operación"); return; }
    if (p == 0) {
        setenv("PAQUETES_DIR", DIRECTORIO, 1);
        execl("/bin/sh", "sh", "/root/paquetes.sh", orden, id, "", confirmado, (char *)NULL);
        _exit(127);
    }
    hijo = p;
    if (resultado) fclose(resultado);
    resultado = NULL;
    lista.off = 0;
    snprintf(fase, sizeof fase, "activo");
    snprintf(resumen, sizeof resumen, "Preparando…");
    redibujar();
}

static void aplicar(void) { iniciar("hacer-upgrade", id); }

static void p_dibujar(void) {
    ui_fondo();
    ui_titulo("Paquetes");
    if (!hijo) {
        boton(24, 120, 552, 56, "Actualizar lista", B_SEC, 0, 0);
        boton(24, 188, 552, 56, "Actualizar todo", B_SEC, 0, 0);
    }
    g_parrafo(g_inter(17, 0), 24, ESTADO_Y, 552, 26, 0, resumen, T->tx, 3);
    int plan = !hijo && !strcmp(fase, "plan");
    if (plan) boton(24, NAV_Y - 68, 552, 56, "Aplicar actualización", B_PRIM, 0, 0);
    lista.visible = NAV_Y - LISTA_Y - (plan ? 76 : 0);
    if (resultado && cuerpo >= 0 && !fseek(resultado, cuerpo, SEEK_SET)) {
        char texto[1024];
        Fuente *f = g_inter(15, 0);
        int alto = 0;
        while (fgets(texto, sizeof texto, resultado)) {
            texto[strcspn(texto, "\r\n")] = 0;
            int filas = g_lineas(f, 536, texto, 8);
            if (filas < 1) filas = 1;
            int y = alto - lista.off;
            if (y >= 0 && y + filas * FILA <= lista.visible)
                g_parrafo(f, 24, LISTA_Y + y, 536, FILA, 0, texto, T->tx2, filas);
            alto += filas * FILA;
        }
        lista.contenido = alto;
        barra_despl(&lista, LISTA_Y, lista.visible);
    } else lista.contenido = 0;
    nav_dibujar(4);
}

static void p_tocar(int x, int y) {
    if (nav_tocar(x, y) || hijo || x < 24 || x >= 576) return;
    if (y >= 120 && y < 176) iniciar("indices", "");
    else if (y >= 188 && y < 244) iniciar("plan-upgrade", "");
    else if (!strcmp(fase, "plan") && y >= NAV_Y - 68 && y < NAV_Y - 12)
        ui_confirmar("¿Aplicar los cambios del plan?", "Actualizar", aplicar);
}

static void p_arrastrar(int x, int y, int dx, int dy, int paso) {
    (void)x; (void)y; (void)dx;
    despl_arrastrar(&lista, dy, paso);
}

Pantalla P_paquetes = { p_dibujar, p_tocar, p_arrastrar, NULL, NULL, NULL };
