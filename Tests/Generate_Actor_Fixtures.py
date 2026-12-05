"""Generate original CC0 low-poly actor examples and deterministic GLB test data."""
import json,struct,math
from pathlib import Path
class GLB:
 def __init__(self):self.blob=bytearray();self.doc={'asset':{'version':'2.0','generator':'Appeal original actor fixture generator'},'buffers':[{}],'bufferViews':[],'accessors':[]}
 def accessor(self,values,kind,component=5126):
  width={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4,'MAT4':16}[kind];flat=[x for row in values for x in (row if isinstance(row,(tuple,list)) else [row])]
  while len(self.blob)%4:self.blob.append(0)
  start=len(self.blob);self.blob.extend(struct.pack('<'+('f' if component==5126 else 'H')*len(flat),*flat));view=len(self.doc['bufferViews']);self.doc['bufferViews'].append({'buffer':0,'byteOffset':start,'byteLength':len(self.blob)-start})
  a={'bufferView':view,'componentType':component,'count':len(flat)//width,'type':kind}
  if kind=='VEC3':a.update(min=[min(flat[k::3]) for k in range(3)],max=[max(flat[k::3]) for k in range(3)])
  self.doc['accessors'].append(a);return len(self.doc['accessors'])-1
 def write(self,path):
  self.doc['buffers'][0]['byteLength']=len(self.blob);j=json.dumps(self.doc,separators=(',',':')).encode();j+=b' '*((-len(j))%4);b=bytes(self.blob);b+=b'\0'*((-len(b))%4)
  path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(struct.pack('<III',0x46546c67,2,12+8+len(j)+8+len(b))+struct.pack('<II',len(j),0x4e4f534a)+j+struct.pack('<II',len(b),0x004e4942)+b)
def inverse(x,y,z):return [1,0,0,0,0,1,0,0,0,0,1,0,-x,-y,-z,1]
def fixture(path):
 g=GLB();a=g.accessor
 p=a([[-.8,-.5,0],[.0,-.5,0],[-.4,.5,0]],'VEC3');n=a([[0,0,1]]*3,'VEC3');j=a([[0,1,0,0]]*3,'VEC4',5123);w=a([[.25,.25,0,0]]*3,'VEC4');m=a([[.2,0,0]]*3,'VEC3')
 ib=a([inverse(.25,0,0),inverse(.25,0,0)],'MAT4');t=a([0,1,2],'SCALAR');out=a([[0,0,0],[1,0,0],[0,0,0]],'VEC3');q=a([[0,0,0,1],[0,0,math.sqrt(.5),math.sqrt(.5)],[0,0,0,1]],'VEC4')
 g.doc.update(nodes=[{'name':'Root','translation':[.25,0,0],'children':[1]},{'name':'Hand'},{'name':'Mesh','mesh':0,'skin':0}],skins=[{'joints':[0,1],'inverseBindMatrices':ib}],meshes=[{'name':'Test','weights':[0],'extras':{'targetNames':['Wide']},'primitives':[{'attributes':{'POSITION':p,'NORMAL':n,'JOINTS_0':j,'WEIGHTS_0':w},'targets':[{'POSITION':m}],'material':0}]}],materials=[{'name':'Body','pbrMetallicRoughness':{'baseColorFactor':[.1,.9,.2,1]}}],scenes=[{'nodes':[0,2]}],scene=0,animations=[{'name':'Move','samplers':[{'input':t,'output':out,'interpolation':'LINEAR'}],'channels':[{'sampler':0,'target':{'node':1,'path':'translation'}}]},{'name':'Turn','samplers':[{'input':t,'output':q}],'channels':[{'sampler':0,'target':{'node':1,'path':'rotation'}}]}]);
 cubic_times=a([0,1],'SCALAR');cubic=a([[0,0,0],[0,0,0],[1,0,0],[1,0,0],[1,0,0],[0,0,0]],'VEC3');morph_values=a([0,1,0],'SCALAR')
 g.doc['animations'] += [
  {'name':'Step','samplers':[{'input':t,'output':out,'interpolation':'STEP'}],'channels':[{'sampler':0,'target':{'node':1,'path':'translation'}}]},
  {'name':'Cubic','samplers':[{'input':cubic_times,'output':cubic,'interpolation':'CUBICSPLINE'}],'channels':[{'sampler':0,'target':{'node':1,'path':'translation'}}]},
  {'name':'Morph','samplers':[{'input':t,'output':morph_values}],'channels':[{'sampler':0,'target':{'node':2,'path':'weights'}}]}
 ];g.write(path)
def human(path,female=False):
 g=GLB();a=g.accessor
 # Shared skeleton and UV convention; stylized rigid segment deformation.
 joints=[('Hips',(0,.9,0),None),('Chest',(0,1.3,0),0),('Head',(0,1.7,0),1),('Left_UpperArm',(-.3,1.4,0),1),('Left_Hand',(-.6,1.2,0),3),('Right_UpperArm',(.3,1.4,0),1),('Right_Hand',(.6,1.2,0),5),('Left_UpperLeg',(-.14,.8,0),0),('Left_Foot',(-.14,.2,0),7),('Right_UpperLeg',(.14,.8,0),0),('Right_Foot',(.14,.2,0),9)]
 nodes=[]
 for name,pos,parent in joints:
  base=joints[parent][1] if parent is not None else (0,0,0);nodes.append({'name':name,'translation':[pos[k]-base[k] for k in range(3)]})
 for i,(_,_,parent) in enumerate(joints):
  if parent is not None:nodes[parent].setdefault('children',[]).append(i)
 positions=[];normals=[];uv=[];bone=[];weights=[];delta=[];indices=[]
 def box(center,size,joint):
  faces=[((0,0,1),[(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)]),((0,0,-1),[(1,-1,-1),(-1,-1,-1),(-1,1,-1),(1,1,-1)]),((1,0,0),[(1,-1,1),(1,-1,-1),(1,1,-1),(1,1,1)]),((-1,0,0),[(-1,-1,-1),(-1,-1,1),(-1,1,1),(-1,1,-1)]),((0,1,0),[(-1,1,1),(1,1,1),(1,1,-1),(-1,1,-1)]),((0,-1,0),[(-1,-1,-1),(1,-1,-1),(1,-1,1),(-1,-1,1)])]
  for normal,corners in faces:
   start=len(positions)
   for v,tex in zip(corners,[(0,0),(1,0),(1,1),(0,1)]):
    p=[center[k]+v[k]*size[k]/2 for k in range(3)];positions.append(p);normals.append(normal);uv.append(tex);bone.append([joint,0,0,0]);weights.append([1,0,0,0]);delta.append([p[0]*.3 if joint==1 else 0,0,0])
   indices.extend(start+k for k in [0,1,2,0,2,3])
 box((0,1.2,0),(.42 if female else .5,.55,.23),1);box((0,.9,0),(.36 if female else .32,.25,.22),0);box((0,1.68,0),(.26,.32,.26),2)
 for side,upper,hand,leg,foot in [(-1,3,4,7,8),(1,5,6,9,10)]:
  box((side*.36,1.3,0),(.16,.32,.17),upper);box((side*.56,1.12,0),(.15,.3,.15),hand);box((side*.14,.64,0),(.19,.45,.2),leg);box((side*.14,.27,0),(.17,.38,.18),foot);box((side*.14,.08,.06),(.18,.16,.32),foot)
 attrs={'POSITION':a(positions,'VEC3'),'NORMAL':a(normals,'VEC3'),'TEXCOORD_0':a(uv,'VEC2'),'JOINTS_0':a(bone,'VEC4',5123),'WEIGHTS_0':a(weights,'VEC4')};idx=a(indices,'SCALAR',5123);morph=a(delta,'VEC3');ib=a([inverse(*p) for _,p,_ in joints],'MAT4');times=a([0,.5,1,1.5,2],'SCALAR')
 rotations=a([[0,0,math.sin(t/2),math.cos(t/2)] for t in [0,-.8,-1.5,-.8,0]],'VEC4');idle=a([[0,0,math.sin(t/2),math.cos(t/2)] for t in [0,.03,0,-.03,0]],'VEC4')
 nodes.append({'name':'Body','mesh':0,'skin':0});g.doc.update(nodes=nodes,skins=[{'joints':list(range(len(joints))),'inverseBindMatrices':ib,'skeleton':0}],meshes=[{'name':'Female_Base' if female else 'Male_Base','weights':[0],'extras':{'targetNames':['Shoulder_Width']},'primitives':[{'attributes':attrs,'indices':idx,'material':0,'targets':[{'POSITION':morph}]}]}],materials=[{'name':'Body','pbrMetallicRoughness':{'baseColorFactor':[.65,.5,.35,1],'metallicFactor':0,'roughnessFactor':1}}],scenes=[{'nodes':[0,len(nodes)-1]}],scene=0,animations=[{'name':'Idle','samplers':[{'input':times,'output':idle}],'channels':[{'sampler':0,'target':{'node':1,'path':'rotation'}}]},{'name':'Wave','samplers':[{'input':times,'output':rotations}],'channels':[{'sampler':0,'target':{'node':5,'path':'rotation'}}]}]);g.write(path)
if __name__=='__main__':
 import sys
 target=Path(sys.argv[1]);fixture(target/'Fixture.glb');human(target/'Male_Base.glb');human(target/'Female_Base.glb',True)
