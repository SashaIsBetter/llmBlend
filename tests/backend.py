"""Render evidence, strict hardware requests and update policy through MCP."""
from modeling import *

def exercise(c,backend):
    f=c.call
    meta=f("studio.status")
    assert meta["version"]==c.server["serverInfo"]["version"]
    assert not meta["managed"]
    deny(f,"studio.auto_update",enabled=True)
    f("project.create",name="Backend verification")
    f("precision.create",id="Panel",kind="box",size=[.4,.25,.15],unit="m",reference="synthetic")
    f("render.set_camera",eye=[.65,-.85,.55],target=[0,0,0],fov=35)
    deny(f,"render.audit",backend="reference",require_hardware=True)
    deny(f,"render.device",backend="dxr" if sys.platform=="darwin" else "metal")
    gpu=backend!="reference"
    opts=dict(backend=backend,width=160,height=120,seed=7,samples=3,bounces=1,verify=gpu)
    if gpu:
        report=f("render.device",backend=backend)
        print("Device",report)
        if report["hardware"]:
            opts["require_hardware"]=True
            assert f("render.device",backend=backend,require_hardware=True)["hardware"]
        else:
            assert backend=="metal"
            deny(f,"render.device",backend=backend,require_hardware=True)
            deny(f,"render.audit",**opts,require_hardware=True)
    for mode in ("beauty","normal","mask","depth","roughness","emission","metallic","albedo"):
        audit=f("render.audit",**opts,**{"pass":mode})
        info=audit["compute"]
        assert audit["pass"] and info["backend"]==backend,info
        if gpu:assert info["verified"] and info["rmse"]<=.002
        print(mode,info.get("rmse"),info.get("max_error"))
    still=f("render.image",**opts)
    assert still["sha256"]==f("render.audit",**opts)["sha256"]
    job=f("render.submit",**opts,start=0,end=1)["id"]
    for _ in range(600):
        result=f("job.status",id=job)
        if result["state"]!="running":break
        time.sleep(.1)
    assert result["state"]=="done",result
    assert f("job.verify",id=job,backend=backend,require_verified=gpu)["pass"]
    assert not f("job.verify",id=job,backend="wrong")["pass"]
    Path(result["paths"][1]).write_bytes(b"corrupt")
    proof=f("job.verify",id=job)
    assert not proof["pass"] and proof["frames"][0]["pass"] and not proof["frames"][1]["pass"]
    assert [row["frame"] for row in result["frames"]]==[0,1]
    for row in result["frames"]:
        assert row["sha256"]==still["sha256"] and row["compute"]["backend"]==backend
        if gpu:assert row["compute"]["verified"]
    print("PASS hardware policy, 8 passes, still and sequence verification")

if __name__=="__main__":
    folder=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/"app"
    with tempfile.TemporaryDirectory(dir=ROOT/"build") as temp:
        exe=Path(temp)/("app/llmblend" if sys.platform=="darwin" else "app/llmblend.exe")
        shutil.copytree(folder,exe.parent)
        try:
            with Client(exe) as c:exercise(c,sys.argv[2] if len(sys.argv)>2 else "reference")
        finally:
            subprocess.run([exe,"runtime.stop"],check=True)
            time.sleep(.3)

