import struct,json,numpy as np
CT={5120:np.int8,5121:np.uint8,5122:np.int16,5123:np.uint16,5125:np.uint32,5126:np.float32}
NC={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}
def load(path):
    d=open(path,'rb').read()
    cl,ct=struct.unpack('<II',d[12:20]); js=json.loads(d[20:20+cl]); off=20+cl
    bin_=b''
    while off<len(d):
        l,t=struct.unpack('<II',d[off:off+8]); 
        if t==0x004E4942: bin_=d[off+8:off+8+l]
        off+=8+l
    return js,bin_
def acc(js,b,i):
    a=js['accessors'][i]; bv=js['bufferViews'][a['bufferView']]
    n=NC[a['type']]; dt=np.dtype(CT[a['componentType']]); 
    start=bv.get('byteOffset',0)+a.get('byteOffset',0); stride=bv.get('byteStride',0)
    if stride and stride!=n*dt.itemsize:
        arr=np.frombuffer(b,dtype=np.uint8,count=a['count']*stride,offset=start).reshape(a['count'],stride)[:,:n*dt.itemsize].copy().view(dt).reshape(a['count'],n)
    else:
        arr=np.frombuffer(b,dtype=dt,count=a['count']*n,offset=start).reshape(a['count'],n)
    if a.get('normalized'):
        arr=arr.astype(np.float32)/np.iinfo(dt).max if dt.kind=='u' else np.maximum(arr.astype(np.float32)/np.iinfo(dt).max,-1)
    return arr
