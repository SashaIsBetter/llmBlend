# llmBlend Studio • 0.7.0

llmBlend is a local 3D studio for people and AI agents. It combines a C++ engine, a Qt viewer, a Rust service, a Python client and 146 MCP tools.

## Download and run

Anyone can download and run the public builds. No GitHub account or Blender installation is needed.

| Platform | Download | First launch |
| --- | --- | --- |
| Windows x64 | [Windows ZIP](https://github.com/SashaIsBetter/llmBlend/releases/latest/download/llmBlend-windows-x64.zip) | Extract the whole ZIP to a writable folder and double-click **Open Studio.cmd**. The viewer needs a Vulkan driver and the Microsoft Visual C++ x64 runtime. |
| Apple Silicon, macOS 14 or later | [Mac ZIP](https://github.com/SashaIsBetter/llmBlend/releases/latest/download/llmBlend-macos-arm64.zip) | Extract the ZIP and open **llmBlend.app**. The app is ad hoc signed and lacks Apple notarization. macOS may block it. |

The first launch starts with an empty project. The examples below are optional. For an MCP client, use the absolute path to `app/llmblend.exe` on Windows or `llmBlend.app/Contents/MacOS/llmblend` on Mac with the single argument `mcp`. Only connect agents you trust to edit your active project.

[Release history](https://github.com/SashaIsBetter/llmBlend/releases) · [Updates and platform setup](PLATFORMS.md) · [Agent guide](AGENTS.md) · [Feature status](PRD-STATUS.md)

This is an early release. The native Mac build passed the automated suites. Hardware Metal ray tracing still needs validation on a compatible Mac.

## Smoke, fire and hardware ray tracing

Open **Ember** in the Windows demo package. Scrub to frame 32 and select DXR beside Render to use hardware ray tracing. See [platform setup and updates](PLATFORMS.md), [simulation and verification](PHYSICS.md) and the [Ember generator](python/ember.py). On a clean install, use the generators to create the examples.

## Dynamics and GPU rendering

Open **Cascade** and press Play to view a liquid release across three piers. Select Flow for particle statistics. Choose GPU beside Render for offline OpenCL rendering. See [physics and rendering](PHYSICS.md), [the movie](data/cascade.mp4) and [validation report](data/cascade-report.json). Liquid pressure and gas grids have optional GPU paths. The source build adds Jolt Physics 5.3.0.

## Sculpting and UVs

Open **Tandem** in Studio to see the sculpted dice. See [STUDIO.md](STUDIO.md) for the polygon editor, multiresolution layers, verified GPU smoothing, automatic retopology, UVs, paint, material graphs, animation, inverse kinematics, image checks and video tools. Download or open the [textured glTF model](data/Tandem.glb) in a compatible viewer. The [turntable](data/tandem.mp4) shows the offline result. The [implementation review](PRD-STATUS.md) tracks remaining PRD requirements.

## Modeling through MCP

Open **Rill** from Studio to inspect the 22-part lamp. Its editable sculpt, procedural vent and dimensional checks are documented in [MODELING.md](MODELING.md). Run `python python/rill.py` for an in-memory preview through MCP. The optional --commit flag replaces the active scene. Use the MCP tools or SDK to author strokes and graphs. Studio displays their evaluated results.

## Precision tools for agents

See [AGENTS.md](AGENTS.md) for the measurement conventions and guarded editing workflow. The 0.7.0 build keeps mesh coordinates and transforms in double precision through measurement and OBJ export. Studio shows selected world XYZ dimensions in millimetres. Legacy files retain one scene unit per metre, consistent with the existing USD bridge. They do not acquire known real-world scale automatically.

Open **Verified fit** from Studio for the separate shaft and sleeve example with saved checks. Run python/fit_demo.py to evaluate its dimensions without touching the active scene. Adding --commit replaces the active scene with the example. The staged example in the saved project includes a precision.lock. The example script checks the transaction without automatically locking later changes.

Run tests/precision.py in the source workspace for isolated MCP tests of measurements, calibration, hierarchy, animation, cross sections, wall thickness, clearances, interference, saved checks and rollback.

## Start here

Extract the entire package into a writable folder. Double-click **Open Studio.cmd** to start the runtime and open the attached viewer. The AX-09 project contains an animated impeller. Click Play, drag to orbit, Shift-drag to pan, and scroll to zoom. Click the model or the object list to inspect parts. Use the dropdown to reassign a material, Transform to change coordinates, and Camera to restore the project camera. Render uses the project camera. Click Save as to make a new named copy.

The Windows viewer needs a Vulkan driver. The headless engine needs no graphics window or Blender installation. The build targets Windows x64 with the Microsoft Visual C++ runtime installed. This package was tested on the original development PC.

The CLI starts the service automatically on first use. These PowerShell examples operate on the same active project as the viewer.

~~~powershell
.\app\llmblend.exe project.inspect
.\app\llmblend.exe tools
'{"width":800,"height":600,"samples":4}' | .\app\llmblend.exe render.image -
.\app\llmblend.exe viewer.open
.\app\llmblend.exe viewer.close
.\app\llmblend.exe runtime.stop
~~~

Stop the runtime before rebuilding or moving the folder. Stop refuses while render jobs are running. Closing the viewer leaves the service active. There is no Windows login task or system service installation.

## MCP and Python

Codex on the development PC was configured against the original workspace. To register another copy, use a distinct name and its absolute executable path. Each copy uses its own project directory and named pipe.

~~~powershell
codex mcp add llmblend-copy -- "$PWD\app\llmblend.exe" mcp
~~~

The Rust binary handles MCP initialization, tools/list and tools/call over stdio. Responses contain JSON text and, for PNGs under 5 MB, an image content block. Clients may need a new session to discover a newly registered server. The bundled Python client starts a private MCP session and shares the runtime. Use Python 3.11 on Windows. It requires only the standard library for core operations.

~~~python
# Run with the python folder on sys.path
from llmblend import Client
with Client() as c:
    print(c.call("scene.list_objects"))
    print(c.call("geometry.inspect", id="Rotor"))
    print(c.call("render.image", width=640, height=480, frame=13))
~~~

Run python/show.py to attach. Running python/demo.py **replaces the active scene** with the example through a single reversible transaction. The optional --show flag opens Studio. The --save flag writes AX-09 only if the named file is absent.

## Operation reference

See data/tools.json for all 146 signatures, descriptions and required arguments. Use the operation name as the CLI command or the first argument to Client.call. Unexpected fields fail validation. IDs and file stems use ASCII letters, digits, spaces, hyphens or underscores. Every command accepts an argument object. The CLI accepts a JSON argument or a dash for stdin. Errors raise ValueError in Python and produce a nonzero CLI exit code.

- project.create replaces the current scene. project.inspect returns settings and object definitions, excluding heavy mesh arrays. project.save and project.snapshot create new files. project.open and project.restore accept a stem. project.compare returns changed object IDs. project.history shows recent operations and undo depth. Undo and redo store up to 48 session states. Reopening starts a new undo stack.
- project.batch takes steps of the form {"op":"scene.modify","args":{"id":"Rotor","hidden":true}} and an optional revision from project.inspect. All edits succeed or none commit. Reads, viewer actions, disk operations and render requests go outside the batch. Successful edits return object count and revision.
- geometry.create_mesh takes a kind of box, cylinder, sphere, torus, extrude, lathe, curve or mesh. Coordinates are right-handed, Z up, Euler rotations in degrees, position and scale are XYZ triples. Box uses size, cylinder uses radius/height/top, torus uses radius/tube. Extrude uses counterclockwise XY pairs, centered height, optional divisions and twist. Lathe uses radius and height pairs. Mesh accepts vertices and outward triangles forming a closed positive-volume manifold. Use source instead of kind for linked local geometry. Parent links inherit transforms.
- geometry.create_curve sweeps a round tube along points. geometry.bevel is a convex chamfer. geometry.boolean combines a tool's local transform with the target mesh before the target transform. Mark cutters hidden explicitly. geometry.subdivide refines triangles. geometry.array unions translated copies. geometry.mirror reflects across a plane. geometry.decimate uses tolerance. geometry.edit_vertices changes indexed local positions. scene.modify can replace the entire ordered modifiers array, using type names such as bevel, boolean, transform, hull or brush. Set disabled on an individual modifier to bypass it.
- geometry.inspect and scene.validate report local topology counts, genus, volume and area. Hidden tools count toward totals. geometry.vertices returns up to 2,048 evaluated positions, UVs and weights per page. Hidden mesh coordinates remain available to geometry and measurement tools. Vertex indices can change after topology edits.
- sculpt.apply_brush supports grab, inflate, pinch and flatten on existing vertices. Use center, radius, strength and delta. sculpt.smooth applies a Laplacian pass. uv.unwrap projects xy, xz or yz into the unit square. Side faces may overlap or collapse.
- material.create takes a #RRGGBB color, metallic and roughness from 0 to 1, emission and optional procedural texture checker or bands. Assign by material ID. light.set takes direction toward the key and power. render.set_camera takes eye, target and vertical fov. The viewing direction must differ from the Z axis.
- animation.add_keyframe takes an object ID, frame and one or more transform fields. Interpolation is linear, smooth or step. rig.bind takes bones in parent-first order with local head, tail, optional parent index and rotation or keys. The engine normalizes manual vertex-by-bone weights or generates inverse-distance weights. simulation.configure evaluates vertical gravity with floor clamping at 24 fps.
- render.image writes a PNG under data and returns the path and dimensions. Pass options are beauty, depth, normal, mask, albedo, roughness, metallic and emission. The CPU renderer uses a triangle BVH, direct lighting, stochastic diffuse and specular bounces and an approximate studio environment. Vulkan preview shading differs. render.submit captures a scene for an independent worker. Use start and end for an inclusive range up to 240 frames. Poll job.status by returned id. job.cancel stops between frames. Two jobs can run at once. Use background jobs to avoid blocking the command loop.
- viewer.control opens the managed viewer if necessary. Send frame, selected, playing, wire, reset_camera and focus together. The viewer checks for the latest state every half second. The UI timeline covers frames 0–120. An independently launched viewer.exe can also read the project.
- project.export returns an evaluated world-space triangle OBJ path. The source workspace includes python/interchange.py for trusted OBJ geometry imports and static OpenUSD, MaterialX and OpenColorIO export. Use export(client, frame=0) or import_obj(client, path). Import supports closed solids, triangulates convex faces as fans, and ignores source materials. USD export flattens hierarchy and preserves preview base color, roughness, metalness and generated UVs. MaterialX export writes standard surface nodes. Keep .llmb for editable data.

## Runtime and limits

The local named pipe carries newline-delimited JSON envelopes with version 1, id, op and args. Responses have matching id, version and result or error.message. The Rust runtime serializes mutations, validates through the C++ worker, then replaces data/active.llmb atomically. data/backup.llmb holds the previous state for restart recovery. Saved files are JSON documents. Preserve the whole data folder when backing up. Render and export files accumulate until removed manually.

Permissions in permissions.json apply to runtime operations. Keep the file present. Read is required for every operation. Write enables edits and project saves. Render, export and viewer have separate switches. This is a trusted local development build. The file controls runtime operations only. Local users and Python scripts with filesystem access can bypass it. No untrusted script execution or network endpoint is exposed. Process isolation is incomplete. Keep sensitive files outside the app directory. There is no hard OS-level CPU or memory sandbox. The request limit is about 16 MB, project limit 64 MB and evaluated scene limit three million triangles. Large inputs, repeated undo states and expensive Boolean operations can still exhaust resources.

## Build and tests in the source workspace

The configured paths in env.cmd target C:\BuildTools and Qt 6.8.3 MSVC x64 on this PC. Use setup.ps1 -Python for pinned source downloads and optional Python packages. build.cmd rebuilds with cached dependencies. Dependencies include Qt 6, Manifold 3.2.1, Vulkan headers, glslang, Rust and Cargo. The Qt DLLs are dynamically linked. Review Qt and third-party licensing and runtime deployment requirements before redistribution. LLMB_HLSL=1 selects the alternate compiled vertex shader.

Run tests/workflow.py with Python 3.11 for an isolated MCP integration suite and timings. Run tests/compare.py for the headless startup comparison with the installed Blender 5.2. It alternates run order, discards a warmup and records five trials. Blender uses factory settings with auto-execution disabled and Python mesh creation. llmBlend reads JSON directly in the native worker. Both create 1,000 independent unit boxes and verify 12,000 triangles. Timings include process startup and exit. They do not isolate geometry speed or measure rendering, editing, memory or creative quality.

## Scope remaining

The full PRD is preserved in PRD.md in the workspace. See [PRD-STATUS.md](PRD-STATUS.md) for remaining production work. There is one active scene per app directory. The viewer reevaluates the same native geometry library in a separate process. Large scene transfers, incremental updates and robust crash handling still need engineering.
