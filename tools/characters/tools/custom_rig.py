"""Import a local, self-contained humanoid GLB into the whole-character converter.
No external resources or scripts. Resolve the rig in bind space, preserving weights.
"""
import io, json, re, struct
import numpy as np
from PIL import Image
from tools import glbread

def require(ok, message):
    if not ok: raise ValueError(message)

def pick(seq,idx):
    require(type(idx) is int and 0<=idx<len(seq),'invalid index')
    return seq[idx]

def scene_graph(j):
    # Validate the hierarchy once, including detached trees. Only the chosen
    # scene supplies geometry and skin bindings to the converter.
    nodes=j['nodes']
    parent={}
    for idx,node in enumerate(nodes):
        for child in node.get('children',[]):
            pick(nodes,child)
            require(child not in parent,'multiple parents')
            parent[child]=idx
    complete=set()
    for idx in parent:
        seen=set()
        while idx in parent and idx not in complete:
            require(idx not in seen,'invalid scene root or cycle in skeleton')
            seen.add(idx)
            idx=parent[idx]
        complete.update(seen)
    if 'scenes' in j:
        roots=pick(j['scenes'],j.get('scene',0)).get('nodes',[])
    else:
        require('scene' not in j,'invalid scene index')
        roots=[i for i in range(len(nodes)) if i not in parent]
    require(roots and all(type(i) is int and i not in parent for i in roots),'invalid scene root')
    pending=[(root,0) for root in roots]
    active=set()
    while pending:
        idx,depth=pending.pop()
        node=pick(nodes,idx)
        require(idx not in active and depth<128,'duplicate root or excessively deep scene')
        active.add(idx)
        pending.extend((child,depth+1) for child in node.get('children',[]))
    return roots,parent,active


def read_glb(path,static=False,scene=None):
    require(path.is_file() and 32<=path.stat().st_size<=128<<20,'invalid GLB size')
    with path.open('rb') as f:
        require(struct.unpack('<4sII',f.read(12))==(b'glTF',2,path.stat().st_size),'expected GLB v2')
        chunks=[]
        for tag,limit in [(b'JSON',8<<20),(b'BIN\0',128<<20)]:
            n,typ=struct.unpack('<I4s',f.read(8))
            require(typ==tag and n<=limit and n%4==0,'invalid GLB chunk')
            chunk=f.read(n)
            require(len(chunk)==n,'truncated GLB')
            chunks.append(chunk)
        require(not f.read(1),'extra chunks')
    j=json.loads(chunks[0])
    b=chunks[1]
    require(j['asset']['version']=='2.0' and set(j.get('extensionsRequired',[]))<={'VRMC_vrm','VRM','KHR_texture_transform',
                'KHR_materials_pbrSpecularGlossiness','KHR_materials_unlit'},
            'unsupported GLB version or required extensions')
    # Bake base colour only. Preserve a supplied metallic-roughness fallback.
    for material in j.get('materials',[]):
        spec=material.get('extensions',{}).get('KHR_materials_pbrSpecularGlossiness',{})
        if spec:
            pbr=material.setdefault('pbrMetallicRoughness',{})
            if 'baseColorTexture' not in pbr:
                if 'diffuseTexture' in spec:pbr['baseColorTexture']=spec['diffuseTexture']
                pbr['baseColorFactor']=spec.get('diffuseFactor',pbr.get('baseColorFactor',[1,1,1,1]))
    require(len(j.get('nodes',[]))<=8192 and len(j.get('skins',[]))<=64,'expected one armature with up to 64 skins')
    if callable(scene):scene=scene(j)
    if scene is not None:j['scene']=scene
    if j.get('skins'):
        _,_,active=scene_graph(j)
        skinned={i for i,n in enumerate(j['nodes']) if 'mesh' in n and 'skin' in n}
        has_skin=bool(active & skinned) or not skinned
    else:has_skin=False
    if static is None:static=not has_skin
    if not static:require(has_skin,'no skeleton found. Enable auto-rig only for an upright A or T pose')
    else:require(not has_skin,'this model already has a skeleton. Disable auto-rig')
    require(len(j['buffers'])==1 and 'uri' not in j['buffers'][0],'use embedded resources')
    length=j['buffers'][0]['byteLength']
    require(0<=len(b)-length<=3,'invalid byte length')
    for v in j['bufferViews']:
        a,n=v.get('byteOffset',0),v['byteLength']
        require(v['buffer']==0 and type(a)==type(n)==int and 0<=a<a+n<=length,'bad buffer view')
    pixels=0
    for img in j.get('images',[]):
        require('uri' not in img and img.get('mimeType') in ('image/png','image/jpeg'),'embed PNG or JPEG')
        view=pick(j['bufferViews'],img['bufferView'])
        start=view.get('byteOffset',0)
        with Image.open(io.BytesIO(b[start:start+view['byteLength']]),formats=['PNG','JPEG']) as im:
            pixels+=im.width*im.height
            require(max(im.size)<=8192 and pixels<=64*1024*1024,'texture pixel budget exceeded')
            im.verify()
    return j,b

