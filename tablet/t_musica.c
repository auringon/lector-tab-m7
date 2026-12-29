/* Sonido y musica: reemplaza a sonido.sh, musica.sh y musica-mpv.lua (el demonio controla mpv por su socket JSON). */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <sound/asound.h>
#include <unistd.h>
#include "tableta.h"

#define SOCK "/run/tableta/musica.sock"
#define PIDMPV "/run/tableta/musica.pid"
#define PIDDEM "/run/tableta/musica-demonio.pid"
#define FLAG "/run/tableta/sonando"
#define SUENO "/run/tableta/musica-sueno"
#define EST_DEF "/root/.musica-estado"
#define POS_DEF "/root/.config/koreader/musica-posiciones.tsv"
/* se pueden cambiar por entorno solo para pruebas */
static const char *EST = EST_DEF, *POS = POS_DEF;

/* ---------- mezclador ALSA (lo que hacia amixer cset name=... valor) ---------- */
static int ctl_fd = -1;
static void ctl(const char *nombre, unsigned item) {
  if (ctl_fd < 0 && (ctl_fd = open("/dev/snd/controlC0", O_RDWR | O_CLOEXEC)) < 0) return;
  struct snd_ctl_elem_value v;
  memset(&v, 0, sizeof v);
  v.id.iface = SNDRV_CTL_ELEM_IFACE_MIXER;
  strncpy((char *)v.id.name, nombre, sizeof v.id.name - 1);
  v.value.enumerated.item[0] = item;
  ioctl(ctl_fd, SNDRV_CTL_IOCTL_ELEM_WRITE, &v);
}

/* Orden anti-"golpe": al encender primero ganancia y DAC, el ampli externo al final; al apagar, al reves. */
void sonido(int on) {
  if (on) {
    char h[16] = "";
    FILE *f = fopen("/sys/class/switch/h2w/state", "r");
    if (f) { if (!fgets(h, sizeof h, f)) h[0] = 0; fclose(f); }
    /* ruta "receiver_output": el altavoz de la M7 suena por el ampli EXTERNO */
    ctl("Speaker_Amp_Switch", 0);
    ctl("Headset_PGAL_GAIN", 6); ctl("Headset_PGAR_GAIN", 6);
    ctl("Audio_Amp_L_Switch", 1); ctl("Audio_Amp_R_Switch", 1);
    if (atoi(h) != 0) ctl("Ext_Speaker_Amp_Switch", 0);
    else { dormir_ms(50); ctl("Ext_Speaker_Amp_Switch", 1); }
  } else {
    ctl("Ext_Speaker_Amp_Switch", 0); ctl("Speaker_Amp_Switch", 0);
    ctl("Audio_Amp_L_Switch", 0); ctl("Audio_Amp_R_Switch", 0);
  }
  if (ctl_fd >= 0) { close(ctl_fd); ctl_fd = -1; }
}

int cmd_sonido(int argc, char **argv) {
  if (argc < 2 || (strcmp(argv[1], "on") && strcmp(argv[1], "off"))) { fprintf(stderr, "uso: tableta sonido on|off\n"); return 2; }
  sonido(!strcmp(argv[1], "on"));
  return 0;
}

/* ---------- musica.sh start|stop ---------- */
static int pid_vivo(const char *archivo) {
  FILE *f = fopen(archivo, "r");
  int p = 0;
  if (f) { if (fscanf(f, "%d", &p) != 1) p = 0; fclose(f); }
  return p > 1 && kill(p, 0) == 0 ? p : 0;
}
static void anotar_pid(const char *archivo, int p) {
  FILE *f = fopen(archivo, "w");
  if (f) { fprintf(f, "%d\n", p); fclose(f); }
}

