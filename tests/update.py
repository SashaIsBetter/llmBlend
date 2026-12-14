"""Exercise installed release replacement in an isolated temporary directory."""
import sys, tempfile, hashlib, shutil, json, zipfile
from pathlib import Path
base=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(base/"release"))
import update
target=sys.argv[1] if len(sys.argv)>1 else "windows-x64"
archive=base/"dist"/("llmBlend-"+target+".zip")
digest="sha256:"+hashlib.sha256(archive.read_bytes()).hexdigest()
with tempfile.TemporaryDirectory(dir=base/"build") as tmp:
    root=Path(tmp).resolve()/"install"
    update.extract(archive,root,digest)
    data=root/"data/project-personal.llmb"
    data.write_bytes(b"preserve this")
    def candidate(number):
        stage=root/("staged"+str(number))
        update.extract(archive,stage,digest)
        old=json.loads((root/"release.json").read_text())
        (stage/"release.json").write_text(json.dumps(dict(old,build=number)))
        return stage,old
    try:update.extract(archive,root/"invalid","sha256:00")
    except ValueError:pass
    else:raise AssertionError("accepted wrong hash")
    stage,old=candidate(101+json.loads((root/"release.json").read_text())["build"])
    n=old["build"]+101
    update.install(root,stage,old,n)
    assert data.read_bytes()==b"preserve this"
    stage,old=candidate(n+1)
    assert old["build"]==n
    (stage/"PHYSICS.md").unlink()
    try:update.install(root,stage,old,n+1)
    except FileNotFoundError:pass
    else:raise AssertionError("incomplete upgrade")
    assert data.read_bytes()==b"preserve this" and (root/"PHYSICS.md").is_file()
    assert json.loads((root/"release.json").read_text())==old
    assert (root/"app").is_dir() and (root/"python").is_dir()
    print("PASS release integrity, upgrade, data preservation and rollback")