def read_rows(j,b,stream,count,columns,dtype,*,sparse=False):
    require(isinstance(stream,dict),'expected a buffer stream')
    v=pick(j['bufferViews'],stream.get('bufferView'))
    if sparse:
        require('byteStride' not in v and 'target' not in v,'sparse streams must be tightly packed')
    off=v.get('byteOffset',0)
    length=v.get('byteLength')
    start=stream.get('byteOffset',0)
    size=dtype.itemsize*columns
    stride=v.get('byteStride',size)
    require(all(type(k) is int for k in (off,length,start,stride)) and
            0<=off<off+length<=len(b) and size<=stride<=252 and stride%dtype.itemsize==0 and
            0<=start and start+(count-1)*stride+size<=length,'accessor exceeds view')
    if sparse:
        require(start%dtype.itemsize==0 and (off+start)%dtype.itemsize==0,'misaligned sparse data')
    rows=np.ndarray((count,columns),dtype=dtype,buffer=b,offset=off+start,strides=(stride,dtype.itemsize))
    require(np.isfinite(rows).all(),'non-finite accessor')
    return rows


def unpack(j,b,idx,shape,limit=196605):
    a=pick(j['accessors'],idx)
    require(isinstance(a,dict) and a.get('type')==shape,'unsupported accessor shape')
    component=a.get('componentType')
    require(type(component) is int and component in glbread.CT,'invalid component type')
    vals=glbread.NC[shape]
    dt=np.dtype(glbread.CT[component])
    n=a.get('count')
    require(type(n) is int and 0<n<=limit,'accessor exceeds view')
    if 'bufferView' in a:
        value=read_rows(j,b,a,n,vals,dt).copy()
    else:
        require('sparse' in a and 'byteOffset' not in a,'missing accessor storage')
        value=np.zeros((n,vals),dtype=dt)
    if 'sparse' in a:
        sparse=a['sparse']
        require(isinstance(sparse,dict),'invalid sparse accessor')
        count=sparse.get('count')
        require(type(count) is int and 0<count<=n,'invalid sparse count')
        indices=sparse.get('indices')
        require(isinstance(indices,dict),'missing sparse indices')
        kind=indices.get('componentType')
        require(type(kind) is int and kind in (5121,5123,5125),'invalid sparse index type')
        keys=read_rows(j,b,indices,count,1,np.dtype(glbread.CT[kind]),sparse=True).ravel()
        require(keys[-1]<n and np.all(keys[1:]>keys[:-1]),'unordered or out-of-range sparse indices')
        # Sparse rows replace base values before normalization. They are
        # added to the mesh only later, when applying a morph weight.
        value[keys]=read_rows(j,b,sparse.get('values'),count,vals,dt,sparse=True)
    if a.get('normalized') and dt.kind in 'ui':
        value=value.astype(np.float32)/np.iinfo(dt).max
    return value

def key(s):
    return re.sub('[^a-z0-9]','',s.split(':')[-1].lower()).removeprefix('mixamorig')

def bind_matrices(j,b,skin):
    require('inverseBindMatrices' in skin,'skeleton has no inverse bind matrices')
    require(pick(j['accessors'],skin['inverseBindMatrices'])['componentType']==5126,'expected float bind matrices')
    mats=unpack(j,b,skin['inverseBindMatrices'],'MAT4').reshape(-1,4,4).transpose(0,2,1).astype(float)
    require(len(mats)==len(skin['joints']) and np.allclose(mats[:,3,:],[0,0,0,1]),'invalid bind matrices')
    return mats


