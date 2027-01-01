import os,re,ast,ctypes as C
from pathlib import Path
os.environ['EGL_PLATFORM']='surfaceless'
E=C.CDLL('libEGL.so.1'); G=C.CDLL('libGLESv2.so.2')
P=C.c_void_p; I=C.c_int; U=C.c_uint; S=C.c_char_p
def sig(lib,n,ret,*args):
 f=getattr(lib,n);f.restype=ret;f.argtypes=args;return f
d=sig(E,'eglGetDisplay',P,P)(None)
a,b=I(),I();assert sig(E,'eglInitialize',U,P,C.POINTER(I),C.POINTER(I))(d,C.byref(a),C.byref(b))
assert sig(E,'eglBindAPI',U,U)(0x30a0)
config=P();n=I();attrs=(I*5)(0x3033,1,0x3040,4,0x3038)
assert sig(E,'eglChooseConfig',U,P,C.POINTER(I),C.POINTER(P),I,C.POINTER(I))(d,attrs,C.byref(config),1,C.byref(n)) and n.value
ctx=sig(E,'eglCreateContext',P,P,P,P,C.POINTER(I))(d,config,None,(I*3)(0x3098,2,0x3038))
surf=sig(E,'eglCreatePbufferSurface',P,P,P,C.POINTER(I))(d,config,(I*5)(0x3057,32,0x3056,32,0x3038))
assert sig(E,'eglMakeCurrent',U,P,P,P,P)(d,surf,surf,ctx)
src=Path('source/orbit_gpu.c').read_text()
def shader(name,kind):
 raw=src.split(f'static const char {name}[]=',1)[1].split('";',1)[0]+'"'
 source=''.join(ast.literal_eval(s) for s in re.findall(r'"(?:[^"\\]|\\.)*"',raw)).encode()
 sid=sig(G,'glCreateShader',U,U)(kind);p=S(source)
 sig(G,'glShaderSource',None,U,I,C.POINTER(S),C.POINTER(I))(sid,1,C.byref(p),None)
 sig(G,'glCompileShader',None,U)(sid)
 ok=I();sig(G,'glGetShaderiv',None,U,U,C.POINTER(I))(sid,0x8b81,C.byref(ok))
 if not ok.value:
  log=C.create_string_buffer(4096);sig(G,'glGetShaderInfoLog',None,U,I,C.POINTER(I),P)(sid,4096,None,log);raise RuntimeError(log.value)
 return sid
vs=shader('vertex',0x8b31);fs=shader('fragment',0x8b30)
program=sig(G,'glCreateProgram',U)()
for s in (vs,fs):sig(G,'glAttachShader',None,U,U)(program,s)
sig(G,'glLinkProgram',None,U)(program);ok=I();sig(G,'glGetProgramiv',None,U,U,C.POINTER(I))(program,0x8b82,C.byref(ok));assert ok.value
for name in ['motion','tm','enabled','focus','radius','scene','launch','theme']:
 assert sig(G,'glGetUniformLocation',I,U,S)(program,name.encode())>=0,name
print('Actual Aurora Cinema GLSL vertex/fragment: compile, link, all uniforms PASS (Mesa GLES2 host)')
