"""Native animation, rigging, drawing and compositing through MCP."""
from modeling import *

def run(c):
    f=c.call
    f("project.create",name="Pose")
    f("precision.create",id="Arm",unit="mm",kind="box",size=[10,10,200])
    bones=[dict(head=[0,0,-.1],tail=[0,0,0]),dict(head=[0,0,0],tail=[0,0,.1],parent=0)]
    f("rig.bind",id="Arm",bones=bones)
    target=dict(unit="mm",frame=5,tip=1,target=[100,0,0],tolerance=.001)
    f("rig.solve",id="Arm",**target)
    result=f("rig.inspect",id="Arm",**target)
    print("IK error in mm",result["residual"])
    assert result["pass"] and result["max_weight_error"]<1e-6
    deny(f,"rig.solve",id="Arm",**dict(target,target=[500,0,0]))
    f("scene.duplicate_object",id="Arm",new_id="Copy")
    f("rig.bind",id="Copy",bones=bones)
    f("rig.retarget",id="Copy",source="Arm",pairs=[[0,0],[1,1]])
    assert f("rig.inspect",id="Copy",**target)["pass"]
    f("animation.track",id="Copy",interpolation="cubic",period=20,keys=[
        dict(frame=i,position=[x,0,0]) for i,x in ((0,0),(10,.1),(20,0))])
    track=f("animation.sample",id="Copy",unit="mm",frames=[0,5,10,20,30],max_step=90)
    assert not track["pass"]
    near(track["maximum_step"],100,1e-4)
    print(track["samples"][1])
    f("render.set_camera",eye=[.3,-.4,.3],target=[0,0,0],fov=40)
    settings=dict(width=96,height=72,frame=5,samples=2,probes=[[48,36]])
    initial=f("render.audit",**settings)
    assert initial["pass"] and f("render.audit",expected_hash=initial["sha256"],**settings)["pass"]
    nodes={}
    prev="beauty"
    for effect in ("exposure","contrast","saturation","blur","sharpen","vignette","distort","tint","bloom","transform"):
        nodes[effect]=dict(type=effect,input=prev,amount=.25)
        prev=effect
    nodes["output"]=dict(type="mix",input="beauty",other=prev,amount=.4)
    f("composite.set",nodes=nodes,output="output")
    deny(f,"composite.set",nodes=dict(cycle=dict(type="blur",input="cycle")),output="cycle")
    stroke=dict(color="#f34a75",width=.1,points=[[.25,.5],[.75,.5]],start=4,end=8)
    f("drawing.set",layers=[stroke])
    result=f("render.audit",**settings)
    assert result["pixels"]==["#f34a75"],result
    assert f("render.audit",**dict(settings,frame=9))["pixels"]!=result["pixels"]
    bad=dict(steps=[step("drawing.set",layers=[])],inspect=[step("render.audit",expected_hash=result["sha256"],**settings)])
    assert not f("project.preview",**bad)["pass"]
    deny(f,"project.batch",**bad)
    assert f("render.audit",**settings)["sha256"]==result["sha256"]
    job=f("render.submit",width=160,height=128,samples=1,start=0,end=9)["id"]
    for _ in range(100):
        state=f("job.status",id=job)
        if state["state"]!="running":break
        time.sleep(.1)
    assert state["state"]=="done",state
    video=f("sequence.export",clips=[dict(job=job),dict(job=job,reverse=True,transition=2)],fps=12)
    assert video["decoded_frames"]==18 and video["seconds"]==1.5 and Path(video["path"]).exists()
    print(video)
    print("PASS IK, retarget, animation track, compositor, vector overlay, frame hashes and rollback")

if __name__=="__main__":
    folder=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/"app"
    with tempfile.TemporaryDirectory(dir=ROOT/"build") as temp:
        exe=Path(temp)/("app/llmblend" if sys.platform=="darwin" else "app/llmblend.exe")
        shutil.copytree(folder,exe.parent)
        try:
            with Client(exe) as c:run(c)
        finally:
            subprocess.run([exe,"runtime.stop"],check=True)
            time.sleep(.25)
