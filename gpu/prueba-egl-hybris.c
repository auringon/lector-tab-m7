#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <stdio.h>
int main(){
 EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY); EGLint M,m;
 if(!eglInitialize(d,&M,&m)){printf("eglInitialize fallo 0x%x\n",eglGetError());return 1;}
 printf("EGL %d.%d vendor=%s\n",M,m,eglQueryString(d,EGL_VENDOR));
 EGLint ca[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE};
 EGLConfig c;EGLint n=0;
 if(!eglChooseConfig(d,ca,&c,1,&n)||!n){printf("sin config 0x%x\n",eglGetError());return 2;}
 EGLint pa[]={EGL_WIDTH,64,EGL_HEIGHT,64,EGL_NONE};EGLSurface s=eglCreatePbufferSurface(d,c,pa);
 EGLint xa[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};EGLContext x=eglCreateContext(d,c,EGL_NO_CONTEXT,xa);
 if(!eglMakeCurrent(d,s,s,x)){printf("ctx fallo 0x%x\n",eglGetError());return 3;}
 printf("GL_RENDERER=%s\nGL_VERSION=%s\n",glGetString(GL_RENDERER),glGetString(GL_VERSION));
 glClearColor(1,.5f,0,1);glClear(GL_COLOR_BUFFER_BIT);unsigned char p[4];glReadPixels(0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,p);
 printf("pixel=%d,%d,%d,%d\n",p[0],p[1],p[2],p[3]);return 0;}
