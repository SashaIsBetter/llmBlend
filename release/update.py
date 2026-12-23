"""Update installed releases at launch. Trust is anchored in the original GitHub repository."""
from pathlib import Path
import hashlib,json,os,re,shutil,stat,subprocess,sys,tempfile,zipfile

def run(*cmd,timeout=15):
    # A newly spawned background service can keep inherited Windows pipes open.
    with tempfile.TemporaryFile() as output:
        subprocess.run(cmd,stdout=output,stderr=subprocess.DEVNULL,timeout=timeout,check=True)
        output.seek(0)
        return output.read()
def extract(path,dest,digest):
    if "sha256:"+hashlib.sha256(path.read_bytes()).hexdigest()!=digest:
        raise ValueError("GitHub asset digest mismatch")
    with zipfile.ZipFile(path) as archive:
        if sum(i.file_size for i in archive.infolist())>500_000_000:
            raise ValueError("oversized release")
        for i in archive.infolist():
            target=(dest/i.filename).resolve()
            if dest not in target.parents or "\\" in i.filename or ":" in i.filename or stat.S_ISLNK(i.external_attr>>16):
                raise ValueError("invalid asset path")
            archive.extract(i,dest)
            if i.external_attr>>16 & 0o111 and target.is_file():target.chmod(0o755)

def install(root,stage,old,build):
    new=json.loads((stage/"release.json").read_text())
    if new!=dict(old,build=build) or build<=old["build"]:raise ValueError("unexpected release")
    exe="app/llmblend.exe" if os.name=="nt" else "app/llmblend"
    if json.loads(run(stage/exe,"tools"))!=json.loads((stage/"data/tools.json").read_bytes()):raise ValueError("tool catalog mismatch")
    history=json.loads(run(root/exe,"project.history"))
    if history["undo"] or history["redo"] or history.get("viewer") or history.get("busy"):raise ValueError("active session, update deferred")
    run(root/exe,"runtime.stop")
    import time
    time.sleep(.6)
    backup=Path(tempfile.mkdtemp(dir=root,prefix="rollback-"+str(old["build"])+"-"))
    moved=[]
    try:
        for item in ["app","python","data/tools.json","PLATFORMS.md","PHYSICS.md","AGENTS.md","README.md","STUDIO.md","MODELING.md","PRD-STATUS.md","release.json"]:
            before=root/item
            if before.is_symlink() or root not in before.resolve().parents:raise ValueError("unsafe installation")
            after=stage/item
            saved=backup/item
            saved.parent.mkdir(parents=True,exist_ok=True)
            if before.exists():before.rename(saved)
            moved.append((before,saved,after))
            after.rename(before)
        run(root/exe,"tools")
    except Exception:
        for before,saved,after in reversed(moved):
            if before.exists():before.rename(after)
            if saved.exists():saved.rename(before)
        raise

def unpack_mac(path,dest,digest):
    if "sha256:"+hashlib.sha256(path.read_bytes()).hexdigest()!=digest:
        raise ValueError("GitHub asset digest mismatch")
    with zipfile.ZipFile(path) as z:
        if sum(i.file_size for i in z.infolist())>1_000_000_000:
            raise ValueError("oversized release")
        for item in z.infolist():
            p=Path(item.filename)
            if p.is_absolute() or ".." in p.parts or not p.parts or p.parts[0] not in ("llmBlend.app","__MACOSX"):
                raise ValueError("unexpected bundle path")
            if stat.S_ISLNK(item.external_attr>>16):
                link=Path(z.read(item).decode())
                if link.is_absolute() or (dest/"llmBlend.app") not in (dest/p.parent/link).resolve().parents:
                    raise ValueError("external framework reference")
    run("/usr/bin/ditto","-x","-k",path,dest,timeout=90)
    app=dest/"llmBlend.app"
    run("/usr/bin/codesign","--verify","--deep","--strict",app,timeout=60)
    return app

def install_mac(app,candidate,old,build):
    resources=candidate/"Contents/Resources"
    if build<=old["build"] or json.loads((resources/"release.json").read_text())!=dict(old,build=build):
        raise ValueError("unexpected release")
    exe="Contents/MacOS/llmblend"
    if json.loads(run(candidate/exe,"tools"))!=json.loads((resources/"data/tools.json").read_bytes()):
        raise ValueError("tool catalog mismatch")
    history=json.loads(run(app/exe,"project.history"))
    if history["undo"] or history["redo"] or history.get("viewer") or history.get("busy"):
        raise ValueError("session active")
    run(app/exe,"runtime.stop")
    backup=Path(tempfile.mkdtemp(dir=app.parent,prefix=".llmBlend-previous-"))/app.name
    app.rename(backup)
    try:
        candidate.rename(app)
        run(app/exe,"tools")
    except Exception:
        if app.exists():app.rename(candidate)
        backup.rename(app)
        raise
    return str(backup)

def update(root,home=None):
    home=home or root
    if (home/".git").exists() or (home/"updates.off").exists():return "disabled"
    settings=home/"data/update-settings.json"
    if settings.exists() and not json.loads(settings.read_text()).get("enabled",False):return "disabled"
    old=json.loads((root/"release.json").read_text())
    repo=old["repo"]
    if not re.fullmatch(r"[\w.-]+/[\w.-]+",repo):return "unmanaged"
    if not shutil.which("gh"):return "gh unavailable"
    info=json.loads(run("gh","api","--hostname","github.com",f"repos/{repo}/releases/latest",timeout=10))
    match=re.fullmatch(r"build-(\d+)",info["tag_name"])
    if not match or int(match[1])<=old["build"]:return "current"
    asset=next(x for x in info["assets"] if x["name"]=="llmBlend-"+old["target"]+".zip")
    mac=sys.platform=="darwin"
    app=root.parent.parent if mac else root
    with tempfile.TemporaryDirectory(dir=app.parent if mac else app) as d:
        package=Path(d)/asset["name"]
        run("gh","release","download",info["tag_name"],"--repo","github.com/"+repo,"--pattern",asset["name"],"--dir",d,timeout=180)
        stage=Path(d).resolve()/"next"
        if mac:
            candidate=unpack_mac(package,stage,asset["digest"])
            install_mac(app,candidate,old,int(match[1]))
        else:
            extract(package,stage,asset["digest"])
            install(root,stage,old,int(match[1]))
    return "installed "+info["tag_name"]

if __name__=="__main__":
    import time
    root=Path(__file__).resolve().parent
    home=Path(os.environ.get("LLMBLEND_HOME",root)) if sys.platform=="darwin" else root
    try:
        result=update(root,home)
    except Exception as error:
        result="deferred "+str(error)[:400]
        print("Update deferred",str(error),file=sys.stderr)
    data=home/"data"
    data.mkdir(exist_ok=True)
    temp=data/("update-status-%d.tmp"%os.getpid())
    temp.write_text(json.dumps(dict(checked_at=int(time.time()),result=result)))
    temp.replace(data/"update-status.json")

