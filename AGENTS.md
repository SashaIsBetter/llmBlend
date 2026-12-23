# llmBlend agent guide

The local MCP server is named llmblend. Its tools share the active project with Studio. The Python Client in python/llmblend.py also uses MCP. The service serializes edits and keeps automatic backups. Scripts can work headlessly.

## Dimensional workflows

1. Inspect project.inspect, measure.audit and measure.scene before changing an existing assembly. Inspect any saved constraints and use the returned revision when preparing edits. A reference label is provenance supplied by the creator. It does not establish that a dimension is correct.
2. Distinguish specified dimensions, derived dimensions, calibrated estimates and unknowns. Record the drawing, data sheet, measurement or design decision with the reference field on precision.create. If missing scale matters, obtain a known length or ask for it. Never present an invented dimension as measured. A single unscaled photo cannot establish depth. reference.calibrate returns a range for two spans at a verified common projected scale. Pixel error is the absolute uncertainty of each span. Allow for additional lens or perspective errors separately.
3. Native coordinates, legacy geometry operations, geometry.vertices, animation positions and OBJ coordinates are metres. A precision or measure operation with a unit argument accepts um, mm, cm, m, in or ft. Every call with physical quantities should specify its own unit when supported. The outer batch unit applies to checks only. Area and volume use the selected unit squared and cubed. Angles are degrees. Z is up.
4. Build a list of {op,args} steps. precision.create takes a box size or a round part diameter. Supply height for cylinders and chord_error for both spheres and cylinders. Chord error limits the inward radial deviation of the unscaled base mesh. Scaling and subsequent edits can change that error. Cylinder resolution is capped at 8,192 segments. Spheres are capped at 512 segments around the equator. Impossible budgets fail. Do not silently relax a supplied tolerance.
5. precision.fit sets scaled local extents before parent transforms and rotation. precision.align moves an object to a world anchor plus an offset, optionally on selected axes. Anchors include origin, center, vertex:N and three characters from -0+ for world bounding-box X, Y, Z. For example 00- is bottom center and +00 is the center of the positive X side. Box anchors can lie in empty space. Use measure.pair with surfaces enabled for real mesh clearance. Use precision.frame to fit a camera at frame zero, optionally with an aspect ratio and margin.
6. Run project.preview before project.batch on dimensional work. Include checks and an explicit unit in both calls, and reuse the preview revision. If a check fails, inspect actual and error, correct the geometry and repeat. A failed guarded commit leaves the active project unchanged. Client.checked_batch defaults to a dry run and performs both operations with commit=True. A project.create step replaces the active scene when committed.
7. Check the saved result with measure.verify. precision.lock stores a set of checks for one frame. Edits are rejected when they violate that set. precision.lock replaces any previous set. Preserve existing requirements when adding checks. precision.unlock removes them. Opening another file, creating a scene and undoing a lock change which constraints apply. Verify any additional frames separately.

## Choosing a measurement

- measure.object returns world axis-aligned bounds after modifiers, deformation, hierarchy and animation. local_size is evaluated before object transforms. Optional direction returns the span along a normalized world vector. For rotated parts, world bounds can exceed the length of any one edge.
- measure.scene includes visible geometry by default. Supply include_hidden or explicit ids for cutters. measure.pair reports delta from the first anchor to the second. Use surfaces=false for point distances on the same mesh. For distinct solids gap is the minimum surface separation and overlap_volume detects interference. Zero gap alone cannot distinguish contact from penetration.
- measure.interference checks selected objects or all visible objects. It reports intersecting pairs and gaps strictly below clearance. Zero clearance permits contact. Use smaller groups for assemblies exceeding 128 parts or 512 nearby pairs.
- measure.section takes a world axis and coordinate at. Inspect the contours and holes inside the part, away from coplanar boundary faces. A single bore_size.x check measures the hole's X span at that section. It does not prove circularity. Check multiple directions and sections where fit matters.
- measure.probe traces a segment through a single mesh. Choose endpoints outside the object, avoiding coincident edges and grazing contacts. Check complete_spans before using thicknesses. These lengths are along the probe direction. Oblique probes will overstate perpendicular wall thickness.
- measure.verify checks 1 to 256 requirements. Each needs id, metric, value and a nonnegative absolute tolerance. Signed error equals actual minus value. The comparison defaults to equal. min accepts values at least value minus tolerance. max accepts values at most value plus tolerance. For a strict minimum use tolerance zero. Pair metrics need other. Section metrics also need axis and at.

Example requirements in millimetres

~~~json
[
  {"id":"Sleeve","metric":"bore_size.x","axis":"z","at":0,"value":10,"tolerance":0.001},
  {"id":"Shaft","other":"Sleeve","metric":"gap","comparison":"min","value":0.019,"tolerance":0},
  {"id":"Shaft","other":"Sleeve","metric":"overlap_volume","value":0,"tolerance":0}
]
~~~

See python/fit_demo.py for all eight checks. The example uses synthetic design dimensions. data/fit-report.json is an evaluated report for the separate Verified fit project. The AX-09 demo predates source labels and has no verified physical reference.

The mesh engine uses double-precision source coordinates, transforms and measurements. Rig deformation, the viewport and offline shading still use single precision. Keep small geometry near the origin. Degenerate surfaces, extreme coordinate ratios and floating-point rounding can affect results. Measurements describe evaluated polygons. Physical manufacturing, material, loading and thermal tolerances require independent verification.


## Dynamics and render checks

Use [PHYSICS.md](PHYSICS.md) for SI conventions, bake identity, simulation.verify, agent.simulate and GPU error gates. Require both domain checks and target-specific tolerances. Check the reported backend. Reopen saved caches and compare their hashes. Mesh bounds, particle positions and reconstructed surfaces are distinct measurements.

## Agent modeling tools

Read STUDIO.md before cage, UV or production work. poly.inspect fingerprints apply to cage indices, geometry.topology fingerprints apply to evaluated mesh indices, and uv.inspect fingerprints apply to UV sets. agent.unwrap and agent.retopology are read-only searches. Only commit the returned batch after inspecting its checks and revision. For visual regression include render.audit in the inspect list. Recheck changes on the final frame and at delivery resolution. The Tandem dice use synthetic design inputs in python/tandem.py. That generator replaces the active project when run with --replace.

## Advanced modeling

Read MODELING.md for layer controls, procedural node contracts, spatial filters and comparison bounds. Use geometry.topology and paged geometry.faces, geometry.edges or sculpt.inspect before indexed edits. Supply the local fingerprint and project revision. Inspect modifier.inspect and procedural.inspect for numerical effects. For a reference mesh comparison, include geometry.deviation with bounded=true, an explicit tolerance, unit and appropriate world setting in the batch inspect array. Treat unresolved as a failed gate. Verify independent dimensions and topology as well. The Rill lamp is synthetic. Its editable recipes and checks are in python/rill.py.

## Render verification in 0.7

Query render.device with backend metal on Mac or dxr on Windows and require_hardware=true when mandatory. Use the same policy on render.audit, render.image and render.submit. Set verify=true to compare GPU output against the CPU reference. Inspect compute.backend, hardware, verified, rmse and max_error for the actual frame. After job.status reports done, call job.verify with the job id, backend and require_verified=true. Check pass and inspect failed frames. This checks saved file integrity and recorded evidence. Rerender to independently repeat the comparison. A valid hash cannot establish dimensional accuracy.
