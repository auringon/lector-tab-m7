#include <dlfcn.h>
#include <stdio.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#define L(n) n##_t n=(n##_t)dlsym(h,#n); if(!n){printf("sin %s\n",#n);return 8;}
typedef EGLDisplay(*eglGetDisplay_t)(EGLNativeDisplayType);typedef EGLBoolean(*eglInitialize_t)(EGLDisplay,EGLint*,EGLint*);
typedef const char*(*eglQueryString_t)(EGLDisplay,EGLint);typedef EGLBoolean(*eglChooseConfig_t)(EGLDisplay,const EGLint*,EGLConfig*,EGLint,EGLint*);
typedef EGLint(*eglGetError_t)(void);typedef EGLSurface(*eglCreatePbufferSurface_t)(EGLDisplay,EGLConfig,const EGLint*);
typedef EGLContext(*eglCreateContext_t)(EGLDisplay,EGLConfig,EGLContext,const EGLint*);typedef EGLBoolean(*eglMakeCurrent_t)(EGLDisplay,EGLSurface,EGLSurface,EGLContext);
typedef const GLubyte*(*glGetString_t)(GLenum);typedef void(*glClearColor_t)(float,float,float,float);typedef void(*glClear_t)(GLbitfield);
typedef void(*glReadPixels_t)(GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,void*);
int main(){void*h=dlopen("/vendor/lib/egl/libGLES_mali.so",RTLD_NOW|RTLD_GLOBAL);if(!h){printf("%s\n",dlerror());return 9;}
L(eglGetDisplay)L(eglInitialize)L(eglQueryString)L(eglChooseConfig)L(eglGetError)L(eglCreatePbufferSurface)L(eglCreateContext)L(eglMakeCurrent)L(glGetString)L(glClearColor)L(glClear)L(glReadPixels)
 EGLDisplay d=eglGetDisplay(EGL_DEFAULT_DISPLAY);EGLint M,m;
 if(!eglInitialize(d,&M,&m)){printf("init fallo 0x%x\n",eglGetError());return 1;}
 printf("EGL %d.%d vendor=%s\n",M,m,eglQueryString(d,EGL_VENDOR));
 EGLint ca[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE};
 EGLConfig c;EGLint n=0;if(!eglChooseConfig(d,ca,&c,1,&n)||!n){printf("sin config 0x%x\n",eglGetError());return 2;}
 EGLint pa[]={EGL_WIDTH,64,EGL_HEIGHT,64,EGL_NONE};EGLSurface s=eglCreatePbufferSurface(d,c,pa);
 EGLint xa[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};EGLContext x=eglCreateContext(d,c,EGL_NO_CONTEXT,xa);
 if(!eglMakeCurrent(d,s,s,x)){printf("ctx fallo 0x%x\n",eglGetError());return 3;}
 printf("GL_RENDERER=%s\nGL_VERSION=%s\n",glGetString(GL_RENDERER),glGetString(GL_VERSION));
 glClearColor(1,.5f,0,1);glClear(GL_COLOR_BUFFER_BIT);unsigned char p[4];glReadPixels(0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,p);printf("pixel=%d,%d,%d,%d\n",p[0],p[1],p[2],p[3]);return 0;}
