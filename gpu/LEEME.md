# Prueba de la GPU Mali-400 (driver de Android)

La GPU funciona desde el espacio de usuario de Android (kernel 4.9 + Mali utgard r9p0), pero no desde Alpine/Xorg.
La limpieza de `/system` borra `libion.so` y `libhidlmemory.so`, que `libGLES_mali.so` necesita. `ion.c` y `hm.c` son reemplazos mínimos.

Compilar con el NDK (armv7a-linux-androideabi21-clang):
    clang -shared -fPIC ion.c -o libion.so -Wl,-soname,libion.so
    clang -shared -fPIC hm.c -o libhidlmemory.so -Wl,-soname,libhidlmemory.so
    clang prueba-egl.c -o prueba-egl -ldl
En la tableta: `LD_LIBRARY_PATH=<carpeta de las .so> ./prueba-egl` -> GL_RENDERER=Mali-400 MP (dibuja fuera de pantalla).