int cmd_musica(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "uso: tableta musica start|stop\n"); return 2; }
  unsetenv("LC_ALL"); unsetenv("LD_LIBRARY_PATH"); unsetenv("LD_PRELOAD");
  if (!strcmp(argv[1], "start")) {
    if (dir_control(CONTROL)) { perror("/run/tableta"); return 1; }
    int mpv = pid_vivo(PIDMPV);
    if (!mpv) {
      unlink(FLAG); /* la marca de reproduccion anterior no pertenece al mpv nuevo */
      unlink(SOCK);
      /* Formato de salida FIJO (48k estereo s16) y gapless: mpv no reabre ni resetea el AFE entre temas de distinta
         frecuencia (antes cada cambio dejaba un hueco de 30-70 ms = "golpecito"). nice -5: el hilo de audio compite
         con el navegador/KOReader; el buffer del driver MT6580 esta topado en 4096 frames (85 ms). */
      pid_t p = fork();
      if (p == 0) {
        setsid();
        setpriority(PRIO_PROCESS, 0, -5);
        int fd = open("/run/tableta/musica.err", O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); }
        execlp("mpv", "mpv", "--no-video", "--no-terminal", "--idle=yes", "--really-quiet", "--ao=alsa",
               "--audio-device=alsa/hw:0,0", "--audio-format=s16", "--audio-samplerate=48000", "--audio-channels=stereo",
               "--gapless-audio=yes", "--audio-buffer=0.5", "--alsa-buffer-time=170000", "--alsa-periods=4", "--volume=50",
               "--input-ipc-server=" SOCK, (char *)NULL);
        _exit(127);
      }
      anotar_pid(PIDMPV, p);
    }
    if (!pid_vivo(PIDDEM)) {
      pid_t d = fork();
      if (d == 0) {
        setsid();
        int fd = open("/run/tableta/musica-demonio.err", O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); }
        execl("/root/tableta", "tableta", "musica-demonio", (char *)NULL);
        _exit(127);
      }
      anotar_pid(PIDDEM, d);
    }
    return 0;
  }
  if (!strcmp(argv[1], "stop")) {
    int m = pid_vivo(PIDMPV), d = pid_vivo(PIDDEM);
    if (m) kill(m, SIGTERM);
    if (d) { for (int i = 0; i < 20 && kill(d, 0) == 0; i++) dormir_ms(50); if (kill(d, 0) == 0) kill(d, SIGTERM); } /* guarda posicion al ver cerrarse a mpv */
    unlink(PIDMPV); unlink(PIDDEM); unlink(SOCK); unlink(FLAG);
    sonido(0);
    return 0;
  }
  fprintf(stderr, "uso: tableta musica start|stop\n");
  return 2;
}

/* ---------- JSON minimo (lineas del socket de mpv) ---------- */
/* copia el valor crudo de "clave": cadena sin comillas ni escapes, o el token (true, 12.5, null...). 0 si no esta */
static int jval(const char *l, const char *clave, char *out, size_t n) {
  char k[64];
  snprintf(k, sizeof k, "\"%s\":", clave);
  const char *p = strstr(l, k);
  if (!p) return 0;
  p += strlen(k);
  size_t i = 0;
  if (*p == '"') {
    for (p++; *p && *p != '"' && i + 1 < n; p++) {
      if (*p == '\\' && p[1]) {
        p++;
        if (*p == 'n') out[i++] = '\n'; else if (*p == 't') out[i++] = '\t';
        else if (*p == 'u') { for (int j = 0; j < 4 && p[1]; j++) p++; out[i++] = '?'; } else out[i++] = *p;
      } else out[i++] = *p;
    }
  } else
    for (; *p && *p != ',' && *p != '}' && i + 1 < n; p++) out[i++] = *p;
  out[i] = 0;
  return 1;
}

/* ---------- demonio: posiciones y estado, como musica-mpv.lua ---------- */
#define RETROCESO 3
#define MINIMO 5
#define FINAL 10

static int s = -1;                         /* socket a mpv */
static int suena, azar_c = '0', saltar_activo;
static double saltar_s;
static char destino[1024], actual[1024], escrito[1300], ruta_ult[1100], rep[8] = "no";
static double ultimo, dur;
static int idle_pendiente;                  /* 1 = esperando 2 s de quietud */
static long long t_idle, t_est, t_pos, t_sueno;

static void programar_sueno(const char *minutos) {
  if (!strcmp(minutos, "0")) {
    t_sueno = 0;
    unlink(SUENO);
    return;
  }
  if (strcmp(minutos, "15") && strcmp(minutos, "30") && strcmp(minutos, "45")) return;

  long long plazo = uptime_ms() + atoll(minutos) * 60000;
  FILE *f = fopen(SUENO ".n", "w");
  if (!f) return;
  int escrito_ok = fprintf(f, "%s %lld\n", minutos, plazo) > 0;
  if (fclose(f) == 0 && escrito_ok && rename(SUENO ".n", SUENO) == 0)
    t_sueno = plazo;
  else
    unlink(SUENO ".n");
}

static void mandar(const char *json) {
  size_t n = strlen(json);
  char *b = malloc(n + 2);
  if (!b) return;
  memcpy(b, json, n); b[n] = '\n';
  if (write(s, b, n + 1) < 0) ;
  free(b);
}
static void mandar_f(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#include <stdarg.h>
static void mandar_f(const char *fmt, ...) {
  char b[2048]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a); mandar(b);
}

