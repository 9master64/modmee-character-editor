"""Exercise local garment fitting with synthetic geometry only."""
from pathlib import Path
from types import SimpleNamespace
import sys
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools/characters'))
from tools.layers import options,warp,Crossings,settle
from tools.wholechar import NAMES,weld
from gta6imp import bodyfit
layers=options([Path('coat.glb')],['3000,0=test.zdd'],['Hand_R=item.glb'],['0=image.png'],['0=Head'])
assert [s.mode for s in layers]==['native','fit','rigid']
assert layers[0].joint==NAMES.index('Head') and layers[-1].joint==NAMES.index('Hand_R')
assert layers[0].texture==Path('image.png') and layers[0].virtual==3000
for a in [([],['bad'],[],[]),([],['0,0=x'],[],[]),([],[],['unknown=x.glb'],[]),
          ([],[],[],['0=x']),([],['1,1=foo'],[],[],['1=Head']),([],['1,1=foo'],[],[],['0=Bad'])]:
    try:options(*a)
    except ValueError:pass
    else:raise AssertionError(a)
rng=np.random.default_rng(0)
p=rng.uniform(-.3,.3,(len(NAMES),3));p[:,1]=0
target=p.copy();target[:,2]*=1.1
assert np.allclose(warp(p,target)(p),target,atol=1e-6)
a=rng.uniform(-1,1,(52,3,3))
b=rng.uniform(-1,1,(95,3,3))
assert Crossings(a).count(b)==len(bodyfit.cross_faces(b,a))>0
# Position seams shared by two pieces must not merge their weights.
v=np.array([[0,0,0],[1,0,0],[0,0,1.]]*2)
f=np.arange(6).reshape(2,3)
obj=weld(v,f,[np.repeat(np.eye(2),3,axis=0)],np.zeros((2,3)),[np.zeros((6,2))],
         ['a','b'],['a','b'],None,0,{},np.repeat([0,1],3))
assert len(obj.v)==6 and np.all(obj.w.argmax(1)==obj.layer)
# A static fit must not move the base or add intersections. Later rigid
# accessories are exempt from clearance deformation.
v=np.vstack([v,[[0,0,.1],[.01,0,.2],[0,.02,.1]]])
v[3:6]=[[.1,-.1,.2],[.15,.1,.2],[.1,0,.3]]
before=v.copy()
layers=[dict(mode='fit',joint=-1),dict(mode='rigid',joint=2)]
obj=SimpleNamespace(faces=np.arange(9).reshape(3,3),inv=np.arange(9),layer=np.repeat([0,1,2],3),
                    credit=dict(clothes=layers))
settle(obj,v)
assert np.array_equal(before[:3],v[:3]) and np.array_equal(before[6:],v[6:])
assert layers[0]['crossings_after']<=layers[0]['crossings_before']
print('PASS layers, planar retarget, native and rigid attachment options, geometry separation and contact counts')
