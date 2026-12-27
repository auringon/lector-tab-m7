#!/bin/sh
# Libro elegido en Archivos: lo deja anotado para KOReader y cierra Archivos
printf %s "$1" > /tmp/abrir; kill $(pidof pcmanfm)
