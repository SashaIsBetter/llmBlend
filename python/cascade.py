"""Synthetic channel release study. Dimensions below are design inputs in SI."""
import argparse, json, shutil, time
from llmblend import Client, ROOT

def plan():
    steps=[]
    def add(op, **args): steps.append(dict(op=op,args=args))
    add("project.create",name="Cascade")
    for id,color,metal in [("Basalt","#253649",.16),("Copper","#ec8038",.55),("Porcelain","#ece8dc",.05)]:
        add("material.create",id=id,color=color,roughness=.34,metallic=metal)
    def box(id,size,position,material):
        add("precision.create",id=id,kind="box",unit="m",size=size,position=position,material=material,reference="Cascade synthetic test channel, design in m")
    box("Bed",[3.32,1.52,.11],[0,0,-.055],"Porcelain")
    box("Base",[3.36,1.56,.055],[0,0,-.135],"Copper")
    box("Table",[60,60,.12],[0,0,-.223],"Basalt")
    for sign,name in [(-1,"West"),(1,"East")]:
        box(name,[.06,1.52,.18],[sign*1.63,0,.09],"Porcelain")
    box("Rear",[3.2,.06,.18],[0,.73,.09],"Porcelain")
    box("Front",[3.2,.06,.055],[0,-.73,.0275],"Copper")
    obstacles=[]
    for i,(x,y,z) in enumerate([(-.16,0,.53),(.51,.36,.31),(.51,-.36,.31)]):
        box("Pier"+str(i),[.18,.26,z],[x,y,z/2],"Copper")
        obstacles.append(dict(min=[x-.09,y-.13,0],max=[x+.09,y+.13,z]))
    for i in range(31):
        box("Tick"+str(i),[.012,.022 if i%5 else .05,.002],[(i-15)*.1,-.73,.056],"Porcelain")
    add("render.set_camera",eye=[2.1,-5.7,3.1],target=[0,0,.28],fov=23)
    add("light.set",direction=[-3,-4,6],power=.96)
    add("light.rig",lights=[dict(type="area",color="#fff0d3",power=9,position=[-1,1,2.5],radius=1),
                            dict(type="sun",color="#95dbff",direction=[-3,1,-2],power=.46)])
    add("physics.world",fps=24,substeps=5,gravity=[0,0,-9.81])
    add("fluid.create",id="Flow",min=[-1.6,-.7,0],max=[1.6,.7,2],origin=[-1.5,-.45,.18],
        counts=[7,10,10],spacing=.1,velocity=[1.9,0,0],obstacles=obstacles,iterations=4,
        surface_cell=.055,surface_radius=.069,color="#029cc9")
    add("simulation.bake",start=0,end=47)
    checks=[dict(id="Flow",metric=m,value=v,tolerance=t) for m,v,t in [("escaped",0,0),("mass",700,1e-8),("count",700,0)]]
    return dict(steps=steps,inspect=[dict(op="simulation.verify",args=dict(checks=checks))])

def build(c,replace=False):
    f=c.call
    before=f("project.inspect")
    f("measure.audit")
    f("measure.scene",unit="m")
    args=plan()
    preview=f("project.preview",revision=before["revision"],**args)
    if not preview["pass"] or not replace:return preview["inspections"]
    result=f("project.batch",revision=before["revision"],**args)
    assert result["inspections"][0]["pass"]
    cache=f("simulation.inspect")["cache"]
    f("project.save",name="Cascade")
    return dict(cache=cache,checks=result["inspections"],samples=[f("simulation.inspect",frame=i)["state"] for i in (0,8,16,32,47)])

def render(c,dest):
    f=c.call
    opts=dict(backend="gpu",smooth_angle=60,seed=71)
    args=dict(**opts,width=960,height=540,frame=9,samples=16,bounces=0)
    report=f("render.audit",**args,verify=True,max_rmse=.003)
    assert report["pass"],report
    shutil.copyfile(f("render.image",**args)["path"],dest/"cascade.png")
    job=f("render.submit",**opts,start=0,end=47,width=640,height=360,samples=8,bounces=0)["id"]
    while True:
        state=f("job.status",id=job)
        if state["state"] not in ("running","queued"):break
        time.sleep(.5)
    assert state["state"]=="done",state
    video=f("sequence.export",clips=[dict(job=job)],fps=24)
    assert video["decoded_frames"]==48
    shutil.copyfile(video["path"],dest/"cascade.mp4")
    return report["compute"]

if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("--replace",action="store_true",help="replace the current project and save Cascade")
    p.add_argument("--video",action="store_true",help="write demonstration images and video, requires GPU and --replace")
    a=p.parse_args()
    if a.video and not a.replace:p.error("--video requires --replace")
    with Client() as c:
        report=build(c,a.replace)
        if a.video:
            report["compute"]=render(c,ROOT/"data")
            (ROOT/"data/cascade-report.json").write_text(json.dumps(report,indent=2))
        print(json.dumps(report,indent=2))
