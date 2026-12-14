"""Rill study lamp, an original synthetic design. Default action is a read-only preview."""
import argparse
import math
from llmblend import Client

def build() -> tuple[list[dict],list[dict],list[dict]]:
    steps=[]
    def add(op,**args):
        steps.append(dict(op=op,args=args))
    def lathe(name,mat,profile):
        add("geometry.create_mesh",id=name,kind="lathe",material=mat,segments=128,
            profile=[[r/1000,z/1000] for r,z in profile])
    def cylinder(name,mat,radius,height,z,x=0,y=0,rotation=None):
        add("precision.create",id=name,kind="cylinder",unit="mm",diameter=radius*2,
            height=height,position=[x,y,z],chord_error=.025,material=mat,
            rotation=rotation or [0,0,0],reference="Rill example dimensions in python/rill.py")
    def ring(name,mat,r,z,t):
        add("geometry.create_mesh",id=name,kind="torus",radius=r*.001,tube=t*.001,
            segments=128,position=[0,0,z*.001],material=mat)
    add("project.create",name="Rill")
    for name,color,metal,rough,glow in [
        ("Sea glass","#207b76",.24,.28,0),("Bronze","#d9954b",.82,.23,0),
        ("Linen","#ffe1ac",.03,.6,.28),("Porcelain","#ffcc77",0,.48,1.5),
        ("Slate","#172632",.48,.32,0),("Patina","#13464b",.6,.31,0)]:
        add("material.create",id=name,color=color,metallic=metal,roughness=rough,emission=glow)
    # Turned foot and mounting hardware.
    lathe("Foot","Slate",[(0,0),(51,0),(54,1),(54,6),(53,7),(0,7)])
    lathe("Base","Bronze",[(0,7),(53,7),(53,9),(52,11),(48,12),(0,12)])
    ring("Foot seam","Bronze",53.9,3.7,.42)
    # Parametric turned body. Stroke coordinates and radius are millimetres.
    profile=[(0,12),(39,12)]
    for i in range(37):
        a=i/36
        r=39+18*math.sin(a*math.pi)-23*a**2
        profile.append((r,12.3+92*a))
    profile.extend([(16,108),(0,108)])
    lathe("Vessel","Sea glass",profile)
    marks=[]
    for j in range(24):
        path=[]
        for i in range(3,31,3):
            a=i/36
            angle=math.tau*j/24+a*.44
            r=39+18*math.sin(a*math.pi)-23*a**2
            path.append([r*math.cos(angle),r*math.sin(angle),12.3+92*a])
        marks.append(dict(mode="inflate",path=path,radius=5.2,strength=-.117,
                           spacing=.58,pressure=[.1,.4,.8,1,1,1,1,.8,.45,.1],falloff="smooth"))
    add("sculpt.layer",id="Vessel",name="Carved flutes",unit="mm",strokes=marks,
        max_displacement=2.5,require_effect=True)
    add("sculpt.layer",id="Vessel",name="Clay grain",unit="mm",opacity=.55,strokes=[
        dict(mode="mask",path=[[0,0,110]],radius=34,strength=1,falloff="constant"),
        dict(mode="detail",path=[[0,0,55]],radius=100,strength=.0012,seed=2026,texture_scale=5)])
    ring("Collar seam","Bronze",17.1,103,1.1)
    cylinder("Neck","Bronze",16,7,108)
    cylinder("Gasket","Patina",14,4,113)
    cylinder("Stem","Bronze",8,37,132)
    # Parametric shade with controlled wall cross-section and helical ribs.
    pleats=56
    points=[]
    for i in range(2*pleats):
        angle=math.pi*i/pleats
        r=82 if i%2==0 else 77
        points.append([r*math.cos(angle),r*math.sin(angle)])
    nodes={
        "heightCut":dict(type="math",args=dict(operation="add",a="$height",b=4)),
        "outside":dict(type="extrude",args=dict(profile=points,height="$height",twist="$twist",divisions=22)),
        "core":dict(type="cylinder",args=dict(radius="$inner",height="@heightCut",segments=144)),
        "shade":dict(type="boolean",input="outside",tool="core",args=dict(mode="difference")),
        "place":dict(type="transform",input="shade",args=dict(position=[0,0,194]))}
    add("procedural.create",id="Diffuser",unit="mm",material="Linen",nodes=nodes,
        parameters=dict(height=106,twist=24,inner=74),output="place")
    for label,z in [("Lower",141),("Upper",247)]:
        lathe(label+" band","Bronze",[(73,z-1.3),(81,z-1.3),(82,z-.6),(82,z+.6),(81,z+1.3),(73,z+1.3)])
        ring(label+" piping","Slate",81.65,z,.58)
    cylinder("Light","Porcelain",69,101,194)
    lathe("Crown","Patina",[(0,244.5),(73.5,244.5),(73.5,247),(0,247)])
    nodes={
        "blank":dict(type="cylinder",args=dict(radius=70,height=2,segments=144)),
        "port":dict(type="cylinder",args=dict(radius="$port",height=6,segments=20)),
        "ports":dict(type="radial",input="port",args=dict(count="$count",radius=60)),
        "pierce":dict(type="boolean",input="blank",tool="ports",args=dict(mode="difference")),
        "mount":dict(type="transform",input="pierce",args=dict(position=[0,0,248]))}
    add("procedural.create",id="Vent",unit="mm",nodes=nodes,output="mount",
         parameters=dict(count=32,port=2.8),material="Bronze")
    cylinder("Lid","Sea glass",52,2,249)
    ring("Lid inlay","Bronze",44,250,.64)
    cylinder("Finial seat","Slate",13,3,251)
    cylinder("Finial","Bronze",8,6,255)
    # Tapered curved pull and shaped ceramic pendant.
    add("geometry.sweep",id="Pull",unit="mm",points=[[57,-25,147],[58,-26,128],
        [59,-26,103],[59,-26,87]],radius=.74,segments=16,material="Bronze")
    rings=[]
    for z,r in [(71,2.2),(73,4),(82,4),(87,2)]:
        rings.append([[59+r*math.cos(i*math.tau/8),-26+r*math.sin(i*math.tau/8),z] for i in range(8)])
    add("geometry.loft",id="Pendant",rings=rings,unit="mm",material="Bronze")
    add("render.set_camera",eye=[.325,-.555,.345],target=[0,0,.132],fov=29)
    add("light.set",direction=[-4,-5,6],power=1.35)
    checks=[dict(id="Vent",metric="genus",value=32,tolerance=0),
            dict(id="Vent",metric="holes",axis="z",at=248,value=32,tolerance=0),
            dict(id="Diffuser",metric="size.z",value=106,tolerance=.00001),
            dict(id="Diffuser",metric="holes",axis="z",at=194,value=1,tolerance=0),
            dict(id="Finial",metric="max.z",value=258,tolerance=.00001)]
    for name in ["Vessel","Vent","Diffuser","Pull","Pendant"]:
        for metric in ["boundary_edges","degenerate_faces","inconsistent_edges","nonmanifold_edges"]:
            checks.append(dict(id=name,metric=metric,value=0,tolerance=0))
    inspect=[dict(op="modifier.inspect",args=dict(id="Vessel")),
             dict(op="procedural.inspect",args=dict(id="Vent")),
             dict(op="geometry.topology",args=dict(id="Diffuser",unit="mm"))]
    return steps,checks,inspect

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--commit",action="store_true",help="replace active project after preview checks")
    args=parser.parse_args()
    with Client() as c:
        steps,checks,inspect=build()
        report=c.checked_batch(steps,unit="mm",checks=checks,inspect=inspect,commit=args.commit)
        print(report["verification"])
        if args.commit:
            print(c.call("render.image",width=720,height=840,samples=8))

