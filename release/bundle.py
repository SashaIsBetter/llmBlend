"""Assemble only a clean runtime, reproducible from a source checkout."""
import json, os, platform, shutil, sys, zipfile, subprocess
from pathlib import Path
mac=sys.platform=="darwin"
target="macos-"+platform.machine() if mac else "windows-x64"
root=Path("dist")/target
root.mkdir(exist_ok=True,parents=True)
def copy(src,dst):
    dst.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(src,dst)
files=["llmblend","viewer","engine"]
if not mac:files=[f+".exe" for f in files]+["Qt6Core.dll","Qt6Gui.dll","Qt6Widgets.dll","platforms/qwindows.dll","trace.dxil"]
for file in files+["studio.vert.spv","studio.frag.spv","studio.hlsl.spv"]:
    copy(Path("app")/file,root/"app"/file)
for file in ["README.md","PRD-STATUS.md","AGENTS.md","PHYSICS.md","PLATFORMS.md","STUDIO.md","MODELING.md","permissions.json"]:
    copy(file,root/file)
for file in Path("python").glob("*.py"): copy(file,root/file)
copy("release/update.py",root/"update.py")
for dep in ["JoltPhysics-5.3.0","manifold-3.2.1"]:copy(Path("deps")/dep/"LICENSE",root/(dep+"-LICENSE.txt"))
(root/"data").mkdir(exist_ok=True)
(root/"data/tools.json").write_bytes(subprocess.check_output([root/"app"/files[0],"tools"]))
if mac:
    app=root/"llmBlend.app/Contents"
    launch=app/"MacOS/Studio"
    copy("release/launch-mac",launch)
    launch.chmod(0o755)
    import plistlib
    (app/"Info.plist").write_bytes(plistlib.dumps(dict(CFBundleName="llmBlend",CFBundleIdentifier="studio.llmblend.desktop",CFBundleExecutable="Studio",CFBundlePackageType="APPL",CFBundleVersion="1")))
else:copy("Open Studio.cmd",root/"Open Studio.cmd")
meta=dict(repo=os.getenv("GITHUB_REPOSITORY",""),build=int(os.getenv("GITHUB_RUN_NUMBER","0")),target=target)
(root/"release.json").write_text(json.dumps(meta))
with zipfile.ZipFile(root.parent/("llmBlend-"+target+".zip"),"w",compression=zipfile.ZIP_DEFLATED) as archive:
    for f in root.rglob("*"):
        if f.is_file() and ("data" not in f.parts or f.name=="tools.json"):archive.write(f,f.relative_to(root))

