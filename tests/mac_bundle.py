"""Check the actual assembled Mac release, isolated from the user's data."""
from pathlib import Path
import json,hashlib,os,sys,subprocess,tempfile,platform
base=Path(__file__).resolve().parents[1]
sys.path[:0]=[str(base/"release"),str(base/"python")]
import update
from llmblend import Client
archive=base/"dist"/("llmBlend-macos-"+platform.machine()+".zip")
digest="sha256:"+hashlib.sha256(archive.read_bytes()).hexdigest()
with tempfile.TemporaryDirectory(dir=base/"build") as d:
    root=Path(d).resolve()
    home=root/"home"
    os.environ["LLMBLEND_HOME"]=str(home)
    app=update.unpack_mac(archive,root/"installation",digest)
    exe=app/"Contents/MacOS/llmblend"
    meta=json.loads((app/"Contents/Resources/release.json").read_text())
    with Client(exe) as c:
        status=c.call("studio.status")
        print(status)
        assert status["release"]==meta and status["os"]=="macos"
        if status["managed"]:
            assert not c.call("studio.auto_update",enabled=False)["auto_update"]
            assert c.call("studio.auto_update",enabled=True)["auto_update"]
        assert c.call("render.audit",backend="reference",width=64,height=64)["pass"]
        try: device=c.call("render.device",backend="metal")
        except ValueError as exc:
            if "Metal ray tracing unavailable" not in str(exc):raise
            print("No Metal ray tracing device on runner")
        else:
            assert device["backend"]=="metal"
            print(device)
            subprocess.run([sys.executable,"tests/backend.py","app","metal"],check=True)
    before=(home/"data/active.llmb").read_bytes()
    candidate=update.unpack_mac(archive,root/"candidate",digest)
    old=dict(meta,build=meta["build"]-1)
    rollback=update.install_mac(app,candidate,old,meta["build"])
    assert Path(rollback).is_dir() and before==(home/"data/active.llmb").read_bytes()
    with Client(exe) as c:assert c.call("studio.status")["release"]==meta
    subprocess.run([exe,"runtime.stop"],check=True)
    print("PASS Mac archive, integrity, MCP and bundle replacement")

