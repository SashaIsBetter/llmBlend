"""MCP tests for liquid momentum, gas cache diagnostics and hardware paths."""
from modeling import *

def run(c):
    f=c.call
    gpu="--gpu" in sys.argv
    for shape in ["sphere","box"]:
        f("project.create",name="Exchange")
        f("physics.world",fps=30,substeps=8,gravity=[0,0,0])
        dims=dict(diameter=.4,chord_error=.001) if shape=="sphere" else dict(size=[.4]*3)
        f("precision.create",id="Target",kind=shape,unit="m",reference="synthetic",**dims)
        f("physics.body",id="Target",motion="dynamic",shape=shape,mass=1)
        liquid=dict(id="Flow",min=[-2]*3,max=[2]*3,origin=[-.5,0,0],counts=[1]*3,spacing=.1,velocity=[1,0,0],colliders=["Target"],restitution=1)
        f("fluid.create",**liquid)
        f("simulation.bake",start=0,end=15)
        assert f("simulation.verify",checks=[
            dict(metric="combined_momentum.x",value=1,tolerance=1e-6),
            dict(metric="combined_kinetic",value=.5,tolerance=1e-6)])["pass"]
        def state(i):return f("simulation.inspect",frame=i)["state"]
        for i in range(16):
            row=state(i)
            near(row["momentum"][0]+row["fields"]["Flow"]["momentum"][0],1,1e-6)
        near(row["bodies"]["Target"]["speed"],1)
        near(row["fields"]["Flow"]["max_speed"],0)
        near(state(8)["fields"]["Flow"]["body_impulse"][0],1)
        print("Conserved linear momentum and transferred 1 N s",shape)
    liquid.update(counts=[5,4,4],origin=[-.8,-.15,-.15],restitution=0,backend="gpu" if gpu else "cpu",verify=gpu)
    f("fluid.create",**liquid)
    f("simulation.bake",start=0,end=9)
    end=state(9)
    assert end["bodies"]["Target"]["speed"]>0
    flow=end["fields"]["Flow"]
    near(end["momentum"][0]+flow["momentum"][0],80,1e-3)
    if gpu:
        assert flow["pressure_backend"]=="gpu" and flow["gpu_passes"]>0
        assert flow["correction_error_m"]<1e-9
    print("Liquid",flow)
    f("project.create",name="Plume")
    f("physics.world",fps=24,substeps=3,gravity=[0,0,-9.81])
    config=dict(id="Fire",counts=[12,12,24],source=[0,0,.2],min=[-.6,-.6,0],cell=.1,radius=.22,
        heat=5,fuel=6,smoke=3,swirl=1,turbulence=.2,backend="gpu" if gpu else "cpu",verify=gpu,stop=10)
    f("gas.create",**config)
    f("render.set_camera",eye=[1,-3,1],target=[0,0,.6],fov=40)
    f("simulation.bake",start=0,end=16)
    metrics=lambda i:state(i)["fields"]["Fire"]
    assert metrics(10)["heat"]>0 and metrics(16)["fuel"]<metrics(10)["fuel"]
    assert metrics(16)["smoke_z"]>metrics(1)["smoke_z"]
    assert f("simulation.inspect",id="Fire",frame=16,start=3455,count=40)["item"]["cells"][0]["index"]==3455
    checks=[dict(id="Fire",metric="heat",comparison="min",frame=10,value=.01,tolerance=0)]
    if gpu:checks.append(dict(id="Fire",metric="cpu_max_error",comparison="max",value=.0001,tolerance=0))
    proof=f("simulation.verify",checks=checks)
    assert proof["pass"],proof
    f("project.save",name="Plume")
    f("project.open",name="Plume")
    assert proof["sha256"]==f("simulation.inspect")["cache"]["sha256"]
    for backend in ["reference"]+(["gpu"] if gpu else [])+(["dxr"] if "--dxr" in sys.argv else []):
        opts=dict(width=160,height=120,backend=backend,samples=4,bounces=0,verify=backend!="reference")
        lit=f("render.audit",frame=10,**opts)
        assert lit["pass"] and lit["compute"]["backend"]==backend,lit
        assert lit["sha256"]!=f("render.audit",frame=0,**opts)["sha256"]
        if backend=="dxr":assert lit["compute"]["hardware"]
        print(backend,lit["compute"])
    if gpu:
        deny(f,"project.batch",steps=[step("gas.create",**config,tolerance=0),step("simulation.bake",start=0,end=16)])
        assert proof["sha256"]==f("simulation.inspect")["cache"]["sha256"]
    print("PASS coupled fluid, gas, flame, cache, verification and rendering")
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

