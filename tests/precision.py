"""Dimensional QA against disposable copies of the native engine and MCP runtime."""
import sys, math, tempfile, shutil, subprocess, time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/"python"))
from llmblend import Client
from fit_demo import design

def close(actual, expected, tolerance=1e-9):
    assert math.isclose(actual,expected,abs_tol=tolerance,rel_tol=0),(actual,expected)

def reject(fn,*args,**kw):
    try:
        fn(*args,**kw)
    except ValueError as e:
        return str(e)
    raise AssertionError("invalid operation accepted")

def test(c):
    f=c.call
    assert len(c.tools)>=64
    f("project.create",name="Units")
    reject(f,"precision.create",id="Ambiguous",kind="box",size=[1,2,3])
    reject(f,"precision.create",id="Ambiguous",kind="box",size=[1,2,3],unit="yards")
    f("precision.create",id="Datum",kind="box",size=[1,2,3],unit="in",rotation=[0,0,90],position=[5,6,7])
    for unit,k in dict(mm=25.4,cm=2.54,m=.0254,um=25400,ft=1/12,**{"in":1}).items():
        r=c.measure("Datum",unit)
        close(r["size"][0],2*k)
        close(r["size"][1],k)
        close(r["volume"]/k**3,6)
    r=f("measure.object",id="Datum",unit="in",direction=[1,1,0])
    close(r["projection"]["span"],3/math.sqrt(2))
    f("precision.create",id="Child",kind="box",size=[1.234567891,2,3],unit="mm",parent="Datum")
    f("precision.align",id="Child",other="Datum",unit="mm",anchor="-00",other_anchor="+00",offset=[.015,0,0])
    close(f("measure.pair",id="Datum",other="Child",unit="um")["gap"],15,1e-7)
    close(c.measure("Child","mm")["size"][1],1.234567891)
    f("precision.fit",id="Child",unit="mm",size=[2,1,3])
    close(c.measure("Child","mm")["size"][0],1)
    f("animation.add_keyframe",id="Child",frame=0,position=[0,0,0])
    f("animation.add_keyframe",id="Child",frame=20,position=[.01,0,0])
    close(c.measure("Child","mm",10)["center"][1],157.4)
    reject(f,"precision.align",id="Child",other="Datum",anchor="center",other_anchor="center",unit="m")
    reject(f,"precision.align",id="Datum",other="Child",anchor="center",other_anchor="center",unit="m")
    reference=dict(unit="mm",reference_length=100,length_error=.1,reference_pixels=500,target_pixels=125,pixel_error=1)
    reject(f,"reference.calibrate",same_scale=False,**reference)
    result=f("reference.calibrate",same_scale=True,**reference)
    close(result["value"],25)
    assert result["min"]<25<result["max"]
    f("precision.create",id="Ball",unit="mm",kind="sphere",diameter=8,chord_error=.01)
    close(c.measure("Ball","mm")["size"][0],8)
    reject(f,"precision.create",id="Impossible",unit="mm",kind="cylinder",diameter=100,height=1,chord_error=1e-10)
    steps,checks=design()
    before=f("project.inspect")
    for s in steps:
        if s["op"]=="precision.create":
            s["args"]["chord_error"]=.0004
    preview=c.checked_batch(steps,unit="mm",checks=checks)
    assert not preview["pass"]
    failure=next(ch for ch in preview["verification"]["checks"] if not ch["pass"])
    print("Rejected coarse mesh",failure)
    assert failure["metric"]=="gap"
    assert "transaction discarded" in reject(f,"project.batch",steps=steps,unit="mm",checks=checks)
    assert before==f("project.inspect")
    steps,checks=design()
    result=c.checked_batch(steps,unit="mm",checks=checks,commit=True)
    assert result["verification"]["pass"]
    reject(c.batch,steps,revision=before["revision"])
    print("Verified refined mesh",next(ch for ch in result["verification"]["checks"] if ch["metric"]=="gap"))
    section=f("measure.section",id="Sleeve",unit="mm",axis="z",at=0)
    assert section["holes"]==1
    close(section["area"],75*math.pi,.001)
    probe=f("measure.probe",id="Sleeve",unit="mm",start=[-15,0,0],end=[15,0,0])
    assert len(probe["hits"])==4 and probe["complete_spans"]
    for wall in probe["thicknesses"]:
        close(wall,5)
    assert len(f("measure.scene",unit="mm")["objects"])==2
    assert f("measure.scene",unit="mm",ids=["Bore"])["objects"]["Bore"]["hidden"]
    close(c.measure("Bore","mm")["size"][0],10)
    f("precision.lock",unit="mm",checks=checks)
    assert f("measure.audit")["saved_verification"]["pass"]
    assert not f("measure.audit")["missing_references"]
    assert f("measure.interference",unit="mm",clearance=.019)["pass"]
    assert len(f("measure.interference",unit="mm",clearance=.02)["violations"])==1
    saved=f("project.inspect")
    reject(f,"scene.modify",id="Shaft",position=[.0001,0,.004])
    assert f("project.inspect")==saved
    f("project.save",name="Metric")
    f("precision.unlock")
    f("scene.modify",id="Shaft",position=[.0001,0,.004])
    collision=f("measure.pair",id="Sleeve",other="Shaft",unit="mm")
    assert collision["gap"]==0 and collision["overlap_volume"]>0
    f("project.open",name="Metric")
    assert f("project.inspect")["constraints"]["checks"]==checks
    reject(f,"scene.modify",id="Shaft",scale=[2,1,1])
    reject(f,"measure.verify",unit="mm",checks=[dict(id="Sleeve",metric="size",value=99,tolerance=0)])
    reject(f,"measure.verify",unit="mm",checks=[dict(id="Sleeve",metric="size.x",value=20,tolerance=-1)])
    reject(f,"measure.verify",unit="mm",checks=[])
    assert f("measure.verify",unit="mm",checks=checks)["pass"]
    print("PASS dimensions, probes, units, transforms, fit, locks, atomic edits and restore")

if __name__=="__main__":
    folder=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/"app"
    with tempfile.TemporaryDirectory(dir=ROOT/"build") as temp:
        exe=Path(temp)/("app/llmblend" if sys.platform=="darwin" else "app/llmblend.exe")
        shutil.copytree(folder,exe.parent)
        try:
            with Client(exe) as c:
                test(c)
        finally:
            subprocess.run([exe,"runtime.stop"],check=True)
            time.sleep(.25)
