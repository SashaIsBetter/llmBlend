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

def update(root):
    if (root/".git").exists() or (root/"updates.off").exists():return
    old=json.loads((root/"release.json").read_text())
    repo=old["repo"]
    if not re.fullmatch(r"[\w.-]+/[\w.-]+",repo) or not shutil.which("gh"):return
    info=json.loads(run("gh","api",f"repos/{repo}/releases/latest",timeout=6))
    match=re.fullmatch(r"build-(\d+)",info["tag_name"])
    if not match or int(match[1])<=old["build"]:return
    asset=next(x for x in info["assets"] if x["name"]=="llmBlend-"+old["target"]+".zip")
    with tempfile.TemporaryDirectory(dir=root) as d:
        package=Path(d)/asset["name"]
        run("gh","release","download",info["tag_name"],"--repo",repo,"--pattern",asset["name"],"--dir",d,timeout=180)
        stage=Path(d).resolve()/"next"
        extract(package,stage,asset["digest"])
        install(root,stage,old,int(match[1]))
if __name__=="__main__":
    try:update(Path(__file__).resolve().parent)
    except Exception as error:print("Update deferred",str(error),file=sys.stderr)

