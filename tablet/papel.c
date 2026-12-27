/* Tono papel hecho por el chip de pantalla (tabla gamma, sin costo de CPU).
   papel [R G B]  (blanco de cada canal, 0-1023; por defecto 1023 955 830) | papel normal */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
struct lut { int id; unsigned v[512]; };
#define SET_GAMMALUT _IOW('x', 23, struct lut) /* verificado en el kernel de la tablet: 0x48047817 */
int main(int n, char **a) {
  int t[3] = {1023, 955, 830}, i, f;
  struct lut l = {0};
  if (n > 1 && !strcmp(a[1], "normal")) t[1] = t[2] = 1023;
  if (n == 4) for (i = 0; i < 3; i++) { t[i] = atoi(a[i + 1]); if (t[i] < 200 || t[i] > 1023) return 2; }
  for (i = 0; i < 512; i++)
    l.v[i] = (unsigned)(t[0] * i / 511) << 20 | (unsigned)(t[1] * i / 511) << 10 | (unsigned)(t[2] * i / 511);
  f = open("/dev/mtk_disp_mgr", O_RDWR);
  if (f < 0) { perror("mtk_disp_mgr"); return 1; }
  if (ioctl(f, SET_GAMMALUT, &l)) { perror("gamma"); return 1; }
  return 0;
}
