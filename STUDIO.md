# llmBlend 0.4.1 | Agent editing and production

Open Tandem in Studio for the synthetic ceramic dice. The saved scene contains editable cage geometry, two detail layers per die, two material graphs, UV corner data, editable paint marks and studio lights. The MP4 is a separate turntable render with a temporary pivot. The active project is shared by all MCP sessions under one installation. Run examples that create projects in a separate extracted copy if you need to preserve ongoing work.

Use data/tools.json for the complete input schemas and MODELING.md for units, stack operations, brushes and bounded comparisons. The new tools use the same Client.call and project.preview interfaces. The native viewer shows evaluated geometry. Author the advanced features through MCP or Python.

## Three independent index spaces

| Query | Coordinates and indices | Binding |
|---|---|---|
| poly.inspect | Editable polygons at the requested subdivision level, before subsequent modifiers | Its fingerprint at level 0 for poly.edit and retopo.relax. Active level for multires.sculpt and multires.smooth. |
| geometry.topology, geometry.faces | Final triangles. Use geometry.faces indices for the vertex numbers of a triangle. | Local geometry fingerprint for uv.atlas. |
| uv.inspect | Face is the evaluated triangle number. Corner is 0, 1 or 2. | Its UV fingerprint for uv.edit, uv.pack and uv.paint. |

Use the revision from project.inspect as a second guard on batches. Re-read indices after changing geometry, order or subdivision level. Each method with a unit takes its own unit. A pose or object scale can change the measured result. Use measure.object and measure.verify for the final world geometry.

## Read-only candidate search

In the python folder, with Tandem open, the following asks the agent tools to evaluate alternative UV layouts on a new set. It leaves the current scene unchanged.

~~~python
from llmblend import Client

with Client() as c:
    before = c.call("project.inspect")
    c.call("measure.audit")
    c.call("measure.scene", unit="mm")
    plan = c.call("agent.unwrap", id="One", name="Trial", resolution=2048,
                  padding=4, max_stretch=2.5)
    print(plan["attempts"])
    if plan["pass"]:
        assert plan["batch"]["revision"] == before["revision"]
        print(c.call("project.preview", **plan["batch"])["pass"])
~~~

For a deliberate commit, call project.batch with the returned batch as the arguments. A failed search has batch=null. Inspect reported errors and measured values before changing a tolerance. The search covers box projection and planar chart angles 60, 45, 30, 15, 5 and 0 degrees. Ranking minimizes maximum stretch. For a fixed texel requirement include density, in pixels per local metre.

agent.retopology takes id, new_id, unit, targets (up to twelve triangle budgets), tolerance, min_quad_ratio in [0,1], optional max_faces, angle, all_quads and checks. Each attempt previews retopo.create, checks boundary, degeneracy and winding counts, measures quad ratio and gates the bidirectional bounded deviation. It minimizes actual polygon count among passing candidates. Targets guide simplification and can be missed. Use max_faces to enforce a firm cap. Costs depend on triangle count and surface distance tolerance. The two automatic searches reject unresolved results.

## Polygon modeling and retopology

poly.create accepts local XYZ vertices and outward integer loops of 3 to 256 corners. Supply a closed, consistently wound solid. Faces can be triangles, quads or larger polygons. The native scene stores loops and tessellates for the solid engine, measurements, viewport and OBJ export. poly.inspect returns both vertex and face pages using the same start and count. The returned face_count, quads and quad_ratio describe editable polygons. geometry.topology reports triangle quality. Do both checks.

Use poly.loop with edge [a,b] to trace opposite edges. poly.edit takes a base fingerprint, unit and mode.

| Mode | Additional arguments |
|---|---|
| move | moves is a list of {index,position}. Optional mirror is x, y or z with a matching tolerance. Missing or ambiguous partners fail. |
| loop_cut | edge and optional fraction in (0,1). A closed quad strip is required. |
| split | face and diagonal edge between two non-adjacent corners. |
| triangulate | face to replace with triangles. |
| dissolve | edge between adjacent faces to combine. |
| collapse | edge and optional fraction for the merged position. |
| bridge | face and other_face must be disjoint facing caps of equal size. twist offsets the closest pairing by a number of corners. |
| inset or extrude | face, inset fraction toward centroid and signed distance along the normal. Use simple convex faces. |
| replace | Entire vertices and faces arrays. |