/* posiciones por archivo (ruta \t tamano \t mtime \t segundos \t duracion). Se relee del disco antes de cada cambio. */
static char *leer_todo(const char *ruta, size_t *n) {
  FILE *f = fopen(ruta, "r");
  char *b = NULL;
  *n = 0;
  if (!f) return NULL;
  fseek(f, 0, SEEK_END); long t = ftell(f); fseek(f, 0, SEEK_SET);
  if (t > 0 && (b = malloc(t + 1))) { *n = fread(b, 1, t, f); b[*n] = 0; }
  fclose(f);
  return b;
}

static void poner_pos(const char *ruta, double seg, double d, int borrar) {
  if (!ruta[0]) return;
  struct stat st;
  char linea[1400] = "";
  if (!borrar) {
    if (stat(ruta, &st) < 0) return;
    snprintf(linea, sizeof linea, "%s\t%lld\t%lld\t%.1f\t%.1f\n", ruta, (long long)st.st_size, (long long)st.st_mtime, seg, d);
  }
  size_t n;
  char *b = leer_todo(POS, &n);
  char tmp[600];
  snprintf(tmp, sizeof tmp, "%s.n", POS);
  FILE *o = fopen(tmp, "w");
  if (!o) { free(b); return; }
  size_t lr = strlen(ruta);
  int hubo = 0;
  for (char *p = b; p && *p;) {
    char *e = strchr(p, '\n');
    size_t len = e ? (size_t)(e - p) + 1 : strlen(p);
    if (len > lr && !strncmp(p, ruta, lr) && p[lr] == '\t') hubo = 1;
    else fwrite(p, 1, len, o);
    p += len;
  }
  if (borrar && !hubo) { fclose(o); unlink(tmp); free(b); return; }
  if (!borrar) fputs(linea, o);
  fclose(o);
  rename(tmp, POS);
  free(b);
}

/* segundos guardados que siguen valiendo (mismo tamano y mtime), o -1 */
static double pos_guardada(const char *ruta) {
  size_t n;
  char *b = leer_todo(POS, &n);
  struct stat st;
  double res = -1;
  size_t lr = strlen(ruta);
  if (!b || stat(ruta, &st) < 0) { free(b); return -1; }
  for (char *p = b; *p;) {
    char *e = strchr(p, '\n');
    if (!strncmp(p, ruta, lr) && p[lr] == '\t') {
      long long tam, mt; double sg;
      if (sscanf(p + lr + 1, "%lld\t%lld\t%lf", &tam, &mt, &sg) == 3 && tam == st.st_size && mt == st.st_mtime) res = sg;
      break;
    }
    if (!e) break;
    p = e + 1;
  }
  free(b);
  return res;
}

/* guarda la posicion del tema actual; cerca del final o sin avanzar, no vale la pena */
static void guardar_pos(int forzar) {
  if (!actual[0]) return;
  if (ultimo < MINIMO || (dur > 0 && dur - ultimo < FINAL)) {
    if (forzar) poner_pos(actual, 0, 0, 1);
    return;
  }
  char clave[1200];
  snprintf(clave, sizeof clave, "%s|%d", actual, (int)ultimo);
  if (!strcmp(clave, escrito)) return;
  snprintf(escrito, sizeof escrito, "%s", clave);
  poner_pos(actual, ultimo, dur, 0);
}

static void guardar_estado(void) {
  if (!ruta_ult[0]) return;
  char tmp[600];
  snprintf(tmp, sizeof tmp, "%s.n", EST);
  FILE *f = fopen(tmp, "w");
  if (!f) return;
  fprintf(f, "%s\n%d\n%s\n%c\n", ruta_ult, (int)ultimo, rep, azar_c);
  fclose(f);
  rename(tmp, EST);
}

static void poner_sonido(int si) {
  if (si == suena) return;
  suena = si;
  if (si) close(open(FLAG, O_CREAT | O_WRONLY, 0600)); else unlink(FLAG);
  sonido(si);
}

static int es_no(const char *v) { return !strcmp(v, "no") || !strcmp(v, "false") || !strcmp(v, "0"); }
static char lf[32] = "no", lp[32] = "no";
static void recalcular_rep(void) { snprintf(rep, sizeof rep, "%s", !es_no(lf) ? "uno" : !es_no(lp) ? "todo" : "no"); }

