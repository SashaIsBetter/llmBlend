"""Optional, trusted Python bridge. Install packages into integrations with setup.ps1."""
from __future__ import annotations
from pathlib import Path
import sys, re, time
from llmblend import Client, ROOT
sys.path.insert(0, str(ROOT / "integrations"))
from pxr import Usd, UsdGeom, UsdShade, Sdf, Gf
import MaterialX as mx
import PyOpenColorIO as ocio

def read_obj(path: Path) -> list[dict]:
    """Read polygonal geometry. Triangulation uses a fan for convex faces."""
    points, uv, objects = [], [], []
    for line in path.read_text(encoding="utf8").splitlines():
        parts = line.split("#")[0].split()
        if not parts:
            continue
        if parts[0] == "v":
            points.append(tuple(map(float, parts[1:4])))
        elif parts[0] == "vt":
            uv.append(tuple(map(float, parts[1:3])))
        elif parts[0] == "o":
            objects.append(dict(id=" ".join(parts[1:]),faces=[],vertices=[],st=[],indices={}))
        elif parts[0] == "f":
            if not objects:
                objects.append(dict(id="Imported",faces=[],vertices=[],st=[],indices={}))
            o = objects[-1]
            poly = []
            for token in parts[1:]:
                fields = token.split("/")
                idx = int(fields[0])
                if idx == 0:
                    raise ValueError("invalid OBJ index")
                idx = idx-1 if idx>0 else len(points)+idx
                if not 0 <= idx < len(points):
                    raise ValueError("invalid OBJ index")
                if idx not in o["indices"]:
                    o["indices"][idx] = len(o["vertices"])
                    o["vertices"].append(points[idx])
                    if len(fields)>1 and fields[1]:
                        t = int(fields[1])
                        o["st"].append(uv[t-1 if t>0 else t])
                poly.append(o["indices"][idx])
            for i in range(1,len(poly)-1):
                o["faces"].append([poly[0],poly[i],poly[i+1]])
    return [o for o in objects if o["faces"]]

def import_obj(client: Client, path: Path) -> dict:
    """Atomically add closed, outward oriented meshes from a trusted local file."""
    return client.batch([dict(op="geometry.create_mesh",args=dict(id=o["id"],kind="mesh",
        vertices=o["vertices"], faces=o["faces"])) for o in read_obj(path)])

def export(client: Client, frame: int=0) -> tuple[Path, Path]:
    """Export world-space meshes with preview materials, plus a MaterialX library."""
    doc = client.call("project.inspect")
    obj = Path(client.call("project.export",frame=frame)["path"])
    if client.call("project.inspect")["revision"] != doc["revision"]:
        raise RuntimeError("scene changed during export")
    usd, mtl = obj.with_suffix(".usda"), obj.with_suffix(".mtlx")
    if usd.exists() or mtl.exists():
        raise FileExistsError(usd)
    stage = Usd.Stage.CreateNew(str(usd))
    root = UsdGeom.Xform.Define(stage,"/Scene")
    stage.SetDefaultPrim(root.GetPrim())
    UsdGeom.SetStageUpAxis(stage,UsdGeom.Tokens.z)
    UsdGeom.SetStageMetersPerUnit(stage,1)
    lib = mx.createDocument()
    materials = {}
    srgb = ocio.ExponentWithLinearTransform()
    srgb.setGamma([2.4,2.4,2.4,1.0])
    srgb.setOffset([.055,.055,.055,0.])
    processor = ocio.Config.CreateRaw().getProcessor(srgb).getDefaultCPUProcessor()
    for i,(key,mat) in enumerate(doc["materials"].items()):
        name = f"m{i}_"+re.sub("[^a-zA-Z0-9_]","_",key)
        path = "/Scene/Looks/"+name
        material = UsdShade.Material.Define(stage,path)
        shader = UsdShade.Shader.Define(stage,path+"/Surface")
        shader.CreateIdAttr("UsdPreviewSurface")
        color = processor.applyRGB([b/255 for b in bytes.fromhex(mat["color"].lstrip("#"))])
        shader.CreateInput("diffuseColor",Sdf.ValueTypeNames.Color3f).Set(Gf.Vec3f(*color))
        node = lib.addNode("standard_surface",name,"surfaceshader")
        node.setInputValue("base_color",mx.Color3(*color),"color3")
        for field,dest,default in [("metallic","metalness",0.),("roughness","specular_roughness",.45)]:
            value = float(mat.get(field,default))
            shader.CreateInput(field,Sdf.ValueTypeNames.Float).Set(value)
            node.setInputValue(dest,value,"float")
        material.CreateSurfaceOutput().ConnectToSource(shader.ConnectableAPI(),"surface")
        materials[key] = material
    count = 0
    for i,o in enumerate(read_obj(obj)):
        name = f"g{i}_"+re.sub("[^a-zA-Z0-9_]","_",o["id"])
        mesh = UsdGeom.Mesh.Define(stage,"/Scene/"+name)
        mesh.GetPrim().SetDisplayName(o["id"])
        mesh.CreatePointsAttr(o["vertices"])
        mesh.CreateFaceVertexCountsAttr([3]*len(o["faces"]))
        mesh.CreateFaceVertexIndicesAttr([j for face in o["faces"] for j in face])
        mesh.CreateSubdivisionSchemeAttr("none")
        if len(o["st"])==len(o["vertices"]):
            UsdGeom.PrimvarsAPI(mesh).CreatePrimvar("st",Sdf.ValueTypeNames.TexCoord2fArray,"vertex").Set(o["st"])
        key = doc["objects"][o["id"]].get("material")
        if key:
            UsdShade.MaterialBindingAPI.Apply(mesh.GetPrim()).Bind(materials[key])
        count += 1
    stage.GetRootLayer().Save()
    mx.writeToXmlFile(lib,str(mtl))
    del stage
    check = Usd.Stage.Open(str(usd))
    assert sum(p.IsA(UsdGeom.Mesh) for p in check.Traverse()) == count
    verified = mx.createDocument()
    mx.readFromXmlFile(verified,str(mtl))
    assert len(verified.getNodes()) == len(materials)
    return usd, mtl

if __name__=="__main__":
    with Client() as c:
        print(*export(c),sep="\n")
