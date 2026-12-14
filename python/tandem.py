"""Jade and coral dice. An original synthetic 20 mm design, built entirely via MCP."""
from llmblend import Client
import argparse, math, json, base64, shutil
from pathlib import Path

def grid(n=4):
    vertices=[]
    faces=[]
    for axis in range(3):
        for sign in (-1,1):
            for i in range(n):
                for j in range(n):
                    face=[]
                    for x,y in [(i,j),(i+1,j),(i+1,j+1),(i,j+1)]:
                        p=[0]*3
                        p[axis]=10*sign
                        p[(axis+1)%3]=20*x/n-10
                        p[(axis+2)%3]=20*y/n-10
                        if p not in vertices:vertices.append(p)
                        face.append(vertices.index(p))
                    faces.append(face[::sign])
    return vertices,faces

def dots():
    for count in range(1,7):
        axis=[2,0,1,1,0,2][count-1]
        sign=[1,1,-1,1,-1,-1][count-1]
        pattern=[]
        if count%2:pattern.append((0,0))
        if count>=2:pattern.extend([(-1,-1),(1,1)])
        if count>=4:pattern.extend([(-1,1),(1,-1)])
        if count==6:pattern.extend([(-1,0),(1,0)])
        for x,y in pattern:
            point=[0]*3
            point[axis]=sign*10
            point[(axis+1)%3]=x*4.375
            point[(axis+2)%3]=y*4.375
            yield point

def build(c,backend="auto"):
    f=c.call
    f("project.create",name="Tandem")
    for name,base,high in [("Jade","#006264","#28b6a7"),("Coral","#bb342b","#fd7750")]:
        f("material.create",id=name,color=base,roughness=.3)
        nodes=dict(local=dict(type="position"),frequency=dict(type="value",value=540),
            domain=dict(type="multiply",a="local",b="frequency"),veins=dict(type="noise",a="domain"),
            base=dict(type="value",value=base),high=dict(type="value",value=high),
            pigment=dict(type="mix",a="base",b="high",factor="veins"))
        f("material.graph",id=name,nodes=nodes,outputs=dict(color="pigment"))
    f("material.create",id="Slate",color="#243046",roughness=.66)
    f("precision.create",id="Floor",kind="box",unit="mm",size=[600,600,2],position=[0,0,-1],material="Slate",reference="Tandem study, mm")
    v,faces=grid()
    f("poly.create",id="One",unit="mm",vertices=v,faces=faces,material="Jade")
    f("multires.configure",id="One",level=3)
    def signature():return f("poly.inspect",id="One",unit="mm",count=1)["fingerprint"]
    f("multires.smooth",id="One",fingerprint=signature(),unit="mm",name="Polish",backend=backend,
       center=[0,0,0],radius=22,strength=.38,iterations=6,verify=True,tolerance=1e-9)
    marks=list(dots())
    f("multires.sculpt",id="One",fingerprint=signature(),unit="mm",name="Pips",max_displacement=.65,
      strokes=[dict(mode="inflate",radius=1.95,strength=-.30,path=[p]) for p in marks])
    sig=f("geometry.topology",id="One",unit="mm")["fingerprint"]
    for angle in [0,55,40,25,10]:
        args=dict(id="One",name="Enamel",fingerprint=sig,resolution=2048,padding=4,angle=angle,box=angle==0)
        try:
            f("project.batch",steps=[dict(op="uv.atlas",args=args)],
              inspect=[dict(op="uv.inspect",args=dict(id="One",strict=True,count=1))])
            break
        except ValueError:
            if angle==10:raise
    layout=f("uv.inspect",id="One",strict=True,count=1)
    projection=f("uv.project",id="One",points=marks,unit="mm",tolerance=1)
    assert projection["pass"],projection["max_distance"]
    ink=[]
    for sample in projection["samples"]:
        item=f("uv.inspect",id="One",start=sample["face"],count=1)["items"][0]
        ink.append(dict(path=[sample["uv"]],radius=.00138*item["density"],color="#fff1c8"))
    f("uv.paint",id="One",name="Enamel",fingerprint=projection["fingerprint"],marks=ink)
    f("scene.duplicate_object",id="One",new_id="Two")
    f("scene.modify",id="Two",material="Coral",rotation=[90,0,-15],position=[.011,.007,.010])
    f("scene.modify",id="One",rotation=[0,0,14],position=[-.012,-.006,.010])
    f("render.set_camera",eye=[.045,-.099,.075],target=[0,0,.010],fov=27)
    f("light.set",direction=[-3,-4,6],power=.92)
    f("light.rig",lights=[dict(type="area",color="#ffd9ad",power=.002,position=[.025,.04,.052],radius=.022),
                           dict(type="sun",color="#9cdfff",direction=[-4,2,-3],power=.45)])
    report=dict(projection=projection,layout=layout,layers=f("multires.inspect",id="One",unit="mm"),
                cage=f("poly.inspect",id="One",unit="mm",count=1,min_quad_ratio=1))
    checks=[dict(id=id,metric=metric,value=0,tolerance=0) for id in ("One","Two") for metric in
        ("boundary_edges","inconsistent_edges","nonmanifold_edges","degenerate_faces","genus")]
    checks.append(dict(id="One",metric="gap",other="Two",comparison="min",value=0.05,tolerance=0))
    report["checks"]=f("measure.verify",unit="mm",checks=checks)
    assert report["checks"]["pass"],report["checks"]
    return report

if __name__=="__main__":
    p=argparse.ArgumentParser()
    p.add_argument("--replace",action="store_true",help="replace the active project with Tandem")
    p.add_argument("--gpu",action="store_true")
    a=p.parse_args()
    if not a.replace:p.error("requires --replace. Save your scene first.")
    with Client() as c:
        print(json.dumps(build(c,"gpu" if a.gpu else "auto"),indent=2))
