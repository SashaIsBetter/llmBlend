"""Black-box MCP validation of the baked solvers and GPU renderer."""
from modeling import *
import json

def run(c):
    f=c.call
    def init(name,gravity=-10,sub=8):
        f("project.create",name=name)
        f("physics.world",fps=30,substeps=sub,gravity=[0,0,gravity])
    def ball(name,z=2,**params):
        f("precision.create",id=name,kind="sphere",unit="m",diameter=.4,chord_error=.002,position=[0,0,z])
        f("physics.body",id=name,motion="dynamic",shape="sphere",mass=1,ccd=True,**params)
    def bake(n=30):return f("simulation.bake",start=0,end=n)
    def state(frame,id=None):
        return f("simulation.inspect",frame=frame,**({"id":id} if id else {}))["item" if id else "state"]
    init("Impact")
    ball("Ball")
    f("precision.create",id="Floor",kind="box",unit="m",size=[8,8,.4],position=[0,0,-.2])
    f("physics.body",id="Floor",motion="static",shape="box")
    initial=f("project.inspect")
    plan=f("agent.simulate",start=0,end=30,substeps=[1,16,8],checks=[
        dict(id="Ball",frame=15,metric="position.z",value=.75,tolerance=.011)])
    assert plan["pass"] and plan["batch"]["steps"][0]["args"]["substeps"]==8,plan
    assert initial==f("project.inspect")
    deny(f,"simulation.bake",start=0,end=30,expected_sha256="0"*64)
    assert initial==f("project.inspect")
    f("project.batch",**plan["batch"])
    near(state(15,"Ball")["velocity"][2],-5,.00002)
    near(state(15,"Ball")["position"][2],.75,.011)
    near(state(30,"Ball")["position"][2],.2,1e-5)
    near(c.measure("Ball","mm",30)["origin"][2],200,.01)
    assert state(30)["contacts"] and len(state(30)["witnesses"])
    a=f("simulation.inspect")["cache"]
    bake()
    assert f("simulation.inspect")["cache"]["sha256"]==a["sha256"]
    deny(f,"scene.modify",id="Ball",position=[0,0,3])
    f("project.save",name="Bounce")
    f("project.open",name="Bounce")
    assert f("simulation.inspect")["cache"]["sha256"]==a["sha256"]
    print("Impact",state(30,"Ball")["position"],"hash",a["sha256"])
    init("Spring",0)
    ball("A",0)
    ball("B",2)
    f("physics.impulse",id="Kick",frame=0,body="B",impulse=[0,0,2])
    f("physics.spring",id="Link",first="A",second="B",length=2,frequency=5,damping=.1,break_force=1)
    bake(10)
    assert state(10,"Link")["broken"]
    near(state(10)["momentum"][2],2,.0001)
    init("Hull")
    f("precision.create",id="Solid",kind="box",unit="m",size=[.4,.3,.2])
    f("physics.body",id="Solid",motion="dynamic",shape="hull",mass=2,angular=[0,0,2])
    bake(4)
    assert abs(state(4,"Solid")["quaternion"][2])>.1
    init("Fluid")
    f("fluid.create",id="Water",min=[0,0,0],max=[1,1,1],origin=[.1,.1,.15],spacing=.08,counts=[4,4,5],
        surface_cell=.045,obstacles=[dict(min=[.55,.55,0],max=[.7,.7,.32])])
    f("physics.network",id="Fabric",points=[[x*.09,y*.09,1] for y in range(4) for x in range(5)],columns=5,pins=[0,4],iterations=20)
    f("physics.network",id="Rope",points=[[x*.1,1,1] for x in range(6)],pins=[0],edges=[[i,i+1] for i in range(5)])
    checks=[dict(id=id,metric=m,value=v,tolerance=tol) for id,m,v,tol in [("Water","mass",40.96,1e-8),("Water","escaped",0,0),("Fabric","pin_error",0,0),("Rope","pin_error",0,0)]]
    cmd=dict(steps=[step("simulation.bake",start=0,end=24)],inspect=[step("simulation.verify",checks=checks)])
    assert f("project.preview",**cmd)["pass"]
    assert not f("simulation.inspect")["baked"]
    bad=dict(cmd,inspect=[step("simulation.verify",checks=[dict(id="Water",metric="mass",value=1,tolerance=0)])])
    deny(f,"project.batch",**bad)
    assert not f("simulation.inspect")["baked"]
    f("project.batch",**cmd)
    assert state(24,"Water")["center"][2]<state(0,"Water")["center"][2]
    for name in ["Rope","Fabric"]:
        assert state(24,name)["max_strain"]<.1
    print("Fluid",state(24,"Water")["center"],"cloth strain",state(24,"Fabric")["max_strain"])
    page=f("simulation.inspect",id="Water",start=77,count=8,frame=4)
    assert len(page["item"]["particles"])==3
    f("project.save",name="Spill")
    f("project.open",name="Spill")
    assert f("simulation.inspect",frame=4,id="Water",start=77,count=8)["item"]==page["item"]
    f("fluid.surface",id="Water",frame=5,new_id="Snapshot",cell=.03)
    assert f("geometry.topology",id="Snapshot",unit="m")["closed_oriented"]
    f("simulation.clear")
    assert not f("simulation.inspect")["baked"]
    init("Renderer")
    ball("Ball",0)
    f("render.set_camera",eye=[.45,-.7,.3],target=[0,0,0],fov=40)
    backend="gpu" if "--gpu" in sys.argv else "reference"
    if backend=="gpu":print(f("render.device"))
    for kind in ("beauty","depth","normal","albedo","mask","roughness","metallic","emission"):
        args=dict(width=160,height=128,samples=3,bounces=1,backend=backend,seed=42,verify=backend=="gpu")
        report=f("render.audit",**args,**{"pass":kind})
        print(kind,report["compute"])
        assert report["pass"] and report["compute"]["backend"]==backend
    f("material.create",id="Lens",color="#b6ecff",transmission=1,ior=1.46)
    f("scene.modify",id="Ball",material="Lens")
    opts=dict(width=160,height=128,bounces=4,samples=8,smooth_angle=60,seed=50,backend=backend,verify=backend=="gpu")
    raw=f("render.audit",**opts)
    filtered=f("render.audit",**opts,denoise=.4)
    assert raw["pass"] and filtered["pass"] and filtered["compute"]["denoise_ms"]>=0
    assert filtered["sha256"]!=raw["sha256"]
    if backend=="gpu":
        assert raw["compute"]["rmse"]==filtered["compute"]["rmse"]
    f("material.modify",id="Lens",ior=1)
    assert f("render.audit",**opts)["sha256"]!=raw["sha256"]
    deny(f,"material.modify",id="Lens",ior=.5)
    print("PASS rigid bodies, impulse, spring break, fluid, cloth, rope, playback, checks, refraction, denoising and rendering")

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
