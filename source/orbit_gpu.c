/* SPDX-License-Identifier: MIT */
#include "orbit_gpu.h"
#ifdef ORBIT_GPU
#include <switch.h>
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <stddef.h>

#define OG_GL(X) \
 X(PFNGLCREATESHADERPROC,glCreateShader) X(PFNGLSHADERSOURCEPROC,glShaderSource) X(PFNGLCOMPILESHADERPROC,glCompileShader) X(PFNGLGETSHADERIVPROC,glGetShaderiv) X(PFNGLDELETESHADERPROC,glDeleteShader) \
 X(PFNGLCREATEPROGRAMPROC,glCreateProgram) X(PFNGLATTACHSHADERPROC,glAttachShader) X(PFNGLLINKPROGRAMPROC,glLinkProgram) X(PFNGLGETPROGRAMIVPROC,glGetProgramiv) X(PFNGLDELETEPROGRAMPROC,glDeleteProgram) X(PFNGLUSEPROGRAMPROC,glUseProgram) \
 X(PFNGLGETATTRIBLOCATIONPROC,glGetAttribLocation) X(PFNGLGETUNIFORMLOCATIONPROC,glGetUniformLocation) X(PFNGLUNIFORM1IPROC,glUniform1i) X(PFNGLUNIFORM1FPROC,glUniform1f) X(PFNGLUNIFORM4FPROC,glUniform4f) \
 X(PFNGLGENBUFFERSPROC,glGenBuffers) X(PFNGLBINDBUFFERPROC,glBindBuffer) X(PFNGLBUFFERDATAPROC,glBufferData) X(PFNGLDELETEBUFFERSPROC,glDeleteBuffers) X(PFNGLVERTEXATTRIBPOINTERPROC,glVertexAttribPointer) X(PFNGLENABLEVERTEXATTRIBARRAYPROC,glEnableVertexAttribArray) \
 X(PFNGLGENTEXTURESPROC,glGenTextures) X(PFNGLBINDTEXTUREPROC,glBindTexture) X(PFNGLTEXIMAGE2DPROC,glTexImage2D) X(PFNGLTEXSUBIMAGE2DPROC,glTexSubImage2D) X(PFNGLTEXPARAMETERIPROC,glTexParameteri) X(PFNGLDELETETEXTURESPROC,glDeleteTextures) X(PFNGLACTIVETEXTUREPROC,glActiveTexture) \
 X(PFNGLGENFRAMEBUFFERSPROC,glGenFramebuffers) X(PFNGLBINDFRAMEBUFFERPROC,glBindFramebuffer) X(PFNGLFRAMEBUFFERTEXTURE2DPROC,glFramebufferTexture2D) X(PFNGLCHECKFRAMEBUFFERSTATUSPROC,glCheckFramebufferStatus) X(PFNGLDELETEFRAMEBUFFERSPROC,glDeleteFramebuffers) X(PFNGLREADPIXELSPROC,glReadPixels) \
 X(PFNGLVIEWPORTPROC,glViewport) X(PFNGLDRAWARRAYSPROC,glDrawArrays) X(PFNGLGETERRORPROC,glGetError)
#define DECL(t,n) static t p_##n;
OG_GL(DECL)
#undef DECL
static EGLDisplay display=EGL_NO_DISPLAY;
static EGLSurface surface=EGL_NO_SURFACE;
static EGLContext context=EGL_NO_CONTEXT;
static bool initialized,current,loaded;
static GLuint program,texture,buffer,qa_fbo,qa_texture;
static GLint loc_motion,loc_time,loc_on,loc_focus,loc_radius,loc_scene,loc_launch,loc_theme;
static float launch_rect[4];
void orbit_gpu_launch(float x,float y,float w,float h){launch_rect[0]=x;launch_rect[1]=y;launch_rect[2]=w;launch_rect[3]=h;}
static int scene_kind,tab_kind;
void orbit_gpu_theme(int tab){tab_kind=tab;}
void orbit_gpu_scene(int kind){scene_kind=kind;}
static float focus_rect[4],focus_radius;
void orbit_gpu_focus(float x,float y,float w,float h,float radius){focus_rect[0]=x;focus_rect[1]=y;focus_rect[2]=w;focus_rect[3]=h;focus_radius=radius;}
static const char vertex[]="attribute vec2 pos,uv;varying vec2 v;void main(){v=uv;gl_Position=vec4(pos,0.,1.);}";
/* Keep the raster UI exactly where it is. Animate subtle blue light only in
 * dark background pixels and gloss in the existing logo bounds; no extra art. */
