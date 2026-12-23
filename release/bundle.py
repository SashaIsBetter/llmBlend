"""Build an archive in a clean temporary directory. Never include user data."""
import json, os, platform, shutil, sys, zipfile, subprocess, tempfile, plistlib
from pathlib import Path
mac=sys.platform=="darwin"
target="macos-"+platform.machine() if mac else "windows-x64"
dist=Path("dist").resolve()
dist.mkdir(exist_ok=True)
archive=dist/("llmBlend-"+target+".zip")
def copy(src,dst):
    dst.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(src,dst)

with tempfile.TemporaryDirectory(dir="build") as d:
    root=Path(d).resolve()
    bundle=root/"llmBlend.app"
    resources=bundle/"Contents/Resources" if mac else root
    runtime=bundle/"Contents/MacOS" if mac else root/"app"
    files=["llmblend","viewer","engine"]
    if not mac:
        files=[f+".exe" for f in files]+["Qt6Core.dll","Qt6Gui.dll","Qt6Widgets.dll","platforms/qwindows.dll","trace.dxil","studio.vert.spv","studio.frag.spv","studio.hlsl.spv"]
    for file in files:copy(Path("app")/file,runtime/file)
    for file in ["README.md","PRD-STATUS.md","AGENTS.md","PHYSICS.md","PLATFORMS.md","STUDIO.md","MODELING.md","permissions.json"]:
        copy(file,resources/file)
    for file in Path("python").glob("*.py"):copy(file,resources/file)
    copy("release/update.py",resources/"update.py")
    for dep in ["JoltPhysics-5.3.0","manifold-3.2.1"]:copy(Path("deps")/dep/"LICENSE",resources/(dep+"-LICENSE.txt"))
    (resources/"data").mkdir(exist_ok=True)
    (resources/"data/tools.json").write_bytes(subprocess.check_output([Path("app")/files[0],"tools"]))
    meta=dict(repo=os.getenv("GITHUB_REPOSITORY",""),build=int(os.getenv("GITHUB_RUN_NUMBER","0")),target=target)
    (resources/"release.json").write_text(json.dumps(meta))
    if mac:
        import tomllib
        version=tomllib.loads(Path("Cargo.toml").read_text())["package"]["version"]
        info=dict(CFBundleName="llmBlend",CFBundleIdentifier="studio.llmblend.desktop",CFBundleExecutable="llmblend",CFBundlePackageType="APPL",CFBundleShortVersionString=version,CFBundleVersion=str(max(1,meta["build"])),LSMinimumSystemVersion="14.0",NSHighResolutionCapable=True)
        (bundle/"Contents/Info.plist").write_bytes(plistlib.dumps(dict(info,CFBundleExecutable="viewer")))
        subprocess.run(["macdeployqt",str(bundle),"-executable="+str(runtime/"engine"),"-always-overwrite","-no-strip"],check=True)
        (bundle/"Contents/Info.plist").write_bytes(plistlib.dumps(info))
        if not (bundle/"Contents/PlugIns/platforms/libqcocoa.dylib").is_file():
            raise RuntimeError("Qt Cocoa platform plugin missing")
        for binary in ["viewer","engine"]:
            libs=subprocess.check_output(["otool","-L",runtime/binary],text=True)
            # otool prints the inspected binary's absolute path as a heading.
            dependencies=[line.strip().split(" (compatibility version")[0]
                          for line in libs.splitlines()[1:] if line.strip()]
            external=[name for name in dependencies if not name.startswith(
                ("/System/Library/","/usr/lib/","@loader_path/","@executable_path/","@rpath/"))]
            if not dependencies or external:
                raise RuntimeError(f"Unexpected dependencies in {binary}: {external}")
        subprocess.run(["codesign","--deep","--force","--sign","-",bundle],check=True)
        subprocess.run(["codesign","--verify","--deep","--strict",bundle],check=True)
        subprocess.run(["ditto","-c","-k","--keepParent",bundle,archive],check=True)
    else:
        copy("Open Studio.cmd",root/"Open Studio.cmd")
        with zipfile.ZipFile(archive,"w",compression=zipfile.ZIP_DEFLATED) as z:
            for f in root.rglob("*"):
                if f.is_file():z.write(f,f.relative_to(root))