static void al_cambiar(const char *nombre, const char *dato, int hay) {
  if (!strcmp(nombre, "core-idle")) {
    idle_pendiente = 0;
    if (hay && !strcmp(dato, "false")) { poner_sonido(1); return; }
    idle_pendiente = 1; t_idle = uptime_ms() + 2000; /* entre un tema y otro tambien queda quieto un instante */
  } else if (!strcmp(nombre, "time-pos")) { if (hay) ultimo = atof(dato); }
  else if (!strcmp(nombre, "duration")) dur = hay ? atof(dato) : 0;
  else if (!strcmp(nombre, "pause")) { if (hay && !strcmp(dato, "true")) guardar_pos(0); }
  else if (!strcmp(nombre, "path")) { if (hay) snprintf(ruta_ult, sizeof ruta_ult, "%.1090s", dato); }
  else if (!strcmp(nombre, "loop-file")) { snprintf(lf, sizeof lf, "%.31s", hay ? dato : "no"); recalcular_rep(); }
  else if (!strcmp(nombre, "loop-playlist")) { snprintf(lp, sizeof lp, "%.31s", hay ? dato : "no"); recalcular_rep(); }
}

static void tocar(const char *n, const char *pos, const char *a) {
  azar_c = a && *a ? *a : '0';
  saltar_s = pos ? atof(pos) : 0; saltar_activo = 1;
  int idx = n ? atoi(n) : 0;
  destino[0] = 0;
  FILE *f = fopen("/run/tableta/musica.m3u", "r");
  if (f) {
    char l[1024];
    for (int i = 0; fgets(l, sizeof l, f); i++)
      if (i == idx) { l[strcspn(l, "\r\n")] = 0; snprintf(destino, sizeof destino, "%s", l); break; }
    fclose(f);
  }
  mandar("{\"command\":[\"loadlist\",\"/run/tableta/musica.m3u\",\"replace\"]}");
  mandar_f("{\"command\":[\"set_property\",\"playlist-pos\",%d]}", idx);
  mandar("{\"command\":[\"set_property\",\"pause\",false]}");
}

static void archivo_cargado(void) {
  snprintf(actual, sizeof actual, "%s", ruta_ult);
  ultimo = 0; escrito[0] = 0;
  /* saltar: -1 = retomar donde quedo; >1 = segundos; 0 = desde el inicio. Solo vale para el tema pedido. */
  if (saltar_activo && (!destino[0] || !strcmp(destino, actual))) {
    double sg = saltar_s;
    if (sg < 0) { double g = pos_guardada(actual); sg = (g < 0 ? 0 : g) - RETROCESO; }
    if (sg > 1) { mandar_f("{\"command\":[\"seek\",%.3f,\"absolute\"]}", sg); ultimo = sg; }
    if (saltar_s == 0) poner_pos(actual, 0, 0, 1); /* "desde el inicio" olvida lo guardado */
    saltar_activo = 0;
  }
  guardar_estado();
}

static void linea(char *l) {
  char ev[64], nombre[64], dato[1100], razon[32];
  if (!jval(l, "event", ev, sizeof ev)) return;
  if (!strcmp(ev, "property-change")) {
    if (jval(l, "name", nombre, sizeof nombre)) {
      int hay = jval(l, "data", dato, sizeof dato);
      if (hay && !strcmp(dato, "null")) hay = 0;
      al_cambiar(nombre, dato, hay);
    }
  } else if (!strcmp(ev, "end-file")) {
    if (jval(l, "reason", razon, sizeof razon) && !strcmp(razon, "eof")) poner_pos(actual, 0, 0, 1); else guardar_pos(0);
    actual[0] = 0; ultimo = 0; dur = 0; escrito[0] = 0;
  } else if (!strcmp(ev, "file-loaded")) archivo_cargado();
  else if (!strcmp(ev, "client-message")) {
    char *p = strstr(l, "\"args\":[");
    if (!p) return;
    char a[4][1100] = { "", "", "", "" };
    p += 8;
    for (int i = 0; i < 4 && *p == '"'; i++) {
      char *q = ++p; size_t k = 0;
      while (*q && *q != '"' && k + 1 < sizeof a[i]) { if (*q == '\\' && q[1]) q++; a[i][k++] = *q++; }
      a[i][k] = 0;
      p = *q ? q + 1 : q;
      if (*p == ',') p++;
    }
    if (!strcmp(a[0], "tocar")) tocar(a[1], a[2], a[3]);
    else if (!strcmp(a[0], "dormir")) programar_sueno(a[1]);
  }
}

static volatile sig_atomic_t terminar;
static void al_term(int x) { (void)x; terminar = 1; }

