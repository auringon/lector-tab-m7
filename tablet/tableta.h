/* tableta: un solo binario estatico (musl) que reemplaza a los scripts sh de la tableta. */
#ifndef TABLETA_H
#define TABLETA_H
#include <stddef.h>

#define ALPINE "/data/linux/alpine"

int cmd_entrar(int argc, char **argv);   /* t_arranque.c */
int cmd_arranque(int argc, char **argv);
int x_iniciar(void);   /* t_sesion.c: Xorg+IceWM bajo demanda; 1 = lo arranco, 0 = ya estaba, -1 = fallo */
void x_parar(void);
int cmd_ventana(int argc, char **argv);  /* t_ventana.c */
int cmd_teclado(int argc, char **argv);
int cmd_abrir(int argc, char **argv);
int cmd_limpiar(int argc, char **argv);  /* cierre limpio: mata el chroot y desmonta Alpine */
int cmd_sesion(int argc, char **argv);   /* t_sesion.c */
int cmd_red(int argc, char **argv);      /* t_red.c */
int cmd_red_evento(int argc, char **argv);
int cmd_sonido(int argc, char **argv);   /* t_musica.c */
int cmd_musica(int argc, char **argv);
int cmd_musica_demonio(int argc, char **argv);
int cmd_musica_ipc(int argc, char **argv);
void sonido(int on);                      /* t_musica.c */

/* utilidades comunes (tableta.c) */
int escribir(const char *ruta, const char *texto);        /* sobrescribe; 0 si ok */
int es_montado(const char *punto);
void dormir_ms(long ms);
long uptime_ms(void);
void marca(const char *etiqueta);                       /* "T <ms> <etiqueta> ram=..." a la salida estandar */
int dir_control(const char *ruta);                      /* mkdir 0700 root + comprobacion */
#define CONTROL "/run/tableta"                         /* archivos de control entre procesos (tmpfs, root 0700) */
int lanzar(char *const argv[], int esperar);              /* fork+exec; devuelve estado o pid */
int pid_de(const char *nombre);                           /* como pidof */
int ejecutar_chroot(const char *raiz, const char *cmd);   /* chroot + sh -c; no vuelve si ok */
#endif
