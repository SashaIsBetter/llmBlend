# llmBlend 0.3 | Agent modeling guide

The Windows executable exposes 94 MCP operations. Studio shows the evaluated model. Author the new editing operations through MCP, the CLI or the Python client. All three use the same runtime. See data/tools.json for argument schemas, python/rill.py for an editable example and data/rill-report.json for the resulting measurements. The example uses synthetic design dimensions. Its checks cover selected geometry and dimensions, without assessing electrical or manufacturing safety.

## Try a guarded edit

Run this Python from the python directory. It creates a temporary sphere, retains a reference, sculpts a ridge, checks topology and limits the change in both directions. The active project stays intact. Use a project.create step only when intentionally starting a new project. In an existing assembly, start with project.inspect, measure.audit and measure.scene and preserve existing constraints.

~~~python
from llmblend import Client

def step(op, **args):
    return dict(op=op, args=args)

with Client() as c:
    revision = c.call("project.inspect")["revision"]
    edits = [
        step("project.create", name="Relief"),
        step("precision.create", id="Clay", kind="sphere", diameter=20,
             chord_error=.02, unit="mm", reference="Relief example design"),
        step("geometry.bake", id="Clay", new_id="Reference"),
        step("sculpt.layer", id="Clay", name="Ridge", unit="mm",
             require_effect=True, max_displacement=.25, strokes=[
                 dict(mode="draw", radius=2, strength=.02, spacing=.4,
                      direction=[0,0,1], pressure=[.3,1,.3],
                      path=[[-1,0,9.95],[0,0,10],[1,0,9.95]])])]
    checks = [dict(id="Clay", metric=m, value=0, tolerance=0) for m in
              ("boundary_edges","nonmanifold_edges","inconsistent_edges","degenerate_faces")]
    inspect = [
        step("modifier.inspect", id="Clay"),
        step("geometry.deviation", id="Clay", other="Reference",
             tolerance=.25, bounded=True, unit="mm")]
    result = c.checked_batch(edits, revision=revision, unit="mm",
                             checks=checks, inspect=inspect)
    print(result["pass"], result["inspections"][-1])
~~~

A direct MCP caller sends the same steps, unit, revision, checks and inspect to project.preview. Examine pass and each diagnostic. To persist a successful candidate, send the same request to project.batch using the preview revision. The SDK option commit=True performs both calls. A stale revision or failed check rejects the commit. Up to 32 native inspections run on the candidate. A diagnostic that lacks a pass field is informational. Enforce explicit metrics with checks. Use precision.lock for continuing requirements.

## Work in the right coordinates

- Specify the unit on every operation that accepts one. Supported units are um, mm, cm, m, in and ft. The batch unit governs checks. Geometry operations without a unit use metres. Angles use degrees and Z is up.
- geometry.faces, geometry.edges, sculpt.inspect, geometry.topology and geometry.deviation default to local space. For assembled parts use world=true and an explicit frame. Modeling operations take local coordinates. geometry.bake captures local geometry before pose and skin. Compare in the appropriate frame.
- Query geometry.topology for the evaluated local fingerprint, connectivity and quality. Query geometry.faces by direction and angle or center and radius. Page results with start and count. geometry.edges supports min_angle in degrees between normals. sculpt.inspect reports positions, normals, neighbors, valence and a curvature estimate. Requery after edits. A fingerprint binds indices to a particular local mesh. It cannot establish physical scale or world alignment.

## Shape a solid

- geometry.region takes triangle indices and fingerprint for a convex coplanar patch. inset is a fraction toward the centroid and distance is a signed extrusion. geometry.slide takes moves with index, adjacent toward and signed fraction of magnitude below one. Both reject stale selections.
- geometry.trim retains the positive side of a local plane and caps it. geometry.split also gives the other half a new_id. Check volumes and cross sections. geometry.loft joins consistently ordered equal-size rings with convex ends. geometry.sweep transports a circular profile along points with radius or per-point radii and optional twist.
- geometry.deform supports twist, bend, taper, shear, wave and seeded displace. Subdivide first to add bending resolution. geometry.lattice takes eight XYZ corner offsets ordered by the bits X=1, Y=2, Z=4. geometry.radial repeats about local Z. geometry.shrinkwrap projects to target triangles with strength and optional distance limit.
- geometry.remesh samples a signed distance field with spacing cell. Optional offset moves the level surface. wall creates an inner surface and must be at least two cells thick. The grid budget is 1.8 million cells. Fine features can disappear. Recheck topology, sections and worst deviation after reconstruction.
- modifier.inspect returns source definition and evaluated stack. modifier.update accepts a patch, including disabled for bypass. modifier.move uses a final zero-based index. modifier.remove removes one entry. Use revision checks when addressing the stack. geometry.bake makes a separate mesh and keeps the editable source.

## Author a sculpt

