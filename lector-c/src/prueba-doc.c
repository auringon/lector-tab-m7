/* Prueba sin pantalla: abre un libro, maqueta, dibuja paginas y muestra tiempos y memoria. */
#include "doc.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static double t(void){struct timespec s;clock_gettime(CLOCK_MONOTONIC,&s);return s.tv_sec+s.tv_nsec/1e9;}
int main(int c,char**v){
  int AW=560,AH=900; double t0=t();
  Doc*d=doc_abrir(v[1],AW,AH,0,c>2?atoi(c>2?v[2]:"20"):20); if(!d){puts("no abre");return 1;}
  printf("abrir+maquetar: %.2fs paginas=%d reflujo=%d titulo='%s' rss=%ldKB\n",t()-t0,doc_paginas(d),doc_reflujo(d),doc_titulo(d),doc_rss_kb());
  uint8_t*b=malloc(AW*AH); int w,h; int n=doc_paginas(d)/2;
  for(int i=0;i<5;i++){t0=t();doc_dibujar(d,n+i,b,AW,&w,&h);printf("pagina %d: %.3fs %dx%d rss=%ldKB\n",n+i,t()-t0,w,h,doc_rss_kb());}
  FILE*f=fopen("/tmp/p.pgm","wb");fprintf(f,"P5 %d %d 255\n",AW,h);for(int y=0;y<h;y++)fwrite(b+y*AW,1,AW,f);fclose(f);
  Indice*l;int ni=doc_indice(d,&l);printf("indice: %d entradas; primera='%s' pag %d\n",ni,ni?l[0].titulo:"",ni?l[0].pagina:0);
  intptr_t m=doc_marca(d,n);doc_maquetar(d,26);printf("marca %ld -> tras 26px pagina %d (de %d), %ldKB\n",(long)m,doc_desde_marca(d,m),doc_paginas(d),doc_rss_kb());
  return 0;}
