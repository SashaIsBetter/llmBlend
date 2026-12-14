"""Synthetic visual effects scene. Default is an in-memory preview."""
import argparse,json
from llmblend import Client

def plan(backend="cpu"):
    steps=[]
    def add(op,**args):steps.append(dict(op=op,args=args))
    add("project.create",name="Ember")
    add("physics.world",fps=24,substeps=4,gravity=[0,0,-9.81])
    add("material.create",id="Slate",color="#080c13",metallic=.3,roughness=.42)
    add("precision.create",id="Floor",kind="box",size=[100,100,.1],position=[0,0,-.05],material="Slate",unit="m",reference="synthetic")
    add("precision.create",id="Basin",kind="cylinder",height=.16,diameter=.87,chord_error=.001,position=[0,0,.08],material="Slate",unit="m",reference="synthetic")
    add("material.create",id="Copper",color="#c98548",metallic=.8,roughness=.28)
    for k in range(3):
     add("precision.create",id="Band"+str(k),kind="cylinder",height=.014,diameter=.88,chord_error=.001,position=[0,0,.03+k*.046],material="Copper",unit="m",reference="synthetic")
    add("material.create",id="Glow",color="#ff5716",emission=2)
    add("precision.create",id="Core",kind="cylinder",diameter=.39,height=.02,position=[0,0,.164],material="Glow",unit="m",chord_error=.001,reference="synthetic")
    add("gas.create",id="Plume",counts=[28,28,44],cell=.05,min=[-.7,-.7,.1],source=[0,0,.23],radius=.19,smoke=2,heat=7,fuel=13,swirl=2,wind=[.1,.02,.19],cooling=2,buoyancy=2.8,turbulence=.57,backend=backend,verify=backend=="gpu",tolerance=.001,brightness=5,absorption=2)
    add("render.set_camera",eye=[1.2,-3.1,1.28],target=[0,0,.75],fov=31)
    add("light.set",direction=[-1,-2,5],power=.1)
    add("light.rig",lights=[dict(type="point",position=[0,0,.51],color="#ff8530",power=.87)])
    add("simulation.bake",start=0,end=36)
    checks=[dict(id="Plume",metric="peak_heat",frame=36,comparison="min",value=2,tolerance=0)]
    if backend=="gpu":
        checks.append(dict(id="Plume",metric="cpu_max_error",comparison="max",value=.0001,tolerance=0))
    return dict(steps=steps,inspect=[dict(op="simulation.verify",args=dict(checks=checks))])

def run(c,backend,replace):
    f=c.call
    before=f("project.inspect")
    f("measure.audit")
    f("measure.scene",unit="m")
    args=plan(backend)
    result=f("project.preview",revision=before["revision"],**args)
    if replace and result["pass"]:
        args["steps"][-1]["args"]["expected_sha256"]=result["inspections"][0]["sha256"]
        result=f("project.batch",revision=before["revision"],**args)
    return result["inspections"][0]

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--gpu",action="store_true")
    parser.add_argument("--replace",action="store_true",help="Replace active project. Save your work first.")
    opts=parser.parse_args()
    with Client() as c:
        result=run(c,"gpu" if opts.gpu else "cpu",opts.replace)
        print(json.dumps(result,indent=2))
        if not result["pass"]:raise SystemExit(1)