sculpt.layer takes a name, object id, unit and 1–256 strokes. Each stroke needs mode, path of 1–2,048 XYZ points, radius and strength. Use pressure in [0,1] per point. The engine interpolates dabs at spacing in radius multiples, default .25, up to 4,096 dabs. Positive and negative strengths have brush-specific effects. Start small because overlapping dabs accumulate.

| Intent | Mode and controls |
|---|---|
| Raise or carve | draw follows direction or normal. inflate follows normals. clay builds toward a plane. clay_strips needs direction. |
| Shape edges | pinch contracts laterally. crease adds a groove. blob expands. smooth averages neighbors. |
| Level | flatten and scrape require direction. scrape affects the positive side of the plane. |
| Move | grab, elastic and snake_hook require nonzero delta. pose rotates about direction by angle scaled by strength and weight. |
| Build relief | layer targets a height relative to the layer input. detail uses seeded noise with texture_scale. |
| Protect | mask with mask_mode add, subtract or replace affects subsequent strokes in this layer. Add uses maximum coverage. |

Set symmetry to any combination of xyz. Override per stroke. front_only requires a direction. falloff accepts smooth, linear, sharp, sphere or constant. A radial alpha array of 2–256 weights overrides falloff. Restrict by vertices or faces on fixed topology and supply fingerprint on the layer. Indexed strokes cannot use automatic refinement.

Use sculpt.adaptive to split long edges around a local sphere. Alternatively set edge_length and levels on a layer to refine its stroke area before evaluation. Pass limits can leave longer edges. Verify spacing. Layer opacity blends the final positions. Use require_effect to reject misses or zero net movement, max_displacement for a layer limit and reject_flips to reject reversed normals (default true). A normal reversal is measured relative to the input face. This test cannot exclude all self-intersections.

sculpt.stroke inserts, replaces or removes a stroke by modifier index and stroke_index. Inspect evaluation.modifiers for masked and moved counts, RMS and maximum displacement, the largest displacement witness in layer coordinates, normal reversals and per-stroke candidate, dab and touched counts. The witness vertex belongs to the layer input after refinement. Later operations can reindex it.

## Build a procedural graph

Call procedural.catalog for the current contracts. procedural.create takes id, unit, nodes, output and optional numeric parameters and material. A node references geometry by input and a second operand by tool. Use complete strings $name for parameters and @name for scalar math results, including inside vectors. Example arguments for a pierced plate follow.

~~~json
{
  "id":"Plate","unit":"mm","parameters":{"diameter":50,"ports":8},
  "nodes":{
    "r":{"type":"math","args":{"operation":"divide","a":"$diameter","b":2}},
    "disk":{"type":"cylinder","args":{"radius":"@r","height":3,"segments":128}},
    "cut":{"type":"cylinder","args":{"radius":2,"height":6,"segments":48}},
    "pattern":{"type":"radial","input":"cut","args":{"count":"$ports","radius":18}},
    "plate":{"type":"boolean","input":"disk","tool":"pattern","args":{"mode":"difference"}}
  },
  "output":"plate"
}
~~~

Use procedural.update with parameters {"ports":12} and check holes at Z=0 with value 12. Replace individual nodes by name, delete via remove or remove_parameters, and switch output in one transaction. All nodes and parameters must contribute to the geometry output. Cycles and unused branches fail. The object node references an external evaluated object with its local transform. procedural.terrain and procedural.metaballs also work as standalone sources. Keep seeds fixed when comparing variants.

procedural.inspect reports the graph definition, evaluation order, node keys, cache hits, triangle counts and volumes in graph units cubed. The worker cache uses resolved inputs, dependency keys and units with a 450,000 triangle cost budget. A cache hit can reflect prior validation. Graphs allow 256 nodes, 128 parameters and six million cumulative evaluated triangles. Patterns produce combined geometry. Large distributions can consume this budget quickly.

## Compare against a reference

geometry.deviation reports forward and reverse nearest-surface distances. Default sampling uses vertices and triangle centers. RMS weights samples equally. sampled_max is a lower estimate of the largest surface distance. Inspect witness and nearest for each direction. With tolerance supplied, a failing inspection prevents a batch commit.

For tighter checks supply bounded=true and tolerance. The engine finds a target triangle near each source patch center and projects all three corners to that triangle. Every interior point has a corresponding convex combination of the projections on that triangle. The largest corner distance therefore bounds the patch distance. Patches over budget are split into four and rechecked in both directions. depth defaults to 12, with up to 150,000 splits per direction.

- within_bound means upper_bound fits tolerance.
- outside means at least one measured sample exceeds tolerance.
- unresolved means the bound remains too loose. This blocks commit. Refine the comparison or inspect the mismatched region before proceeding.

Bounds use floating-point arithmetic on evaluated triangle surfaces. They do not certify an analytic CAD surface, topology, material thickness, real-world dimensions or absence of self-intersections. Use independent dimension checks, section counts, clearance and probe measurements. The included regression tests are in tests/modeling.py in the source workspace.