int cmd_musica_demonio(int argc, char **argv) {
  (void)argc; (void)argv;
  programar_sueno("0");
  if (getenv("MUSICA_POS")) POS = getenv("MUSICA_POS");
  if (getenv("MUSICA_EST")) EST = getenv("MUSICA_EST");
  const char *sock = getenv("MUSICA_SOCK") ? getenv("MUSICA_SOCK") : SOCK;
  struct sockaddr_un a = { AF_UNIX };
  strncpy(a.sun_path, sock, sizeof a.sun_path - 1);
  signal(SIGTERM, al_term); signal(SIGPIPE, SIG_IGN);
  setvbuf(stdout, NULL, _IOLBF, 0);
  for (int i = 0; i < 200 && !terminar; i++) { /* mpv tarda en crear el socket */
    s = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (s >= 0 && connect(s, (void *)&a, sizeof a) == 0) break;
    if (s >= 0) close(s);
    s = -1; dormir_ms(100);
  }
  if (s < 0) { fprintf(stderr, "no se pudo conectar a %s\n", sock); return 1; }
  mandar("{\"command\":[\"observe_property\",1,\"core-idle\"]}");
  mandar("{\"command\":[\"observe_property\",2,\"time-pos\"]}");
  mandar("{\"command\":[\"observe_property\",3,\"duration\"]}");
  mandar("{\"command\":[\"observe_property\",4,\"pause\"]}");
  mandar("{\"command\":[\"observe_property\",5,\"path\"]}");
  mandar("{\"command\":[\"observe_property\",6,\"loop-file\"]}");
  mandar("{\"command\":[\"observe_property\",7,\"loop-playlist\"]}");
  long long ahora = uptime_ms();
  t_est = ahora + 15000; t_pos = ahora + 5000;
  char *buf = malloc(1 << 16);
  size_t n = 0;
  if (!buf) return 1;
  while (!terminar) {
    ahora = uptime_ms();
    long long prox = t_est < t_pos ? t_est : t_pos;
    if (idle_pendiente && t_idle < prox) prox = t_idle;
    if (t_sueno && t_sueno < prox) prox = t_sueno;
    long long espera = prox - ahora;
    if (espera < 0) espera = 0;
    struct pollfd pf = { s, POLLIN, 0 };
    int r = poll(&pf, 1, (int)espera);
    if (r > 0) {
      ssize_t k = read(s, buf + n, (1 << 16) - n - 1);
      if (k <= 0) break; /* mpv se cerro */
      n += k;
      char *ini = buf, *nl;
      buf[n] = 0;
      while ((nl = memchr(ini, '\n', buf + n - ini))) { *nl = 0; linea(ini); ini = nl + 1; }
      n = buf + n - ini;
      memmove(buf, ini, n);
      if (n >= (1 << 16) - 1) n = 0;
    }
    ahora = uptime_ms();
    if (t_sueno && ahora >= t_sueno) {
      programar_sueno("0");
      mandar("{\"command\":[\"set_property\",\"pause\",true]}");
    }
    if (idle_pendiente && ahora >= t_idle) { idle_pendiente = 0; guardar_estado(); poner_sonido(0); }
    if (ahora >= t_est) { t_est = ahora + 15000; if (suena) guardar_estado(); }
    if (ahora >= t_pos) { t_pos = ahora + 5000; if (suena) guardar_pos(0); }
  }
  /* cierre (mpv termino o se pidio parar): como el evento "shutdown" del script Lua */
  programar_sueno("0");
  guardar_pos(0); guardar_estado(); poner_sonido(0);
  return 0;
}

/* tableta musica-ipc <json> : una orden a mpv por su socket (para pruebas y para el shell); imprime la respuesta */
int cmd_musica_ipc(int argc, char **argv) {
  if (argc < 2) return 2;
  const char *sock = getenv("MUSICA_SOCK") ? getenv("MUSICA_SOCK") : SOCK;
  struct sockaddr_un a = { AF_UNIX };
  strncpy(a.sun_path, sock, sizeof a.sun_path - 1);
  int fd = socket(AF_UNIX, SOCK_STREAM, 0);
  if (fd < 0 || connect(fd, (void *)&a, sizeof a) < 0) return 1;
  char b[4096];
  size_t n = strlen(argv[1]);
  if (write(fd, argv[1], n) < 0 || write(fd, "\n", 1) < 0) return 1;
  struct pollfd pf = { fd, POLLIN, 0 };
  if (poll(&pf, 1, 1000) > 0) {
    ssize_t k = read(fd, b, sizeof b - 1);
    if (k > 0) { b[k] = 0; char *e = strchr(b, '\n'); if (e) *e = 0; puts(b); }
  }
  close(fd);
  return 0;
}
