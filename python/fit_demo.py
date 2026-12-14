"""Dimensioned sleeve and shaft example. Default invocation is a dry run."""
from llmblend import Client
import json, sys

def design() -> tuple[list[dict],list[dict]]:
    steps=[]
    def add(op,**args):
        steps.append(dict(op=op,args=args))
    add("project.create",name="Metric fit")
    add("material.create",id="Titanium",color="#92afc9",metallic=.72,roughness=.28)
    add("material.create",id="Brass",color="#eb9549",metallic=.66,roughness=.23)
    for id,diameter,height in [("Sleeve",20,12),("Bore",10,14),("Shaft",9.96,20)]:
        add("precision.create",id=id,unit="mm",kind="cylinder",diameter=diameter,
            height=height,chord_error=.00001,reference="Metric fit example drawing, revision 1",
            hidden=id=="Bore",material="Brass" if id=="Shaft" else "Titanium")
    add("geometry.boolean",id="Sleeve",tool="Bore",mode="difference")
    add("precision.align",id="Shaft",other="Sleeve",anchor="00-",other_anchor="00-",unit="mm")
    add("precision.frame",direction=[1,-1,.95],margin=1.04)
    checks=[
        dict(id="Sleeve",metric="size.x",value=20,tolerance=.000001),
        dict(id="Sleeve",metric="bore_size.x",axis="z",at=0,value=10,tolerance=.000001),
        dict(id="Sleeve",metric="holes",axis="z",at=0,value=1,tolerance=0),
        dict(id="Sleeve",metric="size.z",value=12,tolerance=.000001),
        dict(id="Shaft",metric="size.y",value=9.96,tolerance=.000001),
        dict(id="Shaft",other="Sleeve",metric="gap",value=.02,tolerance=.00001),
        dict(id="Shaft",other="Sleeve",metric="overlap_volume",value=0,tolerance=0),
        dict(id="Shaft",other="Sleeve",anchor="00-",other_anchor="00-",metric="distance",value=0,tolerance=.000001)]
    return steps,checks

if __name__=="__main__":
    with Client() as c:
        steps,checks=design()
        result=c.checked_batch(steps,unit="mm",checks=checks,commit="--commit" in sys.argv)
        print(json.dumps(result["verification"],indent=2))
        if "--commit" in sys.argv:
            print(c.call("render.image",width=720,height=720,samples=8))
