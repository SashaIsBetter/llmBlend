"""Compare new-process startup plus independent mesh construction. No installed settings or files changed."""
from pathlib import Path
import json, statistics, subprocess, time
ROOT=Path(__file__).resolve().parents[1]
BLENDER=Path(r"C:\Program Files\Blender Foundation\Blender 5.2\blender.exe")
script="""
import bpy
scene=bpy.context.scene
collection=bpy.data.collections.new('Boxes')
scene.collection.children.link(collection)
points=[(-.5,-.5,-.5),(.5,-.5,-.5),(.5,.5,-.5),(-.5,.5,-.5),(-.5,-.5,.5),(.5,-.5,.5),(.5,.5,.5),(-.5,.5,.5)]
faces=[(0,2,1),(0,3,2),(4,5,6),(4,6,7),(0,1,5),(0,5,4),(1,2,6),(1,6,5),(2,3,7),(2,7,6),(3,0,4),(3,4,7)]
for i in range(1000):
    mesh=bpy.data.meshes.new(str(i))
    mesh.from_pydata(points,[],faces)
    ob=bpy.data.objects.new(str(i),mesh)
    collection.objects.link(ob)
    ob.location=(i%10,i//10%10,i//100)
bpy.context.view_layer.update()
print('triangles',sum(len(ob.data.polygons) for ob in collection.objects))
"""
payload=json.dumps(dict(op="check",args={},scene=dict(version=1,materials={},objects={
    str(i):dict(kind="box",position=[i%10,i//10%10,i//100]) for i in range(1000)})))+"\n"
def measure(blender):
    command=([str(BLENDER),"-b","--factory-startup","--disable-autoexec","--python-exit-code","1","--python-expr",script]
        if blender else [str(ROOT/"app/engine.exe")])
    start=time.perf_counter()
    out=subprocess.run(command,input="" if blender else payload,text=True,capture_output=True,check=True,timeout=60)
    elapsed=(time.perf_counter()-start)*1000
    if blender:
        assert "triangles 12000" in out.stdout
    else:
        assert sum(o["triangles"] for o in json.loads(out.stdout)["ok"].values())==12000
    return round(elapsed,2)
data={"llmBlend engine":[], "Blender 5.2":[]}
for i in range(6):
    for key in list(data)[::1 if i%2 else -1]:
        t=measure(key.startswith("Blender"))
        if i: data[key].append(t)
for key,values in data.items():
    print(key,values,"median ms",statistics.median(values))
for folder in [ROOT/"app",BLENDER.parent]:
    print(folder,sum(p.stat().st_size for p in folder.rglob("*") if p.is_file()),"bytes")
