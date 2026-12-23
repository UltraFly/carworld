"""Generate a small solid in each interchange format and run the importer."""
from pathlib import Path
import tempfile, json, struct, base64, os, subprocess, sys

points = [(0,0,0),(1,0,0),(0,1,0),(0,0,1)]
faces = [(0,2,1),(0,1,3),(1,2,3),(2,0,3)]
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory)
    obj = path/'solid.obj'
    # Single-colour diffuse PNG, carried as a sidecar and embedded in GLB.
    import zlib
    def chunk(tag, data):
        return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data))
    png = (b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',1,1,8,2,0,0,0))
           +chunk(b'IDAT',zlib.compress(bytes([0,208,40,80])))+chunk(b'IEND',b''))
    (path/'paint.png').write_bytes(png)
    (path/'solid.mtl').write_text('newmtl paint\nKd 1 1 1\nmap_Kd paint.png\n')
    obj.write_text('mtllib solid.mtl\nvt 0.5 0.5\nusemtl paint\n'+''.join('v %d %d %d\n' % p for p in points) +
                   ''.join('f %d/1 %d/1 %d/1\n' % tuple(i+1 for i in f) for f in faces))
    raw = b''.join(struct.pack('<fff', *points[i]) for f in faces for i in f)
    doc = dict(asset={"version":"2.0"}, scenes=[{"nodes":[0]}], scene=0,
               nodes=[{"mesh":0}], meshes=[{"primitives":[{"attributes":{"POSITION":0}}]}],
               buffers=[{"byteLength":len(raw)}],
               bufferViews=[{"buffer":0, "byteLength":len(raw)}],
               accessors=[dict(bufferView=0, componentType=5126, count=12, type="VEC3",
                               min=[0,0,0], max=[1,1,1])])
    doc['meshes'][0]['primitives'][0].update(material=0, attributes={"POSITION":0,"TEXCOORD_0":1})
    doc['materials']=[{"pbrMetallicRoughness":{"baseColorTexture":{"index":0}}}]
    doc['textures']=[{"source":0}]
    doc['images']=[{"bufferView":2,"mimeType":"image/png"}]
    doc['bufferViews'].append(dict(buffer=0,byteOffset=len(raw),byteLength=96))
    doc['accessors'].append(dict(bufferView=1,componentType=5126,count=12,type='VEC2'))
    raw+=struct.pack('<ff',.5,.5)*12
    doc['bufferViews'].append(dict(buffer=0,byteOffset=len(raw),byteLength=len(png)))
    raw+=png+b'\0'*(-len(png)%4)
    doc['buffers'][0]['byteLength']=len(raw)
    header=json.dumps(doc).encode()
    header+=b' '*(-len(header)%4)
    glb=path/'solid.glb'
    glb.write_bytes(struct.pack('<4sIII4s',b'glTF',2,28+len(header)+len(raw),
                                len(header),b'JSON')+header+struct.pack('<I4s',len(raw),b'BIN\0')+raw)
    doc['buffers'][0]['uri']='data:application/octet-stream;base64,'+base64.b64encode(raw).decode()
    doc['images']=[{"uri":"paint.png"}]
    gltf=path/'solid.gltf'
    gltf.write_text(json.dumps(doc))
    subprocess.run([sys.argv[1],'--test',obj,gltf,glb],check=True,
                   env={**os.environ,'QT_QPA_PLATFORM':'offscreen'})
