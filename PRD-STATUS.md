# PRD implementation review | 0.7.0

The acceptance criteria in PRD section 35 remain open. This review separates working, tested paths from the work still required for production use. The PRD text is included in PRD.md.

| Sections | Working paths | Remaining work |
|---|---|---|
| 1–8. Product, architecture and desktop | Native Windows C++ scene and renderer, Rust service, headless MCP, shared active project, independent Vulkan viewer, atomic saves and undo | Full workspace editors, version migrations, collaborative consistency, richer selection and recovery workflows |
| 9. Geometry | Closed triangle, quad and polygon cages, indexed edits, loops, bridges, sculpt and modifier stacks, Boolean, field, curve and precision operations | Open surface and boundary modeling, arbitrary knife paths, general attribute propagation, per-face material authoring, robust repair and self-intersection tests |
| 10. Sculpting | Brush strokes, masks, adaptive refinement, field remeshing, Catmull-Clark and linear levels, sparse local deltas, OpenCL smoothing | Interactive brush editor, sparse volume sculpting, automatic detail reprojection and tangent frames, scalable GPU brush family and very large mesh testing |
| 11. Retopology and UV | Simplification, quad pairing and conversion, tangential relaxation, pins, projections, measured candidate search, seams, charts, density, overlap detection, UV sets, baking and painting | Anatomical flow and guide fields, conformal unwrapping, optimal packing, multi-tile sets, high-to-low tangent baking, editor and image import |
| 12–13. Procedural and shading | Editable geometry and material DAGs, typed operation catalog, geometry caching, mathematical links, procedural noise, PBR constants and graph sampling | Group libraries, general fields, GPU kernels, visual node editors, MaterialX, layered image channels, volumes and advanced transmission |
| 14–15. Rigging and animation | FK, normalized weights, CCD IK and residuals, rotation transfer, keyed transforms, cubic interpolation, looping and trajectory checks | Joint constraints, production deformation rigs, shape keys, motion capture, rest-pose conversion, nonlinear action blending and curve editing |
| 16–17. Rendering | Vulkan display, Windows DXR, CPU and OpenCL stochastic multi-bounce ray tracing, dielectric refraction, edge-aware denoising, GPU reference checks, PBR approximations, render passes, multi-light rig, aperture, orthographic camera and asynchronous sequences | Native Mac validation of the Metal viewport, ray tracing and AVFoundation export, physical calibration, HDR environments, motion blur, subsurface scattering, temporal denoising, viewport parity, cinematic camera pipeline and production sampling |
| 18. Simulation | Jolt rigid collisions, distance constraints, break forces, contact witnesses, XPBD cloth and networks, position-based liquids, particles, animated surfaces, versioned caches, range checks and automatic substep search, two-way box and sphere coupling, GPU pressure projection, smoke and fire advection and volume integration | Articulations, destruction beyond breakable links, hair, self-collision, general mesh coupling, GPU rigid bodies, incompressible gas dynamics, crowds and production-scale validation |
| 19–20. Post and other creative tools | Display-space postprocess DAG, screen vector layers, animated overlays, job-based image sequencing, crossfades and silent H.264 output | Linear HDR compositor, OCIO, tracking, keying and reconstruction, editor timelines, audio, external clip input and rich 2D brush tools |
| 21–24. Agents and performance | 146 MCP tools, Python client, preview, revision guards, numeric checks, render hashes, automatic UV and retopology candidate evaluation, cached scene transfer | Stable public native ABI, complete planning and feedback loops, streaming, full hardware scheduling and benchmark coverage |
| 25–27. Interchange, plugins and reliability | Native JSON projects, OBJ polygon import, OBJ export including UV corners, binary STL and textured static GLB export, local access controls and restart recovery | Broad lossless interchange, integrated USD composition, extensible plugin system, process isolation, resource containment and hardened security |
| 28–37. QA, roadmap and acceptance | Eight isolated suites, Windows smoke tests and editable example scenes | Full reference suite, stress and longevity tests, cross-hardware verification, release engineering, distribution review and comparative product benchmarks |

## Reproducing the tests

Use a source checkout with the built app and Python 3.11. The tests run isolated copies. The GPU test requires a double-precision OpenCL device. Video export uses Media Foundation on Windows and AVFoundation on Mac.

~~~powershell
python tests/cage.py app --gpu
python tests/modeling.py
python tests/precision.py
python tests/workflow.py
python tests/production.py
python tests/dynamics.py app --gpu
python tests/energy.py app --gpu --dxr
python tests/backend.py app dxr
~~~

The 0.4.1 run on this Windows PC measured a 40.52 ms median batch for the 77-object workflow and a 108.61 ms median direct render at 640 by 480 and one sample per pixel. These times are specific to those tests. GPU smoothing was verified against the CPU at a 1e-9 mm tolerance in the regression suite. The timing includes initialization when the device is cold. The result does not establish a general speed advantage over Blender. No general Blender-parity claim is made.

Tandem was created from a synthetic 20 mm starting cube. Each die has 6,144 evaluated quads at level 3. The saved report includes one die's source and UV checks, projected marks and sparse displacement diagnostics, plus both objects' topology checks and a measured inter-object gap. Sculpting and subdivision change the dimensions. The starting cube is a design input. It is inappropriate to infer the final size from that input alone.