def rig(j,b,names,manual,graph):
    # Extra skins may reference subsets of the same complete armature, in
    # their own vertex space and joint order. Compare every shared bind.
    _,parent,active=graph
    used={node['skin'] for i,node in enumerate(j['nodes']) if i in active and 'mesh' in node and 'skin' in node}
    require(used,'unskinned mesh: bind all objects to one armature')
    main=max(sorted(used),key=lambda k:len(pick(j['skins'],k)['joints']))
    skin=j['skins'][main]
    nodes=skin['joints']
    require(17<=len(nodes)<=512 and len(set(nodes))==len(nodes),'invalid skeleton')
    aliases={key(k):i for i,k in enumerate(names)}
    for side,letter in [('left','L'),('right','R')]:
        for native,src in [('UpperArm','arm'),('LowerArm','forearm'),('Hand','hand'),
                           ('UpperLeg','upleg'),('LowerLeg','leg'),('Foot','foot')]:
            k=names.index(native+'_'+letter)
            aliases[side+src]=aliases[side+native.lower()]=aliases[native.lower()+side]=k
            aliases['jbip'+letter.lower()+native.lower()]=k
            unreal={'UpperLeg':'thigh','LowerLeg':'calf'}.get(native,native.lower())
            aliases[unreal+letter.lower()]=k
    aliases.update(pelvis=0,spine0=1,spine01=1,spine03=2,upperchest=2,neck1=3,neck01=3,spine2=2)
    for i,mid in enumerate(('hips','spine','chest','neck','head')):aliases['jbipc'+mid]=i
    raw=[pick(j['nodes'],k).get('name','') for k in nodes]
    # On the complete five-segment Unreal chain use the highest spine as the
    # chest pivot. Intermediate weights still land on the two target groups.
    long_spine=all(('spine0'+str(i)) in {key(s) for s in raw} for i in range(1,6))
    if long_spine:aliases.update(spine04=2,spine05=2)
    if any(key(s)=='spine03' for s in raw):
        aliases['spine02']=1 # intermediate weights follow lower spine, not a second anchor
    else:aliases['spine02']=2
    if not any(key(s) in ('chest','upperchest','spine2') for s in raw): aliases['spine1']=2
    groups=[aliases.get(key(k)) for k in raw]
    # VRM 0.x stores a list. VRM 1.0 stores a dictionary. A source joint name
    # can be in any language because the humanoid table is keyed by node id.
    ext=j.get('extensions',{})
    human=ext.get('VRMC_vrm',{}).get('humanoid',{}).get('humanBones',{})
    legacy=ext.get('VRM',{}).get('humanoid',{}).get('humanBones',[])
    if legacy and not human:
        human={row['bone']:row for row in legacy}
        require(len(human)==len(legacy),'duplicate humanoid joint')
    specified={}
    for label,item in human.items():
        k=key(label)
        if k=='upperchest' and 'chest' in human:continue
        if k not in aliases:continue
        node=item['node']
        require(type(node) is int and node in nodes,'humanoid joint not in skeleton')
        require(nodes.index(node) not in specified,'multiple humanoid joints on one node')
        specified[nodes.index(node)]=aliases[k]
    for k,v in manual.items():
        require(raw.count(k)==1 and k and v in names,'invalid or ambiguous joint override')
        specified[raw.index(k)]=names.index(v)
    for k,group in specified.items():groups[k]=group
    anchors=[]
    for i,name in enumerate(names):
        candidates=[u for u,g in enumerate(groups) if g==i]
        overrides=[u for u in candidates if u in specified]
        exact=[u for u in candidates if key(raw[u])==key(name)]
        manual_match=[u for u in candidates if raw[u] in manual]
        lower=[u for u in candidates if i==1 and key(raw[u])=='spine01']
        upper=[u for u in candidates if i==2 and long_spine and key(raw[u])=='spine05']
        best=manual_match or overrides or exact or lower or upper or candidates
        require(len(best)==1,'missing or ambiguous joint '+name)
        anchors.append(best[0])
    for k,node in enumerate(nodes):
        if groups[k] is not None:continue
        seen=set()
        while node in parent:
            require(node not in seen,'cycle in skeleton')
            seen.add(node);node=parent[node]
            if node in nodes and groups[nodes.index(node)] is not None:
                groups[k]=groups[nodes.index(node)];break
    mats=bind_matrices(j,b,skin)
    pivots=np.linalg.inv(mats[anchors])[:,:3,3]
    require(np.isfinite(pivots).all(),'invalid bind positions')
    mapping=np.array([-1 if x is None else x for x in groups])
    tables={main:(mapping,None)}
    for i in sorted(used-{main}):
        extra=pick(j['skins'],i)
        ids=extra['joints']
        require(0<len(ids)<=len(nodes) and len(set(ids))==len(ids) and set(ids)<=set(nodes),
                'all skinned meshes must use one shared armature')
        idx=np.array([nodes.index(t) for t in ids])
        changes=np.linalg.inv(mats[idx])@bind_matrices(j,b,extra)
        transform=changes[0]
        require(np.allclose(changes,transform,atol=2e-5) and np.linalg.det(transform[:3,:3])>0,
                'incompatible bind spaces on additional skin')
        tables[i]=(mapping[idx],transform)
    return tables,pivots


