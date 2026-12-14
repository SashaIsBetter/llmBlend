"""Build a serviceable axial fan assembly through MCP."""
from math import cos, sin, pi
import base64, sys, time
from pathlib import Path
from llmblend import Client

def assembly() -> list[dict]:
    steps = []
    def add(op, **kw):
        steps.append(dict(op=op,args=kw))
    def mesh(id,kind,material,z=0,**kw):
        kw.setdefault("position",[0,0,z])
        add("geometry.create_mesh",id=id,kind=kind,material=material,**kw)
    def ring(name,material,z,points):
        mesh(name,"lathe",material,z,profile=points,segments=128)
    def bolt(i,angle,r,z):
        x,y=r*cos(angle),r*sin(angle)
        mesh(f"Seat {i:02}","cylinder","Rubber",position=[x,y,z],height=.055,radius=.14)
        mesh(f"Bolt {i:02}","cylinder","Chrome",position=[x,y,z+.044],height=.075,radius=.105,segments=6,
             rotation=[0,0,i*11],modifiers=[dict(type="bevel",width=.012)])
        mesh(f"Socket {i:02}","cylinder","Rubber",position=[x,y,z+.083],height=.005,radius=.05,segments=6)
    add("project.create",name="AX-09  /  Impeller".replace("/","-"))
    for id,c,m,r,e in [("Housing","#34465a",.75,.28,0),("Rubber","#101826",.08,.62,0),
        ("Chrome","#b6cbd6",.87,.24,0),("Titanium","#7993ab",.77,.29,0),
        ("Copper","#f16c29",.65,.24,0),("Signal","#ff8a38",.15,.25,1.6)]:
        add("material.create",id=id,color=c,metallic=m,roughness=r,emission=e)
    mesh("Chassis","box","Housing",-.23,size=[5.45,5.45,.64],modifiers=[dict(type="bevel",width=.32)])
    mesh("Bore","cylinder","Rubber",height=2,radius=2.27,segments=128,hidden=True)
    add("geometry.boolean",id="Chassis",tool="Bore",mode="difference")
    ring("Outer shroud","Titanium",0,[[2.25,-.56],[2.5,-.56],[2.55,-.49],[2.55,.25],[2.49,.32],[2.31,.32],[2.25,.24]])
    ring("Black gasket","Rubber",0,[[2.15,-.56],[2.25,-.56],[2.25,.24],[2.2,.28],[2.15,.18]])
    ring("Anodized lip","Copper",.33,[[2.31,-.02],[2.4,-.02],[2.4,.02],[2.32,.02]])
    mesh("Backplate","cylinder","Rubber",-.55,height=.09,radius=2.24,segments=128)
    for i in range(4):
        bolt(i,i*pi/2+pi/4,3.19,.115)
    for i in range(36):
        a=2*pi*i/36
        mesh(f"Index {i:02}","box","Signal" if i%9==0 else "Housing",
             position=[2.451*cos(a),2.451*sin(a),.323],size=[.065,.022,.01],rotation=[0,0,i*10])
    mesh("Rotor","cylinder","Housing",height=.64,radius=.73,segments=96,
         keys=[dict(frame=0,rotation=[0,0,0]),dict(frame=120,rotation=[0,0,720])])
    for i in range(11):
        mesh(f"Vane {i:02}","extrude","Titanium",parent="Rotor",height=.32,twist=8,divisions=6,
          profile=[[.55,-.21],[1.1,-.33],[1.64,-.27],[2.04,-.05],[2.05,.34],[1.68,.15],[1.22,.08],[.55,.18]],
          rotation=[0,0,360*i/11])
    ring("Hub collar","Copper",.24,[[.57,0],[.78,0],[.78,.12],[.74,.16],[.57,.16]])
    mesh("Hub","cylinder","Housing",.37,height=.25,radius=.63,top=.52,segments=96)
    mesh("Spindle","cylinder","Chrome",.51,height=.085,radius=.285,segments=6,modifiers=[dict(type="bevel",width=.03)])
    mesh("Cap","cylinder","Rubber",.555,height=.02,radius=.17,segments=64)
    mesh("Indicator","torus","Signal",.565,radius=.115,tube=.015)
    for i in range(6):
        a=2*pi*i/6
        mesh(f"Pin {i}","cylinder","Chrome",position=[.424*cos(a),.424*sin(a),.5],radius=.042,height=.02,segments=16)
    add("light.set",direction=[-3,-4,7],power=1.35)
    add("render.set_camera",eye=[3.65,-6.2,10.3],target=[0,0,0],fov=39)
    return steps

if __name__=="__main__":
    with Client() as c:
        print(c.server,len(c.tools),"MCP tools")
        t=time.perf_counter()
        print(c.batch(assembly()),round(1000*(time.perf_counter()-t),2),"ms")
        stats=c.call("scene.validate")
        print(sum(m["triangles"] for m in stats.values()),"triangles")
        t=time.perf_counter()
        result=c.call("render.image",width=960,height=800,samples=8,bounces=1)
        assert base64.b64decode(c.content[1]["data"])==Path(result["path"]).read_bytes()
        print(result,round(time.perf_counter()-t,3),"seconds")
        if "--save" in sys.argv:
            print(c.call("project.save",name="AX-09"))
        if "--show" in sys.argv:
            print(c.call("viewer.open"))
