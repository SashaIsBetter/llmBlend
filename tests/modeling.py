"""End-to-end modeling tests. Uses the shipped MCP executable and a disposable project root."""
from pathlib import Path
import math,shutil,subprocess,sys,tempfile,time
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"python"))
from llmblend import Client
from rill import build

def step(op,**args):
    return dict(op=op,args=args)

def near(x,y,t=1e-7):
    assert abs(x-y)<t,(x,y)

def deny(action,*args,**kwargs):
    try:
        action(*args,**kwargs)
    except ValueError as err:
        return str(err)
    raise AssertionError("expected failure")

def exercise(c):
    f=c.call
    assert len(c.tools)>=94
    def topo(id):
        result=f("geometry.topology",id=id,unit="mm")
        assert result["closed_oriented"],result
        return result
    def preview(op,id="Block",**args):
        return f("project.preview",steps=[step(op,id=id,**args)],unit="mm",
                 inspect=[step("geometry.topology",id=id,unit="mm")])
    f("project.create",name="Test")
    f("precision.create",id="Block",kind="box",unit="mm",size=[20,20,4])
    faces=f("geometry.faces",id="Block",unit="mm",direction=[0,0,1],angle=1)
    assert len(faces["items"])==2
    edges=f("geometry.edges",id="Block",unit="mm",min_angle=60)
    assert len(edges["items"])==12
    sig=faces["fingerprint"]
    assert sig==edges["fingerprint"]==topo("Block")["fingerprint"]
    i,j=edges["items"][0]["vertices"]
    slide=preview("geometry.slide",fingerprint=sig,moves=[dict(index=i,toward=j,fraction=.25)])
    assert slide["inspections"][0]["fingerprint"]!=sig
    f("geometry.region",id="Block",unit="mm",faces=[v["index"] for v in faces["items"]],fingerprint=sig,inset=.2,distance=2)
    near(c.measure("Block","mm")["volume"],20*20*4+16*16*2)
    before=f("project.inspect")
    reason=deny(f,"geometry.region",id="Block",unit="mm",faces=[3],fingerprint=sig,distance=2)
    assert before==f("project.inspect"),"Rejected edit changed the project"
    assert "stale" in reason,reason
    f("geometry.bake",id="Block",new_id="Baked")
    d=f("geometry.deviation",id="Block",other="Baked",unit="mm",tolerance=1e-8)
    assert d["pass"]
    assert f("geometry.deviation",id="Block",other="Baked",unit="mm",bounded=True,tolerance=1e-8)["status"]=="within_bound"
    saved=f("project.inspect")
    cut=step("geometry.trim",id="Block",axis=[0,0,1],unit="mm",offset=1)
    qa=step("geometry.deviation",id="Block",other="Baked",unit="mm",tolerance=.01)
    report=f("project.preview",steps=[cut],inspect=[qa])
    assert not report["pass"] and report["inspections"][0]["sampled_max"]>=3
    deny(f,"project.batch",steps=[cut],inspect=[qa])
    assert f("project.inspect")==saved
    f("geometry.split",id="Baked",new_id="Bottom",unit="mm",axis=[0,0,1],offset=1)
    near(c.measure("Bottom","mm")["volume"]+c.measure("Baked","mm")["volume"],2112)
    f("project.undo")
    f("modifier.update",id="Block",index=0,patch=dict(disabled=True))
    assert topo("Block")["fingerprint"]==sig
    f("modifier.update",id="Block",index=0,patch=dict(disabled=False))
    deny(f,"modifier.update",id="Block",index=0,patch=dict(typo=99))
    f("modifier.remove",id="Block",index=0)
    f("geometry.subdivide",id="Block",factor=2)
    assert topo("Block")["triangles"]==48
    refined=step("precision.create",id="Plain",kind="box",unit="mm",size=[20,20,4])
    def bound(depth):
        return f("project.preview",steps=[refined],inspect=[step("geometry.deviation",id="Plain",other="Block",unit="mm",tolerance=1e-7,bounded=True,depth=depth)])
    unresolved=bound(0)
    assert not unresolved["pass"] and unresolved["inspections"][0]["status"]=="unresolved"
    resolved=bound(2)
    assert resolved["pass"] and resolved["inspections"][0]["upper_bound"]<1e-7,resolved["inspections"]
    f("geometry.deform",id="Block",unit="mm",mode="twist",amount=5,span=8)
    f("modifier.move",id="Block",index=1,to=0)
    assert f("modifier.inspect",id="Block")["evaluation"]["modifiers"][0]["type"]=="deform"
    for mode,amt in [("bend",2),("taper",.1),("displace",.02),("shear",.5),("wave",.1)]:
        assert preview("geometry.deform",unit="mm",mode=mode,amount=amt,span=20,seed=5)["inspections"][0]["closed_oriented"]
    assert preview("geometry.lattice",unit="mm",offsets=[[0,0,1]]*8)["inspections"][0]["closed_oriented"]
    assert preview("geometry.shrinkwrap",unit="mm",tool="Baked",strength=.05)["inspections"][0]["closed_oriented"]
    f("precision.create",id="Clay",kind="sphere",diameter=20,chord_error=.07,unit="mm")
    initial=topo("Clay")
    f("sculpt.adaptive",id="Clay",center=[0,0,10],unit="mm",radius=3,length=.45,levels=2)
    assert topo("Clay")["vertices"]>initial["vertices"]
    samples=f("sculpt.inspect",id="Clay",unit="mm",center=[0,0,10],radius=1,count=10)
    assert samples["items"] and samples["items"][0]["valence"]>=3
    s=dict(path=[[0,0,10],[.4,0,10]],pressure=[1,.5],strength=.006,radius=3,direction=[0,0,1],delta=[.05,0,.01],angle=4)
    for mode in ["draw","inflate","clay","clay_strips","blob","detail","grab","snake_hook","elastic","pose","layer","smooth","pinch","crease","flatten","scrape"]:
        sample=dict(s,mode=mode)
        if mode=="scrape": sample["path"]=[[0,0,9.8],[.4,0,9.8]]
        result=preview("sculpt.layer","Clay",unit="mm",name="test",require_effect=True,strokes=[sample])
        assert result["inspections"][0]["closed_oriented"]
    f("sculpt.layer",id="Clay",name="test",unit="mm",strokes=[
        dict(mode="mask",path=[[0,0,10]],radius=.7,strength=1,falloff="constant"),
        dict(mode="draw",path=[[1,0,10]],direction=[0,0,1],radius=2,strength=.04,symmetry="x")])
    layer=f("modifier.inspect",id="Clay")["evaluation"]["modifiers"][-1]
    assert layer["masked"]>0 and layer["moved"]>0 and layer["normal_reversals"]==0
    f("sculpt.stroke",id="Clay",action="replace",index=1,stroke_index=1,stroke=dict(s,mode="draw"))
    deny(f,"modifier.update",id="Clay",index=1,patch=dict(max_displacement=1e-8))
    deny(f,"modifier.update",id="Clay",index=1,patch=dict(opacity="zero"))
    f("procedural.create",id="GraphClay",unit="mm",nodes=dict(
        ball=dict(type="sphere",args=dict(radius=10,segments=32)),
        mark=dict(type="sculpt",input="ball",args=dict(strokes=[dict(s,mode="draw")]))),output="mark")
    assert f("procedural.inspect",id="GraphClay")["evaluation"]["graph"]["nodes"]["mark"]["unit"]=="mm"
    deny(f,"sculpt.layer",id="Clay",unit="mm",name="miss",require_effect=True,strokes=[dict(mode="draw",path=[[0,0,30]],radius=2,strength=.2)])
    assert preview("geometry.remesh","Clay",unit="mm",cell=1,wall=3)["inspections"][0]["components"]==2
    f("project.create",name="Nodes")
    graph=f("procedural.catalog")["example"]
    graph["nodes"]["ring"]=dict(type="radial",input="disk",args=dict(radius=30,count=4))
    graph["output"]="ring"
    f("procedural.create",id="Pattern",**graph)
    assert topo("Pattern")["components"]==4
    f("procedural.update",id="Pattern",nodes=dict(ring=dict(type="radial",input="disk",args=dict(radius=30,count=5))))
    report=f("procedural.inspect",id="Pattern")["evaluation"]["graph"]
    assert report["nodes"]["disk"]["cached"] and topo("Pattern")["components"]==5
    deny(f,"procedural.update",id="Pattern",nodes=dict(ring=dict(type="radial",input="ring",args=dict(radius=30,count=5))))
    deny(f,"procedural.update",id="Pattern",parameters=dict(typo=3))
    deny(f,"procedural.update",id="Pattern",nodes=dict(disk=dict(type="cylinder",args=dict(radiuz="$r",height=2))))
    f("procedural.update",id="Pattern",parameters=dict(r=9))
    f("procedural.create",id="Derived",unit="mm",nodes=dict(src=dict(type="object",args=dict(id="Pattern"))),output="src")
    before=topo("Derived")["fingerprint"]
    f("procedural.update",id="Pattern",parameters=dict(r=7))
    assert topo("Derived")["fingerprint"]!=before
    f("procedural.terrain",id="Ground",unit="mm",size=[40,40,5],resolution=24,amplitude=4,seed=10)
    f("procedural.metaballs",id="Field",unit="mm",cell=1,balls=[dict(center=[i,0,0],radius=5) for i in (-3,3)])
    assert topo("Field")["components"]==1
    seed=topo("Ground")["fingerprint"]
    f("project.save",name="Seed")
    f("project.open",name="Seed")
    assert topo("Ground")["fingerprint"]==seed
    r=c.call("project.preview",steps=[dict(op="project.create",args=dict(name="Bench")),dict(op="geometry.create_mesh",args=dict(id="Ball",kind="sphere",radius=.05,segments=384)),dict(op="sculpt.layer",args=dict(id="Ball",unit="mm",name="ridge",require_effect=True,strokes=[dict(mode="draw",path=[[-6,0,49.6],[6,0,49.6]],radius=3,spacing=.025,strength=.001)]))],inspect=[dict(op="modifier.inspect",args=dict(id="Ball"))])
    layer=r["inspections"][0]["evaluation"]["modifiers"][-1]
    stroke=layer["strokes"][0]
    assert 0<layer["moved"]<=stroke["candidates"]<layer["layer_vertices"]/10
    assert stroke["distance_tests"]==stroke["dabs"]*stroke["candidates"]
    near(math.dist(layer["witness"]["before"],layer["witness"]["after"]),layer["max_displacement"])
    steps,checks,inspect=build()
    report=c.checked_batch(steps,unit="mm",checks=checks,inspect=inspect,commit=True)
    assert report["verification"]["pass"] and report["objects"]==22
    print("PASS modeling, surface checks, 16 brush modes + masks, remeshing, graph evaluation, caching, rollback and Rill")
if __name__=="__main__":
    folder=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/"app"
    with tempfile.TemporaryDirectory(dir=ROOT/"build") as temp:
        exe=Path(temp)/("app/llmblend" if sys.platform=="darwin" else "app/llmblend.exe")
        shutil.copytree(folder,exe.parent)
        try:
            with Client(exe) as c:exercise(c)
        finally:
            subprocess.run([exe,"runtime.stop"],check=True)
            time.sleep(.25)