def apply_morphs(j,b,pos,targets,defaults):
    if not defaults:return pos
    require(len(targets)==len(defaults)<=256,'invalid number of morph weights')
    require(sum(bool(w) for w in defaults)<=24,'bake dense expression stacks before importing')
    for target,weight in zip(targets,defaults):
        require(type(weight) in (int,float) and abs(weight)<=8,'invalid morph weight')
        if weight==0 or 'POSITION' not in target:continue
        accessor=pick(j['accessors'],target['POSITION'])
        require(accessor.get('componentType')==5126 and not accessor.get('normalized'),
                'expected float morph offsets')
        require(accessor.get('count')==len(pos),'morph vertex count mismatch')
        delta=unpack(j,b,target['POSITION'],'VEC3')
        require(delta.shape==pos.shape,'morph vertex count mismatch')
        pos+=weight*delta
    return pos

def diffuse_uv(j,b,attributes,texture,count):
    # glTF KHR_texture_transform, section "Overview". The override selects
    # the original coordinates when a baked fallback is present on the mesh.
    extra=texture.get('extensions',{})
    require(isinstance(extra,dict) and set(extra)<={'KHR_texture_transform'},'unsupported texture extension')
    tr=extra.get('KHR_texture_transform',{})
    require(isinstance(tr,dict),'invalid texture transform')
    index=tr.get('texCoord',texture.get('texCoord',0))
    require(type(index) is int and 0<=index<=255,'invalid texture coordinate index')
    key='TEXCOORD_'+str(index)
    require(not texture or key in attributes,'missing UVs')
    uv=unpack(j,b,attributes[key],'VEC2') if key in attributes else np.zeros((count,2))
    require(len(uv)==count and np.max(abs(uv))<10000,'invalid UVs')
    if tr:
        uv=uv.astype(float)
        def pair(name,default):
            xy=tr.get(name,default)
            require(isinstance(xy,list) and len(xy)==2 and
                    all(type(x) in (int,float) and abs(x)<10000 for x in xy),'invalid texture '+name)
            return np.asarray(xy,dtype=float)
        angle=tr.get('rotation',0.)
        require(type(angle) in (int,float) and abs(angle)<1e6,'invalid texture rotation')
        cs,sn=np.cos(angle),np.sin(angle)
        uv=(uv*pair('scale',[1,1]))@np.array([[cs,sn],[-sn,cs]])+pair('offset',[0,0])
        require(np.max(abs(uv))<10000,'UVs out of bounds after texture transform')
    return uv


