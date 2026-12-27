#!/usr/bin/python3
# Barra al pie de Internet y Archivos, igual a la del inicio: tablet.py PID CLASE
import os, subprocess, sys, tkinter as tk
FONDO, TXT, LINEA = '#ffffff', '#000000', '#777777'
ANCHO, ALTO, BARRA, LADO = 600, 1024, 89, 21
pid, clase = int(sys.argv[1]), sys.argv[2]

def matar():
    try: os.kill(pid, 15)
    except OSError: pass

def salir(destino):
    """El lector lo lee al cerrarse la ventana y va a esa pantalla."""
    with open('/tmp/ir', 'w') as f: f.write(destino)
    if clase == 'pcmanfm': return matar()
    subprocess.Popen(['xdotool', 'search', '--onlyvisible', '--class', clase, 'windowquit', '%@']); r.after(2500, matar)

BOTONES = [('\uED9F', 'Inicio', lambda: salir('homescreen')), ('\uF405', 'Biblioteca', lambda: salir('home')),
           ('\uE9D9', 'Historial', lambda: salir('history')), (None, 'Teclado', lambda: subprocess.Popen(['sh', '/root/teclado.sh']))]
n = (ANCHO - 2 * LADO) / len(BOTONES)

r = tk.Tk(className='tablet'); r.title('Barra'); r.overrideredirect(1); r.geometry(f'{ANCHO}x{BARRA}+0+{ALTO - BARRA}')
c = tk.Canvas(r, width=ANCHO, height=BARRA, bg=FONDO, highlightthickness=0, bd=0); c.pack()
c.create_line(LADO, 1, ANCHO - LADO, 1, fill=LINEA)
marca = c.create_rectangle(0, 0, 0, 0, fill=TXT, width=0, state='hidden')
for i, (icono, texto, _) in enumerate(BOTONES):
    x = LADO + n * (i + .5)
    if icono: c.create_text(x, 25, text=icono, font=('NotoSans Nerd Font', -22), fill=TXT)
    else: # la letra de iconos no trae un teclado parecido
        c.create_rectangle(x - 16, 17, x + 16, 37, width=2, outline=TXT)
        for y in (22, 27):
            for j in range(5): c.create_rectangle(x - 12 + j * 5.5, y, x - 10 + j * 5.5, y + 2, fill=TXT, width=0)
        c.create_rectangle(x - 7, 32, x + 7, 34, fill=TXT, width=0)
    c.create_text(x, 57, text=texto, font=('Inter 18pt', -10), fill=TXT)

apretado = None
def apretar(e):
    global apretado
    apretado = max(0, min(len(BOTONES) - 1, int((e.x - LADO) / n)))
    c.coords(marca, LADO + n * apretado, 0, LADO + n * (apretado + 1), 4); c.itemconfig(marca, state='normal')
def soltar(e):
    global apretado
    i, apretado = apretado, None; c.itemconfig(marca, state='hidden')
    if i is not None and LADO + n * i <= e.x < LADO + n * (i + 1) and e.y >= 0: BOTONES[i][2]()
c.bind('<ButtonPress-1>', apretar); c.bind('<ButtonRelease-1>', soltar)
r.mainloop()
