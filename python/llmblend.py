"""Local llmBlend SDK. Each Client owns a stdio MCP session, sharing the active runtime."""
from __future__ import annotations
import json, subprocess, sys
from pathlib import Path
from typing import Any
ROOT = Path(__file__).resolve().parents[1]

class Client:
    def __init__(self, exe: Path = ROOT / "app/llmblend.exe") -> None:
        if sys.platform == "darwin" and exe.suffix == ".exe":
            exe = exe.with_suffix("")
            if ROOT.name=="Resources" and not exe.exists():
                exe=ROOT.parent/"MacOS/llmblend"
        self.process = subprocess.Popen([str(exe), "mcp"], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                        encoding="utf8", creationflags=getattr(subprocess,"CREATE_NO_WINDOW",0))
        self.seq = 0
        self.server = self.request("initialize", {"protocolVersion":"2025-06-18",
            "capabilities":{}, "clientInfo":{"name":"llmblend-sdk","version":"0.1"}})
        self.request("notifications/initialized", {}, True)
        self.tools = self.request("tools/list", {})["tools"]

    def request(self, method: str, params: dict, notify: bool=False) -> dict:
        self.seq += 1
        req = dict(jsonrpc="2.0", method=method, params=params)
        if not notify:
            req["id"] = self.seq
        self.process.stdin.write(json.dumps(req, allow_nan=False)+"\n")
        self.process.stdin.flush()
        if notify:
            return {}
        data = json.loads(self.process.stdout.readline())
        if data.get("id") != self.seq or "error" in data:
            raise RuntimeError(data)
        return data["result"]

    def call(self, op: str, **args: Any) -> Any:
        result = self.request("tools/call", {"name":op,"arguments":args})
        self.content = result["content"]
        if result.get("isError"):
            raise ValueError(self.content[0]["text"])
        return json.loads(self.content[0]["text"])

    def batch(self, edits: list[dict], revision: int | None=None) -> dict:
        return self.call("project.batch", steps=edits, **({} if revision is None else {"revision":revision}))

    def measure(self, id: str, unit: str, frame: float=0) -> dict:
        """Measure the evaluated object in world space."""
        return self.call("measure.object", id=id, unit=unit, frame=frame)

    def checked_batch(self, edits: list[dict], *, unit: str, checks: list[dict],
                      frame: float=0, commit: bool=False, revision: int | None=None, inspect: list[dict] | None=None) -> dict:
        """Preview by default. A commit rechecks the preview revision and every tolerance."""
        args = dict(steps=edits,unit=unit,checks=checks,frame=frame)
        if inspect is not None:
            args["inspect"]=inspect
        if revision is not None:
            args["revision"]=revision
        preview = self.call("project.preview",**args)
        if not commit:
            return preview
        if not preview["pass"]:
            raise ValueError({k:preview[k] for k in ("verification","constraints","inspections") if k in preview})
        args["revision"]=preview["revision"]
        return self.call("project.batch",**args)

    def __enter__(self) -> Client:
        return self

    def __exit__(self,*exc) -> None:
        self.process.stdin.close()
        self.process.wait(timeout=5)
        self.process.stdout.close()