def adapt(path, names, overrides=None,static=False,large=False,scene=None,shapes=None,palette=None,editor=None,garment=False,normals=None):
    from tools import vertex_colour
    j,b=read_glb(path,static,scene)
    graph=scene_graph(j)
    if garment and static is None:
        static=not any('skin' in j['nodes'][i] and 'mesh' in j['nodes'][i] for i in graph[2])
        if static:overrides=None
    if static:
        from tools import auto_rig
        require(not overrides,'joint overrides require an existing skeleton')
        tables=auto_rig.node_transforms(j,graph)
    else:tables,joints=rig(j,b,names,overrides or {},graph)
    from tools import model_shapes,model_palette
    if palette is not None or editor is not None:
        available=model_palette.catalog(j,graph[2])
        if editor is not None:shapes,palette=editor(model_shapes.catalog(j,graph[2]),available)
    changes={}
    adjusted=model_shapes.apply(j,graph[2],shapes)
    if adjusted:changes['shapes']=adjusted
    prim=[]
    for node_id,node in enumerate(j['nodes']):
        if node_id not in graph[2] or 'mesh' not in node:continue
        key=node_id if static else node.get('skin')
        require(key in tables,'unskinned mesh: bind all objects to one armature')
        mesh=pick(j['meshes'],node['mesh'])
        defaults=node.get('weights',mesh.get('weights',[]))
        require(len(prim)+len(mesh['primitives'])<=256,'too many primitives')
        prim.extend((m,key,defaults) for m in mesh['primitives'])
    require(0<len(prim)<=256,'invalid primitive count')
    material=list(j.get('materials',[]))
    j['materials']=material
    fallback=len(material)
    material.append({'name':'Default','pbrMetallicRoughness':{}})
    if palette is not None:
        colours=model_palette.apply(material,available,palette)
        if colours:changes['material_colours']=colours
    attrs=[]
    paint=[]
    sizes=triangles=0
    for m,skin,defaults in prim:
        require(m.get('mode',4)==4,'triangulate first')
        remap,matrix=tables[skin]
        a=m['attributes']
        require(pick(j['accessors'],a['POSITION'])['componentType']==5126,'expected float positions')
        pos=unpack(j,b,a['POSITION'],'VEC3').astype(float)
        pos=apply_morphs(j,b,pos,m.get('targets',[]),defaults)
        if matrix is not None:pos=pos@matrix[:3,:3].T+matrix[:3,3]
        require(np.max(abs(pos))<=1e7,'invalid coordinates')
        num=len(pos);sizes+=num
        require(sizes<=196605,'vertex budget exceeded')
        cap=262144 if large else 65535
        indices=unpack(j,b,m['indices'],'SCALAR',cap*3).reshape(-1) if 'indices' in m else np.arange(num)
        require(indices.dtype.kind in 'ui' and len(indices)%3==0 and indices.min()>=0 and indices.max()<num,'invalid triangle indices')
        triangles+=len(indices)//3
        require(triangles<=cap,'too many triangles, reduce to %d or fewer'%cap)
        mt=m.get('material',fallback);mat=pick(material,mt)
        mat.setdefault('name','Material_'+str(mt))
        pbr=mat.setdefault('pbrMetallicRoughness',{})
        tex=pbr.get('baseColorTexture',{})
        if tex:
            texture=pick(j['textures'],tex['index'])
            pick(j['images'],texture['source'])
            if 'sampler' in texture:pick(j['samplers'],texture['sampler'])
        col=np.array(pbr.get('baseColorFactor',[1]*4),float)
        require(col.shape==(4,) and np.all((col>=0)&(col<=1)),'invalid material factor')
        uv=diffuse_uv(j,b,a,tex,num)
        # Validate the complete streams and count their storage against
        # the input budget. Fit and shade only vertices reached by indices.
        colors=vertex_colour.read(j,b,a,num)
        used,local=np.unique(indices,return_inverse=True)
        local=local.reshape(-1,3)
        if normals is not None:
            n=np.zeros((len(used),3))
            if 'NORMAL' in a:
                authored=unpack(j,b,a['NORMAL'],'VEC3')
                require(len(authored)==num,'invalid normal count')
                n=authored[used].astype(float)
                if matrix is not None:n=n@np.linalg.inv(matrix[:3,:3])
            normals.append(n)
        paint.append(None if colors is None else colors[used])
        if static:
            require(not any(k.startswith(('JOINTS_','WEIGHTS_')) for k in a),'remove residual skinning data first')
            attrs.append((pos[used],local,uv[used],None,mt))
            continue
        w=np.zeros((num,len(names)))
        require('JOINTS_0' in a and 'WEIGHTS_0' in a and 'JOINTS_2' not in a,'expected 4 or 8 weights')
        for k in ('0','1'):
            if 'JOINTS_'+k not in a and 'WEIGHTS_'+k not in a:continue
            idx=unpack(j,b,a['JOINTS_'+k],'VEC4')
            wt=unpack(j,b,a['WEIGHTS_'+k],'VEC4').astype(float)
            require(len(idx)==len(wt)==num and idx.dtype.kind=='u' and idx.max()<len(remap) and (wt>=0).all(),'invalid skin weights')
            g=remap[idx]
            require(not np.any((g<0)&(wt>0)),'unmapped weighted joint')
            np.add.at(w,(np.arange(num)[:,None],np.maximum(g,0)),wt)
        w=w[used]
        totals=w.sum(1,keepdims=True)
        require(np.all((totals>1e-6)&(totals<2)),'missing or invalid weights')
        attrs.append((pos[used],local,uv[used],w/totals,mt))
    if static and garment:joints=None
    elif static:joints,attrs=auto_rig.estimate(attrs)
    return j,b,joints,attrs,paint,changes


