"""Exercise the installed binaries through real MCP in a disposable workspace."""
import base64, json, shutil, subprocess, sys, tempfile, time
from pathlib import Path
from statistics import median
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/"python"))
from llmblend import Client
from demo import assembly

def rejected(fn, *args, **kw):
    try:
        fn(*args,**kw)
    except ValueError:
        return
    raise AssertionError("unexpected acceptance")

def exercise(c,root):
    call=c.call
    assert len(c.tools)>=44
    call("project.create",name="Test")
    call("geometry.create_mesh",kind="box",id="A",size=[2,2,2])
    assert call("geometry.inspect",id="A")["volume"]==8
    call("geometry.create_mesh",kind="box",id="B",position=[1,0,0])
    call("project.snapshot",name="pair")
    for mode,volume in [("difference",7.5),("union",8.5),("intersection",.5)]:
        call("geometry.boolean",id="A",tool="B",mode=mode)
        assert abs(call("geometry.inspect",id="A")["volume"]-volume)<1e-5
        call("project.undo")
    call("project.redo")
    assert call("project.compare",name="pair")["changed"]==["A"]
    call("project.restore",name="pair")
    call("geometry.bevel",id="A",width=.1)
    assert call("geometry.inspect",id="A")["volume"]<8
    call("geometry.extrude",id="Plate",height=1,profile=[[0,0],[2,0],[2,2],[0,2]])
    assert abs(call("geometry.inspect",id="Plate")["volume"]-4)<.001
    call("geometry.subdivide",id="Plate",factor=2)
    before=call("geometry.inspect",id="Plate")
    assert before["triangles"]==48
    call("sculpt.apply_brush",id="Plate",center=[1,1,.5],radius=.9,delta=[0,0,.25],mode="grab")
    assert call("geometry.inspect",id="Plate")["volume"]>before["volume"]
    call("uv.unwrap",id="B",plane="xy")
    call("rig.bind",id="B",bones=[dict(head=[0,0,0],tail=[0,0,1],
        keys=[dict(frame=0,rotation=[0,0,0]),dict(frame=10,rotation=[0,0,90])])])
    v=lambda frame:call("geometry.vertices",id="B",frame=frame)["vertices"][0]
    a,b=v(0),v(10)
    assert a["weights"]==[1] and abs(a["position"][0]-b["position"][1])<.0001
    assert len(a["uv"])==2
    call("animation.add_keyframe",id="B",position=[1,0,0],frame=0)
    call("animation.add_keyframe",id="B",position=[3,0,0],frame=10)
    assert abs(v(5)["world"][0]-v(5)["position"][0]-2)<.001
    call("material.create",id="Paint",color="#dd5511",texture="checker")
    call("scene.modify",id="A",material="Paint")
    call("project.save",name="model")
    rejected(call,"project.save",name="model")
    rejected(call,"project.save",name="../bad")
    rejected(call,"scene.modify",id="B",parent="B")
    rejected(call,"scene.modify",id="B",scale=[1,0,1])
    rejected(call,"scene.modify",id="A",material="missing")
    rejected(call,"geometry.create_mesh",id="X",kind="mesh",vertices=[[0,0,0]],faces=[[0,2,3]])
    rejected(c.batch,[dict(op="scene.delete_object",args=dict(id="A")),dict(op="scene.delete_object",args=dict(id="missing"))])
    assert call("scene.list_objects")==["A","B","Plate"]
    rejected(c.batch,[],revision=1)
    policy=root/"permissions.json"
    policy.write_text('{"read":true}')
    rejected(call,"scene.delete_object",id="B")
    rejected(call,"render.image")
    policy.write_text('{"read":true,"write":true,"render":true,"export":true}')
    call("project.create",name="Blank")
    call("project.open",name="model")
    assert "vt " in Path(call("project.export")["path"]).read_text()
    for mode in ("mask","depth","normal","beauty"):
        img=call("render.image",width=96,height=96,**{"pass":mode})
        assert base64.b64decode(c.content[1]["data"])==Path(img["path"]).read_bytes()
    job=call("render.submit",width=96,height=96,start=0,end=2)
    for _ in range(100):
        state=call("job.status",**job)
        if state["state"]!="running": break
        time.sleep(.05)
    assert state["state"]=="done" and len(state["paths"])==3
    call("geometry.create_curve",id="Pipe",points=[[0,0,0],[1,0,0],[1,1,0]],radius=.1,segments=12)
    assert call("geometry.inspect",id="Pipe")["volume"]>0
    call("geometry.create_mesh",id="Ball",kind="sphere",segments=24)
    volume=call("geometry.inspect",id="Ball")["volume"]
    call("sculpt.smooth",id="Ball",strength=.5)
    assert call("geometry.inspect",id="Ball")["volume"]<volume
    p=call("geometry.vertices",id="Ball",count=1)["vertices"][0]["position"]
    call("geometry.edit_vertices",id="Ball",edits=[dict(index=0,position=[i*1.01 for i in p])])
    assert call("geometry.inspect",id="Ball")["volume"]>0
    times=[]
    for _ in range(5):
        start=time.perf_counter()
        c.batch(assembly())
        times.append((time.perf_counter()-start)*1000)
    stats=call("scene.validate")
    print(f'{len(stats)} objects, {sum(s["triangles"] for s in stats.values())} triangles, median batch {median(times):.2f} ms')
    times=[]
    for _ in range(3):
        start=time.perf_counter()
        call("render.image",width=640,height=480,samples=1,bounces=0)
        times.append((time.perf_counter()-start)*1000)
    print(f'640x480 1 spp direct, median {median(times):.2f} ms')

if __name__=="__main__":
    with tempfile.TemporaryDirectory(dir=ROOT/"build") as temp:
        root=Path(temp)
        shutil.copytree(ROOT/"app",root/"app")
        exe=root/("app/llmblend" if sys.platform=="darwin" else "app/llmblend.exe")
        def stop():
            subprocess.run([exe,"runtime.stop"],check=True)
            time.sleep(.25)
        try:
            with Client(exe) as c:
                exercise(c,root)
            stop()
            (root/"data/active.llmb").write_text("{bad data")
            with Client(exe) as c:
                assert len(c.call("scene.list_objects"))==77
        finally:
            stop()
    print("PASS including recovery")