static const char fragment[]=
 "precision highp float;varying vec2 v;uniform sampler2D frame;uniform float motion,tm,enabled,radius,scene,theme;uniform vec4 focus,launch;"
 "void main(){vec3 c=texture2D(frame,v).rgb;"
 "if(v.x>.071&&v.y>.15&&v.y<.89&&scene<1.5)c*=1.-.10*(1.-motion)*smoothstep(.15,.17,v.y)*(1.-smoothstep(.87,.89,v.y));"
 "float dark=1.-smoothstep(.10,.29,max(c.r,max(c.g,c.b)));"
 "float wave=.5+.5*sin(v.x*12.+v.y*5.-tm*.35);"
 /* Aurora ribbons restricted to exposed dark negative space. No extra texture or pass. */
 "if(enabled>.5){float space=dark*smoothstep(.071,.13,v.x)*(1.-smoothstep(.85,.96,v.y));"
 "float drift=tm*.23;float a=v.y-.19-.075*sin(v.x*7.1-drift)-.035*sin(v.x*14.+drift);"
 "float b=v.y-.70-.09*sin(v.x*5.4+drift*.68);"
 "float ribbon=exp(-abs(a)*24.)*.57+exp(-abs(a-.033)*39.)*.30+exp(-abs(b)*20.)*.32;"
 "vec3 tint=theme<.5?vec3(.014,.057,.091):theme<1.5?vec3(.009,.068,.086):theme<2.5?vec3(.015,.043,.074):theme<3.5?vec3(.022,.048,.077):theme<4.5?vec3(.038,.031,.087):theme<6.5?vec3(.032,.026,.097):vec3(.012,.065,.092);"
 "c+=space*ribbon*(.65+.35*wave)*tint*2.35;"
 "if(theme>5.5&&theme<6.5){vec2 p=(v-vec2(.82,.22))*vec2(1.7778,1.);float r=length(p);"
 "float orbit=exp(-abs(r-.085)*92.)*(.44+.56*sin(p.x*19.+p.y*21.-drift));c+=space*orbit*vec3(.075,.055,.18);}}"
 "vec2 xy=v*vec2(1280.,720.);vec2 d=abs(xy-vec2(45.,48.))-vec2(25.,25.);"
 "float mask=1.-smoothstep(-2.,1.,length(max(d,0.))+min(max(d.x,d.y),0.));"
 "float z2=(xy.x+xy.y-40.-mod(tm*32.,135.))*.10;float glint=exp(-z2*z2);"
 "c+=enabled*mask*glint*vec3(.035,.06,.085);"
 "if(enabled>.5&&focus.z>1.){vec2 local=xy-focus.xy-focus.zw*.5;"
 "vec2 edge=abs(local)-focus.zw*.5+radius;"
 "float dist=length(max(edge,0.))+min(max(edge.x,edge.y),0.)-radius;"
 "float trail=.25+.75*pow(max(0.,cos((local.x+local.y)*.019-tm*1.8)),4.);"
 "float halo=exp(-abs(dist)*.45)*(1.-smoothstep(4.,8.,abs(dist)));"
 "c+=halo*trail*vec3(.035,.10,.15);}"
 "if(enabled>.5&&scene>1.5&&launch.z>0.){vec2 a=abs(xy-launch.xy-launch.zw*.5)-launch.zw*.5+14.;float d=length(max(a,0.))+min(max(a.x,a.y),0.)-14.;"
 "float ring=exp(-abs(d-4.)/(scene<2.5?4.:7.))*(1.-smoothstep(8.,18.,d))*smoothstep(-2.,1.,d);"
 "vec2 p=(xy-launch.xy-launch.zw*.5)/vec2(1.,scene<2.5?.55:.83);float angle=atan(p.y,p.x);"
 "float r=length(p);float base=length(launch.zw*.5);float arc=exp(-abs(r-base)*.16)*(.30+.70*pow(max(0.,cos(angle-tm*1.3)),5.));"
 "float halo=arc*dark;vec3 color=scene<2.5?vec3(.065,.19,.27):vec3(.029,.17,.22);"
 "c+=ring*color+halo*color;} "
 "gl_FragColor=vec4(clamp(c,0.,1.),1.);}";
