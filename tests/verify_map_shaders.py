import ctypes as C, os, re, sys
from pathlib import Path
os.environ['EGL_PLATFORM']='surfaceless'
E=C.CDLL('libEGL.so.1'); ptr=C.c_void_p; i=C.c_int; u=C.c_uint

def egl(name,ret,*args):
 f=getattr(E,name); f.restype=ret;f.argtypes=args;return f
getdisplay=egl('eglGetDisplay',ptr,ptr); initialize=egl('eglInitialize',u,ptr,C.POINTER(i),C.POINTER(i)); bind=egl('eglBindAPI',u,u); choose=egl('eglChooseConfig',u,ptr,C.POINTER(i),C.POINTER(ptr),i,C.POINTER(i)); create=egl('eglCreateContext',ptr,ptr,ptr,ptr,C.POINTER(i)); current=egl('eglMakeCurrent',u,ptr,ptr,ptr,ptr); destroy=egl('eglDestroyContext',u,ptr,ptr); proc=egl('eglGetProcAddress',ptr,C.c_char_p); error=egl('eglGetError',i)
d=getdisplay(None); a=i();b=i();assert initialize(d,C.byref(a),C.byref(b)),hex(error())
def gl(name,ret,*args):
 p=proc(name.encode());assert p,name;return C.CFUNCTYPE(ret,*args)(p)
cs=gl('glCreateShader',u,u); ss=gl('glShaderSource',None,u,i,C.POINTER(C.c_char_p),C.POINTER(i)); compile=gl('glCompileShader',None,u); get=gl('glGetShaderiv',None,u,u,C.POINTER(i)); log=gl('glGetShaderInfoLog',None,u,i,C.POINTER(i),C.c_char_p); cp=gl('glCreateProgram',u); attach=gl('glAttachShader',None,u,u); link=gl('glLinkProgram',None,u); pg=gl('glGetProgramiv',None,u,u,C.POINTER(i)); pl=gl('glGetProgramInfoLog',None,u,i,C.POINTER(i),C.c_char_p); gs=gl('glGetString',C.c_char_p,u); ds=gl('glDeleteShader',None,u);dp=gl('glDeleteProgram',None,u)
s=Path('src/ui/MapPreviewWidget.cpp').read_text();
def lit(prefix):
 return re.search(r'"('+re.escape(prefix)+r'[^"\n]*)"',s).group(1)
modernv=lit('in vec3 p;'); modernf=lit('in vec2 tex;in vec3 pos;'); legacyv=lit('attribute vec3 p;'); legacyf=lit('uniform sampler2D image;uniform bool textured;uniform bool wire;'); legacyv2=lit('void main(){tex=uv;vec3 pos=p;') # match exact separately
skyv=lit('out vec2 uv;void main()'); skyf=lit('in vec2 uv;out vec4 color;')

def test_pair(v,f):
 shaders=[]
 for typ,txt in ((0x8b31,v),(0x8b30,f)):
  sh=cs(typ); data=C.c_char_p(txt.encode());ss(sh,1,C.byref(data),None);compile(sh);ok=i();get(sh,0x8b81,C.byref(ok));buf=C.create_string_buffer(8192);log(sh,len(buf),None,buf);assert ok.value,(txt,buf.value.decode());shaders.append(sh)
 p=cp()
 for sh in shaders:attach(p,sh)
 link(p);ok=i();pg(p,0x8b82,C.byref(ok));buf=C.create_string_buffer(8192);pl(p,len(buf),None,buf);assert ok.value,buf.value.decode();dp(p)
 for sh in shaders:ds(sh)
for es,major,minor,version in [(False,2,0,'110'),(False,3,0,'130'),(False,3,1,'140'),(False,3,2,'150'),(True,2,0,'100'),(True,3,0,'300 es')]:
 assert bind(0x30A0 if es else 0x30A2)
 cfg=ptr();n=i(); attrs=(i*5)(0x3040, (4 if major==2 else 0x40) if es else 8,0x3033,1,0x3038); assert choose(d,attrs,C.byref(cfg),1,C.byref(n)) and n.value
 ca=(i*5)(0x3098,major,0x30fb,minor,0x3038);ctx=create(d,cfg,None,ca);assert ctx,hex(error());assert current(d,None,None,ctx),hex(error());
 pre='#version '+version+'\n'; modern=major>=3
 if modern:
  if es:pre+='precision highp float;\n'
  test_pair(pre+modernv,pre+modernf);test_pair(pre+skyv,pre+skyf)
 else:
  vary='varying mediump vec2 tex;' if es else 'varying vec2 tex;'
  test_pair(pre+('precision highp float;\n' if es else '')+legacyv+vary+legacyv2,pre+('precision mediump float;\n' if es else '')+vary+legacyf)
 print(version,'compiled and linked on',gs(0x1f02).decode());current(d,None,None,None);destroy(d,ctx)