retopo.create makes a new object from the evaluated local mesh. It optionally simplifies via tolerance or target, then joins convex triangle pairs by angle and corner quality. all_quads=true applies a linear split across the mesh if triangles remain. This can increase count substantially. retopo.relax applies tangential smoothing with nearest-triangle projection to tool in a shared local frame. Set pins to fixed base indices and control iterations, strength and snap. Verify fit against the reference and inspect pole locations. Automatic pairing does not infer muscle flow, animation intent or ideal deformation loops.

## Multiresolution sculpting and GPU

1. Start with a cage. multires.configure sets level 0–7 and scheme catmull or linear. Catmull-Clark smooths the closed cage. Linear retains the planar patches. Each refinement is capped at 500,000 quads.
2. Inspect the desired level with poly.inspect. multires.sculpt uses its fingerprint, a name, unit and strokes as in MODELING.md. Sculpting captures sparse local XYZ deltas at that level. This is fixed-topology sculpting. The layer stores measured displacements. For replayable strokes use sculpt.layer instead.
3. multires.smooth takes center, radius, strength, iterations, fingerprint and name. backend gpu requires a double-precision OpenCL GPU. cpu forces CPU. auto tries GPU and reports any fallback. verify=true repeats the GPU operation on CPU and enforces tolerance on the maximum positional difference. Use backend gpu when processor identity matters. max_displacement limits the change in either operation.
4. multires.inspect lists per-level counts, layer capture units, maximum change and compute diagnostics. Supply name to page stored deltas in the query unit. The diagnostic maximum is at capture opacity. Use multires.layer to change opacity or remove a layer.
5. Lowering level hides finer layers. Raising it replays them in subdivision order. Base moves preserve the stored local vectors. A major reshaping can change the direction of relief relative to the surface. Remove detail before connectivity changes or switching schemes. Use geometry.deviation against a separate reference, plus dimensional checks at the delivery level.

The GPU path covers weighted Laplacian smoothing. Subdivision and general brushes run on the CPU. See [PHYSICS.md](PHYSICS.md) for GPU offline rendering in 0.5.0. GPU startup, transfers, verification and serialization have costs. Small edits can be faster on CPU. A CPU comparison measures agreement between implementations and cannot establish real-world accuracy.

## Texture coordinates, baking and painting

uv.atlas creates or regenerates a named set from final triangles. Provide seams as evaluated vertex pairs. Use angle for connected planar chart projection or box=true for principal axes. Packing places chart rectangles in a padded grid. resolution is the reference texture width in pixels. padding is pixels on each side. tile selects one UDIM tile, starting at 1001, per set. uv.pack repositions charts and can set density. uv.select changes the active set or removes a set. The active set writes individual corner texture indices to OBJ. Its geometry fingerprint protects against reusing coordinates on a changed mesh. Remove affected sets before changing geometry, then regenerate. Save a copy before removing paint.

uv.edit accepts changes of {face,corner,uv} or a chart with scale, angle and offset. uv.inspect includes the chart count, signed UV areas, stretch, density, overlap pairs and up to 32 witnesses. Stretch is the ratio of the two singular values of the local surface-to-UV mapping. One is ideal. Density uses area ratios. strict=true rejects collapsed, flipped, overlapping or out-of-tile faces. Shared boundaries within numerical tolerance do not count as overlaps. Also set max_stretch, min_density or max_density when needed. Charts can be fragmented and the grid can leave unused area.

uv.project takes local points and returns closest surface positions, distances, triangle IDs, barycentric weights and interpolated UVs. tolerance limits the largest projection distance. A point on a seam may have multiple valid UV locations. Verify the returned face and chart before painting.

uv.paint takes marks with absolute UV paths, radius in pixels, color, optional opacity, hardness and erase. reset=true replaces the list. To remove a mark, fetch uv.inspect, edit marks and replace using the current fingerprint. A painted layout is protected from repacking. The paint canvas is capped at 4096 square. uv.bake returns a PNG as an MCP image and png_base64. Modes are normal (local face normals), position (normalized local bounds), chart albedo (paint over graph color on the active atlas) and paint (transparent brush layer). Inspect covered_pixels for the first three. The renderer samples paint inside triangles. The viewer approximates color at triangle corners.

## Shading, lighting and cameras