static GLuint compile(GLenum type,const char *src){
 GLuint shader=p_glCreateShader(type);if(!shader)return 0;
 p_glShaderSource(shader,1,&src,NULL);p_glCompileShader(shader);GLint ok=0;p_glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
 if(!ok){p_glDeleteShader(shader);return 0;}return shader;
}
void orbit_gpu_close(void){
 if(loaded){if(qa_fbo)p_glDeleteFramebuffers(1,&qa_fbo);if(qa_texture)p_glDeleteTextures(1,&qa_texture);qa_fbo=qa_texture=0;if(texture)p_glDeleteTextures(1,&texture);if(buffer)p_glDeleteBuffers(1,&buffer);if(program)p_glDeleteProgram(program);}
 if(current)eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
 if(context!=EGL_NO_CONTEXT)eglDestroyContext(display,context);
 if(surface!=EGL_NO_SURFACE)eglDestroySurface(display,surface);
 if(initialized)eglTerminate(display);
 display=EGL_NO_DISPLAY;surface=EGL_NO_SURFACE;context=EGL_NO_CONTEXT;
 initialized=current=loaded=false;program=texture=buffer=0;
}
bool orbit_gpu_init(void){
 EGLint count=0;EGLConfig cfg;GLuint vs=0,fs=0;
 const EGLint attr[]={EGL_SURFACE_TYPE,EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE};
 const EGLint ctx[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
 display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
 if(display==EGL_NO_DISPLAY||!eglInitialize(display,NULL,NULL))goto fail;initialized=true;
 if(!eglBindAPI(EGL_OPENGL_ES_API)||!eglChooseConfig(display,attr,&cfg,1,&count)||!count)goto fail;
 surface=eglCreateWindowSurface(display,cfg,(EGLNativeWindowType)nwindowGetDefault(),NULL);
 if(surface==EGL_NO_SURFACE)goto fail;
 context=eglCreateContext(display,cfg,EGL_NO_CONTEXT,ctx);
 if(context==EGL_NO_CONTEXT||!eglMakeCurrent(display,surface,surface,context))goto fail;current=true;
#define LOAD(t,n) p_##n=(t)eglGetProcAddress(#n);if(!p_##n)goto fail;
 OG_GL(LOAD)
#undef LOAD
 loaded=true;
 vs=compile(GL_VERTEX_SHADER,vertex);fs=compile(GL_FRAGMENT_SHADER,fragment);if(!vs||!fs)goto fail;
 program=p_glCreateProgram();if(!program)goto fail;p_glAttachShader(program,vs);p_glAttachShader(program,fs);p_glLinkProgram(program);
 GLint ok=0;p_glGetProgramiv(program,GL_LINK_STATUS,&ok);p_glDeleteShader(vs);p_glDeleteShader(fs);vs=fs=0;if(!ok)goto fail;
 GLint pos=p_glGetAttribLocation(program,"pos"),uv=p_glGetAttribLocation(program,"uv"),image=p_glGetUniformLocation(program,"frame");
 loc_motion=p_glGetUniformLocation(program,"motion");loc_time=p_glGetUniformLocation(program,"tm");loc_on=p_glGetUniformLocation(program,"enabled");loc_focus=p_glGetUniformLocation(program,"focus");loc_radius=p_glGetUniformLocation(program,"radius");loc_scene=p_glGetUniformLocation(program,"scene");loc_launch=p_glGetUniformLocation(program,"launch");loc_theme=p_glGetUniformLocation(program,"theme");
 if(pos<0||uv<0||image<0||loc_motion<0||loc_time<0||loc_on<0||loc_focus<0||loc_radius<0||loc_scene<0||loc_launch<0||loc_theme<0)goto fail;
 const float quad[]={-1,-1,0,1,1,-1,1,1,-1,1,0,0,1,1,1,0};
 p_glUseProgram(program);p_glGenBuffers(1,&buffer);p_glBindBuffer(GL_ARRAY_BUFFER,buffer);p_glBufferData(GL_ARRAY_BUFFER,sizeof(quad),quad,GL_STATIC_DRAW);
 p_glVertexAttribPointer(pos,2,GL_FLOAT,GL_FALSE,16,(void*)0);p_glVertexAttribPointer(uv,2,GL_FLOAT,GL_FALSE,16,(void*)8);p_glEnableVertexAttribArray(pos);p_glEnableVertexAttribArray(uv);
 p_glGenTextures(1,&texture);p_glActiveTexture(GL_TEXTURE0);p_glBindTexture(GL_TEXTURE_2D,texture);
 p_glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);p_glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 p_glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);p_glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
 p_glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1280,720,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
 p_glUniform1i(image,0);if(p_glGetError()!=GL_NO_ERROR)goto fail;eglSwapInterval(display,1);return true;
 fail:if(loaded){if(vs)p_glDeleteShader(vs);if(fs)p_glDeleteShader(fs);}orbit_gpu_close();return false;
}
bool orbit_gpu_present(const uint32_t*pixels,float transition,float seconds,bool animate){
 EGLint w=0,h=0;if(!loaded||!eglQuerySurface(display,surface,EGL_WIDTH,&w)||!eglQuerySurface(display,surface,EGL_HEIGHT,&h)||w<=0||h<=0)return false;
 p_glViewport(0,0,w,h);
 if(pixels)p_glTexSubImage2D(GL_TEXTURE_2D,0,0,0,1280,720,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
 p_glUniform4f(loc_launch,launch_rect[0],launch_rect[1],launch_rect[2],launch_rect[3]);p_glUniform1f(loc_scene,(float)scene_kind);p_glUniform1f(loc_theme,(float)tab_kind);p_glUniform1f(loc_motion,transition);p_glUniform1f(loc_time,seconds);p_glUniform1f(loc_on,animate?1.f:0.f);
 p_glUniform4f(loc_focus,focus_rect[0],focus_rect[1],focus_rect[2],focus_rect[3]);p_glUniform1f(loc_radius,focus_radius);
 p_glDrawArrays(GL_TRIANGLE_STRIP,0,4);return eglSwapBuffers(display,surface);
}
bool orbit_gpu_capture(uint32_t *rgba){
    if(!loaded||!rgba)return false;
    EGLint w=0,h=0;if(!eglQuerySurface(display,surface,EGL_WIDTH,&w)||!eglQuerySurface(display,surface,EGL_HEIGHT,&h))return false;
    if(!qa_fbo){
        p_glGenTextures(1,&qa_texture);p_glBindTexture(GL_TEXTURE_2D,qa_texture);
        p_glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        p_glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        p_glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,640,360,0,GL_RGBA,GL_UNSIGNED_BYTE,NULL);
        p_glGenFramebuffers(1,&qa_fbo);p_glBindFramebuffer(GL_FRAMEBUFFER,qa_fbo);
        p_glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,qa_texture,0);
        p_glBindTexture(GL_TEXTURE_2D,texture);
    }else p_glBindFramebuffer(GL_FRAMEBUFFER,qa_fbo);
    if(p_glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){p_glBindFramebuffer(GL_FRAMEBUFFER,0);return false;}
    p_glViewport(0,0,640,360);p_glDrawArrays(GL_TRIANGLE_STRIP,0,4);
    p_glReadPixels(0,0,640,360,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    bool ok=p_glGetError()==GL_NO_ERROR;
    p_glBindFramebuffer(GL_FRAMEBUFFER,0);p_glViewport(0,0,w,h);
    if(ok)for(int y=0;y<180;y++)for(int x=0;x<640;x++){uint32_t t=rgba[y*640+x];rgba[y*640+x]=rgba[(359-y)*640+x];rgba[(359-y)*640+x]=t;}
    return ok;
}

#else
bool orbit_gpu_init(void){return false;}
bool orbit_gpu_present(const uint32_t*p,float t,float s,bool a){(void)p;(void)t;(void)s;(void)a;return false;}
void orbit_gpu_scene(int kind){(void)kind;}
void orbit_gpu_theme(int tab){(void)tab;}
void orbit_gpu_launch(float x,float y,float w,float h){(void)x;(void)y;(void)w;(void)h;}
void orbit_gpu_focus(float x,float y,float w,float h,float r){(void)x;(void)y;(void)w;(void)h;(void)r;}
bool orbit_gpu_capture(uint32_t *rgba){(void)rgba;return false;}
void orbit_gpu_close(void){}
#endif
