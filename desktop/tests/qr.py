from ctypes import CDLL,c_uint as U,c_ulong as L,c_void_p as P,c_char_p as S
import subprocess,secrets
z=CDLL('libzbar.so.0')
def fn(n,r,*a):
 f=getattr(z,'zbar_'+n); f.argtypes=a; f.restype=r; return f
scanner=fn('image_scanner_create',P)()
for i in range(12):
 addr='http://192.168.29.'+str(i+1)+':8766/#'+secrets.token_hex(16)
 data=subprocess.check_output(['./build/qrtest',addr])
 im=fn('image_create',P)()
 fn('image_set_format',None,P,L)(im,int.from_bytes(b'Y800','little'))
 fn('image_set_size',None,P,U,U)(im,246,246)
 fn('image_set_data',None,P,S,L,P)(im,data,len(data),None)
 assert fn('scan_image',U,P,P)(scanner,im)>0
 sym=fn('image_first_symbol',P,P)(im)
 assert fn('symbol_get_data',S,P)(sym)==addr.encode()
 fn('image_destroy',None,P)(im)
print('12 invitations decoded correctly')