def coordinates(pivots):
    # Use the dominant vertical axis and shoulder line, so slouch does not
    # rotate the floor. Set the pelvis above the origin before retargeting.
    up=pivots[4]-pivots[0]
    k=np.argmax(abs(up))
    require(1e-6<abs(up[k])<1e6 and abs(up[k])>.9*np.linalg.norm(up),'use an upright bind pose')
    z=np.eye(3)[k]*np.sign(up[k])
    x=pivots[5]-pivots[8]
    x=x-z*np.dot(z,x)
    require(np.linalg.norm(x)>abs(up[k])*.05,'invalid shoulders')
    x/=np.linalg.norm(x)
    basis=np.stack((x,np.cross(z,x),z),axis=1)
    height=abs(up[k])
    # Preserve input metres and undo common decimal unit conversions exactly.
    units=10.**round(np.log10(.60/height))
    if not .40<=height*units<=.9:units=.60/height
    p=(pivots-pivots[0])@basis*units
    require(np.max(abs(p))<3 and np.min(np.linalg.norm(p[:,None]-p[None,:],axis=-1)+np.eye(len(p)))>1e-4,
            'invalid or overlapping pivots')
    require(max(p[13,2],p[16,2])<-.15 and p[11,0]>p[14,0],'invalid leg orientation')
    return lambda v:(v-pivots[0])@basis*units


def align_arms(obj):
    # The native standing rest pose has the arms about 40 degrees from vertical.
    # Restore that angle around each shoulder before fitting the torso. Interpolate
    # rotations, not offsets, to preserve volume on shared sleeve/torso vertices.
    for start,side in ((5,1),(8,-1)):
        origin=obj.joints[start]
        d=obj.joints[start+1]-origin
        f=obj.joints[start+2]-obj.joints[start+1]
        angle=np.degrees(np.arctan2(side*d[0],-d[2]))
        if abs(angle-40)<1:continue
        if not (5<=angle<=110 and abs(d[1])<np.linalg.norm(d)*.45 and
                np.dot(d,f)>.78*np.linalg.norm(d)*np.linalg.norm(f)):
            raise ValueError('use a relaxed A or T bind pose with straight arms')
        theta=side*np.deg2rad(angle-40)
        c,s=np.cos(theta),np.sin(theta)
        R=np.array([[c,0,s],[0,1,0],[-s,0,c]])
        obj.joints[start+1:start+3]=(obj.joints[start+1:start+3]-origin)@R.T+origin
        influence=obj.w[:,start:start+3].sum(1)
        c=np.cos(theta*influence)
        s=np.sin(theta*influence)
        q=obj.v-origin
        obj.v[:,0]+=(c-1)*q[:,0]+s*q[:,2]
        obj.v[:,2]+=(c-1)*q[:,2]-s*q[:,0]


def smoothing_groups(inv,n):
    # Treat matching authored normals at a UV cut as a single smoothing
    # group. Recompute the directions after fitting. Keep hard edges split.
    lengths=np.linalg.norm(n,axis=1)
    valid=lengths>1e-6
    direction=n/np.maximum(lengths[:,None],1e-6)
    _,groups=np.unique(np.column_stack((inv,np.round(direction,4))),axis=0,return_inverse=True)
    groups=groups.ravel()
    groups[~valid]=len(inv)+np.flatnonzero(~valid)
    return groups