material.graph replaces the node network on an existing material. nodes maps names to definitions. outputs maps color, metallic, roughness and emission to node names. Unspecified outputs use the material constants. Nodes include value (number, vector or hex color), position, normal, uv, add, subtract, multiply, mix, noise, checker, sin, clamp, dot, power, length, x, y and z. Links use a, b and factor by name as appropriate. Position is local metres. Scalar outputs use the first component. material.sample evaluates up to 256 supplied position, normal and UV inputs and returns intermediate values. It samples the graph before paint and lighting.

light.rig replaces up to 32 extra lights on the offline beauty pass. Types are sun, point, area and spot. Use color, power, position, direction, radius and cone angle as appropriate. The extra direction points from the lamp into the scene. The original light.set vector points toward the key. render.set_camera supports aperture radius and focus_distance in metres for perspective or ortho_width for offline orthographic views. render.image and render.submit accept smooth_angle degrees and albedo, metallic, roughness and emission passes alongside the original passes. The viewport uses its own preview lighting.

## Animation, verification and output

- rig.solve keys a cyclic coordinate descent solution for a local bone tail at a frame. Set tip index, optional root, target, unit, tolerance and optional iterations. rig.inspect reports local or world endpoints, weight normalization and optional target residual. The solver uses unconstrained Euler rotations. Verify nearby poses for undesirable bends. rig.retarget copies rotation keys between compatible bone index pairs. It assumes matching rest axes.
- animation.track replaces transform keys and supports step, linear, smooth or cubic interpolation and a repeat period in frames. animation.sample returns sampled origins and bounds with an optional max_step gate. A sampled step cannot catch every motion between frames.
- composite.set takes a connected DAG of nodes and output. Start at beauty and use input plus other for mix, multiply and screen. Other types are exposure, contrast, saturation, tint, blur, sharpen, bloom, vignette, distort and transform. Use amount, radius, threshold, color, scale, offset or angle where applicable. The compositor works on display RGB after tone mapping.
- drawing.set replaces ordered screen-space layers with points in normalized top-left coordinates. Width is relative to image height. Optional fill, color, opacity, start, end, velocity, offset, scale, angle, spin and onion affect the rendered beauty frame. Motion uses frames since start. Drawings and compositor output appear in offline renders.
- render.audit renders in memory, up to 1024 by 1024 and 16 samples. probes uses integer pixel pairs. Gates include min_mean, max_mean, min_contrast and expected_hash. The SHA-256 covers native RGB32 frame bytes. Compare exact hashes only under equivalent rendering conditions. Use in a project.preview inspect list, then repeat in the checked commit.
- sequence.export uses completed render.submit jobs in the same runtime. Give clips with job, optional first and last inclusive zero-based indices, reverse, repeat and transition in overlap frames. Supply fps and optional bitrate. Clips require matching even dimensions. Windows Media Foundation writes a silent H.264 MP4 and decodes it to check frame count. The runtime retains job IDs until restart. Output files remain in data.

## Import and export

poly.import_obj takes inline OBJ text, id and unit. It reads XYZ positions and polygon loops, including negative references. Groups and materials, UV coordinates and normals are discarded on import. Supply one consistently wound closed model. Run poly.inspect and geometry.topology after importing. Coordinates are in the declared unit.

project.export accepts frame, optional ids of visible objects and format. OBJ writes triangle positions in metres and can carry texture coordinates. Binary STL uses numeric millimetres. STL carries no unit metadata. GLB exports a static evaluated frame, converts Z-up to Y-up in metres and embeds the active atlas as an albedo PNG. resolution sets the bake size up to 2048. Use clean atlases to preserve graph and paint color. Objects without atlases use the base material color. Roughness and metallic values are material constants in the file. Rigging, procedural history, custom lighting, animations, emission, generated normals other than face normals and full shader graphs remain in the native project. GLB and STL reduce geometry to float32. Check precision in the destination app.

## Verification and limitations

The source suites tests/cage.py, tests/production.py, tests/modeling.py, tests/precision.py and tests/workflow.py exercise isolated MCP projects. Run python tests/cage.py app --gpu to require GPU execution. The example generator python/tandem.py requires --replace and replaces the current scene through multiple commands. Opening the supplied Tandem project is simpler.

See PRD-STATUS.md for remaining production gaps. Numerical checks operate on this engine's evaluated model. They cannot certify physical tolerances, appearance, unrestricted self-intersection freedom or the correctness of supplied references.
