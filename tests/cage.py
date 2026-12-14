"""MCP integration, isolated from the active project."""
from modeling import *
import base64,json
cube=dict(id="Cube",unit="mm",vertices=[[-10,-10,-10],[10,-10,-10],[10,10,-10],[-10,10,-10],[-10,-10,10],[10,-10,10],[10,10,10],[-10,10,10]],faces=[[3,2,1,0],[4,5,6,7],[0,1,5,4],[1,2,6,5],[2,3,7,6],[3,0,4,7]])

def run(c):
    f=c.call
    f("project.create",name="Cage")
    obj="\n".join("v "+" ".join(map(str,p)) for p in cube["vertices"])+"\n"+"\n".join("f "+" ".join(str(i+1) for i in face) for face in cube["faces"])
    f("poly.import_obj",id="Cube",text=obj,unit="mm")
    import struct,hashlib
    stl=f("project.export",format="stl")
    b=Path(stl["path"]).read_bytes()
    assert len(b)==84+50*12 and struct.unpack_from("<I",b,80)[0]==12
    assert max(abs(x) for x in struct.unpack_from("<9f",b,96))==10
    def poly(**kw):return f("poly.inspect",id="Cube",unit="mm",**kw)
    def edit(mode,**kw):return f("poly.edit",id="Cube",unit="mm",mode=mode,fingerprint=poly(level=0)["fingerprint"],**kw)
    def level(l):return f("multires.configure",id="Cube",level=l)
    def geo():return f("geometry.topology",id="Cube",unit="mm")
    def uv(**kw):return f("uv.inspect",id="Cube",strict=True,**kw)
    def details(**kw):return f("multires.inspect",id="Cube",unit="mm",**kw)
    assert poly()["quads"]==6
    near(c.measure("Cube","mm")["volume"],8000)
    proposals=f("agent.retopology",id="Cube",new_id="Trial",unit="mm",targets=[8,12],tolerance=.001,min_quad_ratio=1)
    assert proposals["pass"] and len(proposals["attempts"])==2,proposals
    assert "Trial" not in f("scene.list_objects")
    f("project.batch",**proposals["batch"])
    assert f("poly.inspect",id="Trial",unit="mm")["quads"]==6
    plans=f("agent.unwrap",id="Trial",name="Seams",resolution=256,max_stretch=1.01)
    assert plans["pass"] and len(plans["attempts"])==7
    f("project.batch",**plans["batch"])
    assert f("uv.inspect",id="Trial",strict=True)["pass"]
    f("scene.delete_object",id="Trial")
    edit("move",mirror="x",moves=[dict(index=0,position=[-11,-10,-10])])
    near(poly()["vertices"][1][0],11)
    f("project.undo")
    f("poly.create",id="Two",unit="mm",vertices=cube["vertices"]+[[x,y,z+40] for x,y,z in cube["vertices"]],faces=cube["faces"]+[[i+8 for i in face] for face in cube["faces"]])
    sig=f("poly.inspect",id="Two",unit="mm")["fingerprint"]
    f("poly.edit",id="Two",unit="mm",mode="bridge",face=1,other_face=6,fingerprint=sig)
    near(c.measure("Two","mm")["volume"],24000)
    f("scene.delete_object",id="Two")
    assert len(f("poly.loop",id="Cube",edge=[0,1])["edges"])==4
    for mode,kw in [("loop_cut",dict(edge=[0,1],fraction=.3)),("extrude",dict(face=1,distance=4,inset=.2)),("inset",dict(face=1,inset=.2)),("collapse",dict(edge=[0,1])),("triangulate",dict(face=0))]:
        edit(mode,**kw)
        assert geo()["closed_oriented"]
        if mode=="loop_cut":assert poly()["quads"]==10
        f("project.undo")
    edit("split",face=1,edge=[4,6])
    assert poly()["triangles"]==2
    edit("dissolve",edge=[4,6])
    assert poly()["quads"]==6
    f("retopo.create",id="Cube",new_id="Retopo",unit="mm",target=12)
    sig=f("poly.inspect",id="Retopo",unit="mm",min_quad_ratio=1)
    assert sig["pass"]
    f("retopo.relax",id="Retopo",tool="Cube",fingerprint=sig["fingerprint"],pins=[0],strength=0)
    assert f("geometry.deviation",id="Cube",other="Retopo",unit="mm",bounded=True,tolerance=1e-7)["pass"]
    f("precision.create",id="Sphere",unit="mm",kind="sphere",diameter=20,chord_error=.1)
    f("retopo.create",id="Sphere",new_id="Quads",unit="mm",angle=0,all_quads=True)
    assert f("poly.inspect",id="Quads",unit="mm")["quad_ratio"]==1
    level(4)
    high=poly()
    assert high["quads"]==1536 and high["vertex_count"]==1538
    f("multires.sculpt",id="Cube",fingerprint=high["fingerprint"],unit="mm",name="Relief",
      strokes=[dict(mode="inflate",path=[[0,0,8]],radius=4,strength=.04)],max_displacement=.2)
    first=poly()["fingerprint"]
    assert details(name="Relief")["deltas"]
    level(1)
    assert not details()["layers"][0]["active"]
    level(4)
    assert poly()["fingerprint"]==first
    deny(edit,"loop_cut",edge=[0,1])
    f("multires.layer",id="Cube",name="Relief",opacity=0)
    assert poly()["fingerprint"]==high["fingerprint"]
    f("multires.layer",id="Cube",name="Relief",opacity=1)
    f("multires.smooth",id="Cube",unit="mm",fingerprint=first,name="Smooth",center=[0,0,8],radius=6,strength=.3,iterations=8,backend="gpu" if "--gpu" in sys.argv else "auto",verify=True,tolerance=1e-9)
    print(details()["layers"][-1]["report"])
    assert geo()["closed_oriented"]
    f("multires.layer",id="Cube",name="Smooth",remove=True)
    assert first==poly()["fingerprint"]
    level(0)
    f("uv.atlas",id="Cube",name="Main",fingerprint=geo()["fingerprint"],resolution=512,padding=4)
    projection=f("uv.project",id="Cube",unit="mm",points=[[0,0,11],[0,0,10]],tolerance=.5)
    near(projection["max_distance"],1)
    assert not projection["pass"]
    near(sum(projection["samples"][0]["barycentric"]),1)
    layout=uv()
    assert layout["clean"] and layout["charts"]==6,layout
    assert f("uv.inspect",id="Cube",min_density=1e6)["pass"]==False
    data=layout["items"]
    edits=[dict(face=1,corner=i,uv=pt) for i,pt in enumerate(data[0]["uv"])]
    args=dict(id="Cube",name="Main",fingerprint=layout["fingerprint"],changes=edits)
    request=dict(steps=[step("uv.edit",**args)],inspect=[step("uv.inspect",id="Cube",strict=True)])
    probe=f("project.preview",**request)
    assert not probe["pass"] and probe["inspections"][0]["overlap_pairs"]>=1
    deny(f,"project.batch",**request)
    assert uv()["fingerprint"]==layout["fingerprint"]
    f("uv.pack",id="Cube",name="Main",fingerprint=layout["fingerprint"],density=2000,tile=1012)
    near(uv()["min_density"],2000)
    deny(f,"uv.edit",**args)
    seam=f("geometry.edges",id="Cube",unit="mm")["items"][0]["vertices"]
    f("uv.atlas",id="Cube",name="Alt",fingerprint=geo()["fingerprint"],seams=[seam])
    assert len(uv()["sets"])==2
    f("uv.select",id="Cube",name="Main")
    for mode in ("normal","position","chart"):
        png=f("uv.bake",id="Cube",mode=mode,resolution=256)
        assert png["covered_pixels"] and base64.b64decode(png["png_base64"]).startswith(b"\x89PNG")
    mark=dict(path=[[1.15,1.15],[1.18,1.18]],color="#f08429",radius=12,hardness=.7)
    f("uv.paint",id="Cube",name="Main",fingerprint=uv()["fingerprint"],marks=[mark])
    assert uv()["marks"]==[mark]
    assert len(base64.b64decode(f("uv.bake",id="Cube",mode="paint")["png_base64"]))>100
    deny(f,"uv.pack",id="Cube",name="Main",fingerprint=uv()["fingerprint"])
    out=Path(f("project.export")["path"]).read_text()
    assert out.count("\nvt ")==36
    glb=f("project.export",format="glb",resolution=128)
    blob=Path(glb["path"]).read_bytes()
    assert hashlib.sha256(blob).hexdigest()==glb["sha256"]
    magic,version,size,length=struct.unpack_from("<4sIII",blob)
    assert magic==b"glTF" and version==2 and size==len(blob)
    gltf=json.loads(blob[20:20+length])
    view=gltf["bufferViews"][gltf["images"][0]["bufferView"]]
    off=28+length+view["byteOffset"]
    assert blob[off:off+4]==b"\x89PNG" and glb["textures"]==1
    f("project.save",name="Cage")
    f("project.open",name="Cage")
    assert uv()["pass"] and uv()["tile"]==1012
    deny(level,4)
    for name in ("Main","Alt"):f("uv.select",id="Cube",name=name,remove=True)
    level(4)
    assert first==poly()["fingerprint"]
    f("material.create",id="Test",color="#000000")
    nodes=dict(a=dict(type="value",value=[1,0,0]),b=dict(type="value",value=[0,0,1]),w=dict(type="value",value=.25),blend=dict(type="mix",a="a",b="b",factor="w"))
    f("material.graph",id="Test",nodes=nodes,outputs=dict(color="blend",metallic="w"))
    sample=f("material.sample",id="Test",points=[dict(position=[0,0,0])])["samples"][0]
    assert sample["color"]==[.75,0,.25] and sample["metallic"]==.25
    deny(f,"material.graph",id="Test",nodes=dict(bad=dict(type="sin",a="bad")),outputs=dict(color="bad"))
    f("scene.modify",id="Cube",material="Test")
    f("light.rig",lights=[dict(type="point",position=[0,0,.05],power=.002)])
    f("render.set_camera",eye=[0,-.1,.05],target=[0,0,0],ortho_width=.03)
    for kind in ("roughness","metallic","emission","albedo","beauty"):
        assert Path(f("render.image",width=48,height=48,samples=1,**{"pass":kind})["path"]).exists()
    f("render.set_camera",eye=[0,-.1,.05],target=[0,0,0],aperture=.002,focus_distance=.11)
    f("render.image",width=48,height=48,samples=2)
    print("PASS polygon, retopology, multires, smoothing, UV inspection, overlap rejection, baking, export and persistence")

if __name__=="__main__":
    folder=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/"app"
    with tempfile.TemporaryDirectory(dir=ROOT/"build") as temp:
        exe=Path(temp)/("app/llmblend" if sys.platform=="darwin" else "app/llmblend.exe")
        shutil.copytree(folder,exe.parent)
        try:
            with Client(exe) as c:run(c)
        finally:
            subprocess.run([exe,"runtime.stop"],check=True)
            time.sleep(.3)