def prepare(path, overrides=None,static=False,large=False,scene=None,shapes=None,palette=None,editor=None,clothes=(),reference=None,legacy_layout=False,*,surfaces=None):
    from tools import wholechar as W
    from tools import vertex_colour
    digest=W.sha(path) if path.stat().st_size<=128<<20 else None
    normals=[]
    j,data,pivots,attrs,paint,changes=adapt(path,W.NAMES,overrides,static,large,scene,shapes,palette,editor,normals=normals)
    axes=coordinates(pivots)
    groups=[0]*len(attrs)
    if clothes:
        from tools.layers import dress
        data,changes['clothes']=dress(clothes,j,data,pivots,attrs,paint,axes,overrides,reference,groups,normals)
    materials=sorted(set(a[-1] for a in attrs))
    labels=[j['materials'][i]['name'] for i in materials]
    colours=None
    if surfaces is not None:
        require(not legacy_layout,'separate surfaces do not use the legacy layout')
        require(not any(c is not None and not np.all(c==1.) for c in paint),'vertex tint requires the atlas path')
    elif len(materials)>16 or any(c is not None and not np.all(c==1.) for c in paint):
        j['materials'],slots,colours=vertex_colour.layouts(j,attrs,paint)
    else:
        # Identical colour sources can share a tile. Keep material IDs in
        # labels and face metadata so future independent edits still work.
        unique,lookup={},{}
        table=[]
        for i in materials:
            m=j['materials'][i]
            p=m['pbrMetallicRoughness']
            key=i if legacy_layout else json.dumps([p.get('baseColorTexture'),p.get('baseColorFactor')],sort_keys=True)
            if key not in unique:
                unique[key]=len(table)
                table.append(m)
            lookup[i]=unique[key]
        j['materials']=table
        slots=np.array([lookup[a[-1]] for a in attrs])
    atlas=np.zeros((W.SIZE,W.SIZE,3),'u1')
    v=axes(np.vstack([a[0] for a in attrs]))
    require(np.max(abs(v))<5 and 0.6<np.ptp(v[:,2])<5,'mesh and skeleton do not share bind space')
    origin=np.array([0.,0.,v[:,2].min()])
    v-=origin
    count=skipped=0
    ids=[];faces=[]
    require(all(isinstance(m,str) and len(m)<=200 for m in labels),'invalid material name')
    for pos,tri,_,_,material in attrs:
        tri=tri.astype(int)+count
        edges=v[tri[:,1:]]-v[tri[:,:1]]
        keep=np.linalg.norm(np.cross(edges[:,0],edges[:,1]),axis=1)>1e-10
        skipped+=int((~keep).sum())
        ids.extend([labels[materials.index(material)]]*int(keep.sum()))
        faces.append(tri[keep])
        count+=len(pos)
    require(ids,'no usable triangles')
    credit=next((m.copy() for m in W.SOURCES.values() if m['sha256']==digest),
                dict(credit=j['asset'].get('copyright',''),sha256=digest,
                     license='Local input. Redistribution rights not established.',
                     modified='Retargeted, weighted, split and packed for offline evaluation.'))
    used,indices=np.unique(np.vstack(faces),return_inverse=True)
    obj=W.weld(v[used],indices.reshape(-1,3),[np.vstack([a[3] for a in attrs])[used]],
               axes(pivots)-origin,[np.zeros((len(used),2))],labels,ids,atlas,skipped,credit,
               np.repeat(groups,[len(a[0]) for a in attrs])[used] if clothes else None)
    require(len(obj.faces)>0,'no usable triangles after welding')
    require(large or len(obj.v)<=65535,'more than 65535 distinct positions')
    obj.segmented=large
    obj.normal_groups=smoothing_groups(obj.inv,np.vstack(normals)[used])
    if surfaces is None:
        vertex_colour.render(obj,j,data,attrs,slots,paint,colours,used,legacy_layout)
    else:
        surfaces(obj,j,data,attrs,used)
    obj.custom=True
    if len(j.get('scenes',[]))>1:obj.credit['scene']=j.get('scene',0)
    obj.credit.update(changes)
    obj.credit['rig_source']='Estimated from geometry' if static else 'Authored skin'
    if static:
        from tools.auto_rig import shoulder_blend,share_short_edges
        smooth=shoulder_blend(obj)
        smooth(.018)
    align_arms(obj)
    if static:
        smooth(.008)
        share_short_edges(obj)
    return obj
