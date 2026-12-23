exec(open('/tmp/decimate.py').read().split("for cell in")[0])
def region(v):
 x,y,z=v; h=y+0.5
 if h<0.045: return 5
 if h<0.17: return 4
 if abs(x)>0.135 and h<0.71: return 0  # arms/hands skin
 if h<0.40: return 0
 if h<0.58: return 3
 if h<0.84: return 2
 if h<0.90 and abs(x)<0.07: return 1 # neck
 if h<0.86: return 2
 if h>0.94 or (h>0.90 and z<-0.01): return 6
 return 1
import matplotlib; matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.collections import PolyCollection
cols=np.array([[0.85,0.62,0.44],[0.85,0.62,0.44],[0.04,0.52,0.28],[0.95,0.95,0.95],[0.04,0.45,0.25],[0.08,0.08,0.1],[0.1,0.07,0.05]])
for cell in [0.025,0.02]:
 nv,nn,ni=decimate(cell); reg=np.array([region(v) for v in nv])
 if cell==0.02:
  np.savez('/tmp/model.npz',v=nv,n=nn,i=ni); np.save('/tmp/reg.npy',reg)
 fig,axes=plt.subplots(1,2,figsize=(8,8))
 for ax,(title,x,y,z,sgn) in zip(axes,[('Front',0,1,2,1),('Side',2,1,0,1)]):
  tri=nv[ni]; depth=tri[:,:,z].mean(1)*sgn; order=np.argsort(depth)
  polys=tri[order][:,:,[x,y]].copy(); fr=reg[ni[order][:,0]]
  v=tri[order]; n2=np.cross(v[:,1]-v[:,0],v[:,2]-v[:,0]); norm=np.linalg.norm(n2,axis=1); norm[norm==0]=1
  shade=0.55+0.45*np.abs(n2[:,z]/norm); colors=cols[fr]*shade[:,None]
  ax.add_collection(PolyCollection(polys,facecolors=colors,edgecolors='none'))
  ax.autoscale_view(); ax.set_aspect('equal'); ax.axis('off'); ax.set_title(f'{title} cell={cell} tris={len(ni)}')
 plt.tight_layout(); plt.savefig(f'/home/hatch/workspace/porag-football/model-preview/decimated-{cell}.png',dpi=110,bbox_inches='tight')
 print(cell,len(nv),len(ni),np.bincount(reg,minlength=7))
