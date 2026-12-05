"""Portable pose tests; Windows OpenGL integration test when the plugin is built."""
from pathlib import Path
import os,subprocess,tempfile,sys,shutil,json,struct,copy
plugin=Path(__file__).resolve().parents[1]
root=plugin.parents[2]
env=dict(os.environ,PATH=str(root)+os.pathsep+os.environ.get('PATH',''))
with tempfile.TemporaryDirectory(prefix='Appeal_Actor_') as temp:
 temp=Path(temp)
 fixture=plugin/'Tests/Fixtures/Fixture.glb'
 exe=temp/('pose.exe' if os.name=='nt' else 'pose')
 subprocess.run(['g++','-std=c++17','-Wall','-Wextra',str(plugin/'Tests/Actor_Tests.cpp'),str(plugin/'src/Actor.cpp'),'-o',str(exe)],check=True)
 subprocess.run([str(exe),str(fixture)],check=True,env=env)
 # Mutate copies only; preserve the analytical fixture and authored assets.
 raw=fixture.read_bytes();length=struct.unpack_from('<I',raw,12)[0]
 document=json.loads(raw[20:20+length]);binary=raw[20+length:]
 def malformed(label, mutate):
  doc=copy.deepcopy(document); mutate(doc)
  payload=json.dumps(doc,separators=(',',':')).encode();payload+=b' '*((-len(payload))%4)
  path=temp/(label+'.glb')
  path.write_bytes(struct.pack('<III',0x46546c67,2,20+len(payload)+len(binary))+struct.pack('<II',len(payload),0x4e4f534a)+payload+binary)
  subprocess.run([str(exe),str(path),'reject'],check=True,env=env)
 malformed('morph_type',lambda d:d['accessors'][d['meshes'][0]['primitives'][0]['targets'][0]['POSITION']].update(type='SCALAR'))
 malformed('zero_rotation',lambda d:d['nodes'][0].update(rotation=[0,0,0,0]))
 malformed('matrix_animation',lambda d:d['nodes'][1].update(matrix=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]))
 malformed('short_output',lambda d:d['accessors'][d['animations'][0]['samplers'][0]['output']].update(count=1))
 # Duplicate keys remain structurally valid glTF but are invalid animation data.
 bad=temp/'duplicate_times.glb';data=bytearray(raw)
 accessor=document['accessors'][document['animations'][0]['samplers'][0]['input']]
 view=document['bufferViews'][accessor['bufferView']]
 offset=28+length+view.get('byteOffset',0)+accessor.get('byteOffset',0)
 struct.pack_into('<f',data,offset+4,0)
 bad.write_bytes(data)
 subprocess.run([str(exe),str(bad),'reject'],check=True,env=env)
 if os.name=='nt':
  deps=plugin/'.deps/windows-x64';exe=temp/'render.exe'
  subprocess.run(['g++','-std=c++17','-I'+str(deps/'include'),str(plugin/'Tests/Actor_Render_Tests.cpp'),'-L'+str(deps/'lib'),'-lSDL2','-lopengl32','-o',str(exe)],check=True)
  resources=temp/'Resources';meshes=resources/'Graphics/Meshes';meshes.mkdir(parents=True)
  for path in fixture.parent.glob('*.glb'):shutil.copy2(path,meshes/path.name)
  subprocess.run([str(exe),str(plugin/(plugin.name+'.dll')),str(resources)],check=True,cwd=root,env=env,timeout=30)
 else:print('GPU rendering not exercised by this runner on this platform.')
