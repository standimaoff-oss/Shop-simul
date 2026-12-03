import json, struct, numpy as np
CT = {5120:'i1',5121:'u1',5122:'<i2',5123:'<u2',5125:'<u4',5126:'<f4'}; NC = {'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}
def quat(q):
    x,y,z,w = q
    return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
def load(path):
    """-> список (имя узла, P, N, UV|None, I, material index), всё в мировых координатах glTF (y вверх)"""
    d = open(path,'rb').read(); jl = struct.unpack('<I', d[12:16])[0]; g = json.loads(d[20:20+jl]); b = d[20+jl+8:]
    def acc(i):
        a = g['accessors'][i]; bv = g['bufferViews'][a['bufferView']]; n = NC[a['type']]; off = bv.get('byteOffset',0)+a.get('byteOffset',0)
        st = bv.get('byteStride',0); dt = np.dtype(CT[a['componentType']])
        if st and st != dt.itemsize*n:
            return np.array([np.frombuffer(b, dt, n, off+k*st) for k in range(a['count'])])
        return np.frombuffer(b, dt, a['count']*n, off).reshape(a['count'], n)
    nodes = g['nodes']; par = {}
    for i,n in enumerate(nodes):
        for c in n.get('children',[]): par[c]=i
    def loc(n):
        if 'matrix' in n: return np.array(n['matrix'],float).reshape(4,4).T
        m = np.eye(4); m[:3,:3] = quat(n.get('rotation',[0,0,0,1])) @ np.diag(n.get('scale',[1,1,1])); m[:3,3] = n.get('translation',[0,0,0]); return m
    def world(i): return world(par[i]) @ loc(nodes[i]) if i in par else loc(nodes[i])
    out = []
    for i,n in enumerate(nodes):
        if 'mesh' not in n: continue
        M = world(i); R = M[:3,:3]
        for pr in g['meshes'][n['mesh']]['primitives']:
            a = pr['attributes']; P = acc(a['POSITION']).astype(float) @ R.T + M[:3,3]
            N = acc(a['NORMAL']).astype(float) @ np.linalg.inv(R); N /= np.maximum(np.linalg.norm(N,axis=1,keepdims=True),1e-9)
            U = acc(a['TEXCOORD_0']).astype(float) if 'TEXCOORD_0' in a else None
            I = acc(pr['indices']).astype(int).reshape(-1) if 'indices' in pr else np.arange(len(P))
            out.append((n.get('name',''), P, N, U, I, pr.get('material',-1)))
    return g, out
def render(parts, tex, out, size=(640,420), yaw=0.6, pitch=0.45, bg=(64,72,80)):
    """parts: [(P,N,UV|col,I)] ; простая ортографическая картинка с z-буфером"""
    from PIL import Image
    W,H = size; cy,sy,cp,sp = np.cos(yaw),np.sin(yaw),np.cos(pitch),np.sin(pitch)
    Ry = np.array([[cy,0,-sy],[0,1,0],[sy,0,cy]]); Rx = np.array([[1,0,0],[0,cp,-sp],[0,sp,cp]]); R = Rx@Ry
    allp = np.vstack([p[0] for p in parts]) @ R.T; mn,mx = allp.min(0),allp.max(0); sc = min((W-20)/(mx[0]-mn[0]),(H-20)/(mx[1]-mn[1]))
    img = np.zeros((H,W,3),np.uint8); img[:] = bg; zb = np.full((H,W),-1e9); L = np.array([0.4,0.8,0.45]); L/=np.linalg.norm(L)
    T = np.asarray(Image.open(tex).convert('RGB')) if tex else None
    for P,N,U,I in parts:
        Q = P@R.T; X = (Q[:,0]-(mn[0]+mx[0])/2)*sc+W/2; Y = H/2-(Q[:,1]-(mn[1]+mx[1])/2)*sc; Z = Q[:,2]
        for t in I.reshape(-1,3):
            n = np.cross(P[t[1]]-P[t[0]], P[t[2]]-P[t[0]]); ln = np.linalg.norm(n)
            if ln < 1e-12: continue
            n/=ln
            if (R@n)[2] < 0: continue
            if T is not None and U is not None and U.shape[1]==2:
                u = U[t].mean(0); c = T[int(np.clip(u[1]%1.0*T.shape[0],0,T.shape[0]-1)), int(np.clip(u[0]%1.0*T.shape[1],0,T.shape[1]-1))].astype(float)
            else: c = np.asarray(U[t[0]],float) if U is not None else np.array([180.,180,180])
            c = c*(0.45+0.55*max(0,n@L))
            x0,x1 = int(max(0,np.floor(X[t].min()))), int(min(W-1,np.ceil(X[t].max()))); y0,y1 = int(max(0,np.floor(Y[t].min()))), int(min(H-1,np.ceil(Y[t].max())))
            if x1<x0 or y1<y0: continue
            xs,ys = np.meshgrid(np.arange(x0,x1+1)+0.5, np.arange(y0,y1+1)+0.5)
            (ax,ay),(bx,by),(cx,cy_) = [(X[k],Y[k]) for k in t]; den = (by-cy_)*(ax-cx)+(cx-bx)*(ay-cy_)
            if abs(den)<1e-9: continue
            w0 = ((by-cy_)*(xs-cx)+(cx-bx)*(ys-cy_))/den; w1 = ((cy_-ay)*(xs-cx)+(ax-cx)*(ys-cy_))/den; w2 = 1-w0-w1
            m = (w0>=0)&(w1>=0)&(w2>=0); z = w0*Z[t[0]]+w1*Z[t[1]]+w2*Z[t[2]]; sub = zb[y0:y1+1,x0:x1+1]; m &= z>sub
            sub[m] = z[m]; img[y0:y1+1,x0:x1+1][m] = c
    Image.fromarray(img).save(out, quality=88)
