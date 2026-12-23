"""Use identical, pinned source archives on both platforms."""
import re, hashlib, urllib.request, zipfile, sys
from pathlib import Path

deps=Path("deps")
deps.mkdir(exist_ok=True)
archives=re.findall(r"^Install-SourceArchive (\S+) (\S+) (\S+) ([0-9A-F]{64})",Path("setup.ps1").read_text(encoding="utf-8-sig"),re.M)
assert len(archives)==4
for org,repo,tag,sha in archives:
    if sys.platform=="darwin" and repo in ("glslang","Vulkan-Headers"):
        continue
    path=deps/(repo+".zip")
    if not path.exists():
        urllib.request.urlretrieve(f"https://codeload.github.com/{org}/{repo}/zip/refs/tags/{tag}",path)
    if hashlib.sha256(path.read_bytes()).hexdigest().upper()!=sha:
        raise ValueError("Unexpected archive checksum for "+repo)
    if not (deps/(repo+"-"+tag.lstrip("v"))).exists():
        with zipfile.ZipFile(path) as z:z.extractall(deps)

