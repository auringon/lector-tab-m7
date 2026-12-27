import numpy as np,sys
fs=int(sys.argv[3]) if len(sys.argv)>3 else 345600
o=np.fromfile(sys.argv[1],np.uint8).reshape(-1,fs).astype(np.int32); r=np.fromfile(sys.argv[2],np.uint8).reshape(-1,fs).astype(np.int32)
m=[]
for i in range(len(o)):
    d=[float(np.mean((o[i]-r[k])**2)) for k in range(len(r))]
    k=int(np.argmin(d)); m.append((k,round(d[k],2)))
print(len(o),len(r),m[:30]); print('inexactos',[(i,x) for i,x in enumerate(m) if x[1]>0][:20])
print('faltan',sorted(set(range(len(r)))-set(x[0] for x in m)))
