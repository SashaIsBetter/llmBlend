# Dynamics and GPU rendering | 0.7.0

Open **Cascade** in Studio and press Play. The timeline uses the baked start, end and fps. Select Flow to see particle count, mass and speed. Use the menu beside Render to choose the offline backend. The Vulkan viewport shows simplified surfaces. Author simulation settings with MCP or the Python Client.

[48-frame video](data/cascade.mp4) · [GPU still](data/cascade.png) · [Refractive variant](data/cascade-glass.png) · [Numerical report](data/cascade-report.json)

## Reproduce the experiment

Run `python python/cascade.py` to preview the synthetic study through MCP. The optional `--replace` flag replaces the active project and saves Cascade. Adding `--video` also writes the movie, report and still. Save existing work first.

The simulated channel is 3.2 × 1.4 m with three fixed obstacles. The visible trim is shorter than the invisible containment walls. The seed lattice contains 7 × 10 × 10 particles at 0.1 m spacing, each assigned 1 kg from the assumed density. The fluid starts at 1.9 m/s along X. The solver takes five fixed substeps per frame at 24 fps. Frames 0 through 47 passed the count, mass and containment checks. Mass here is the sum of assigned particle masses. A smooth isosurface can extend past particle boundaries and does not conserve mesh volume.

The recorded GPU trial used Cascade frame 9 at 960 × 540, seed 71, 16 samples, no secondary bounces and 60 degree smoothing. On this RTX 4070 the GPU took 238 ms with 885 ms preparation. The matching CPU reference took 7,381 ms. These are individual phases of one render. 76 pixels differed, with RGB RMSE 0.000192 and worst channel difference 25/255 at (494,293). The video uses eight samples at 640 × 360. For the separate refractive still the Flow definition used transmission 0.94, ior 1.333 and color #a0ebff. Frame 11 used 64 samples, three bounces and denoise 0.25 at 800 × 450.

## Guarded simulation workflow

All physics inputs use metres, kilograms, seconds and radians. Z points up. Existing scene angles outside the physics tools retain their documented units. Use distinct names for bodies, springs and fields. Check project.inspect, measure.audit and measure.scene before editing. Use project.preview with an inspect list and project.batch with the same revision to commit a passing result. A definition can be stored before all its dependencies exist. Always bake and verify before accepting a setup.

1. Set physics.world with gravity, fps and substeps. The start frame is the initial state. The end is inclusive. Limits are 1–240 fps, 1–128 substeps and 1,201 frames. Optional velocity_iterations and position_iterations control Jolt.
2. Bind unparented static meshes using physics.body. Choose static or dynamic motion. Supply mass for dynamic bodies. Box and sphere shapes use scaled bounds. Hull takes the convex hull of evaluated vertices. Use a baked mesh for graphs and avoid animated or skinned sources. Control initial velocity and angular velocity, gravity_factor, damping, angular_damping, friction, restitution, sleep and ccd. Collision proxies may differ from the visible surface.
3. Use physics.impulse for a named impulse in N s at the beginning of a frame interval, optionally at a world point. physics.spring connects two centers by a distance constraint with length in metres, frequency in Hz, damping ratio and optional break_force in newtons. The break test uses an estimated force from the constraint impulse.
4. Use physics.network for cloth, strands and deformable lattices. Supply world points and edges or a row-major grid with columns. Pins index the point list from zero. Mass is per point. Compliance is in m/N. Supply optional triangles, floor, damping, acceleration and iterations. The XPBD model solves distance constraints and floor contact. It lacks self-collision and a volume constraint.
5. Use fluid.create with origin, counts, spacing, min, max and optional axis-aligned obstacles. Mode liquid uses position-based density constraints. Mode particles skips them. Viscosity is an XSPH blend fraction. Increase substeps if predicted travel exceeds 0.95 spacings. Fields run independently unless rigid colliders are explicitly assigned. See the 0.6 controls below. The limits include 50,000 points per field and 550,000 point-frames overall. Use surface_cell in metres to reconstruct a continuous liquid mesh during playback. Smaller cells increase cost. Use surface_radius near 0.7 times spacing. Omit surface_cell for particle proxies. fluid.surface extracts a separate mesh at one baked frame with new_id, cell and optional radius and material.
6. Run simulation.bake. Use simulation.inspect with frame and id to inspect states. For particles use start and count up to 2,048 per page. The global energy and momentum rows cover rigid bodies. Field diagnostics are separate. Contacts count solver observations across substeps. Up to 128 witnesses are recorded per frame. Inspect max_penetration, speed, pin_error, max_strain or max_compression as appropriate.
7. Use simulation.verify with explicit tolerances. Each check covers every requested frame unless it specifies a single frame. A minimum sets a lower bound and a maximum sets an upper bound. Inspect worst_frame and actual. Use expected_sha256 on simulation.bake for exact frame replay. The hash excludes wall-clock timings. Reproducibility across machines or solver versions is unproven. Settings edits invalidate cached frames. Use simulation.clear before editing bound geometry, reset=true to discard definitions too, or simulation.remove to remove a named entry.

Example for an already configured Cascade scene, using a connected Client named c. This searches for the fewest tested substeps meeting specified limits. The resulting batch repeats the bake with the preview hash and revision. Inspect all attempts and the proposed settings before committing. A passing count and containment test alone cannot establish physical convergence.

~~~python
checks = [
    dict(id="Flow", metric="escaped", value=0, tolerance=0),
    dict(id="Flow", metric="mass", value=700, tolerance=1e-8),
    dict(id="Flow", metric="max_travel", comparison="max", value=.95, tolerance=0),
]
plan = c.call("agent.simulate", start=0, end=47, substeps=[2, 5, 8], checks=checks)
print(plan["attempts"])
if plan["pass"]:
    print(c.call("project.preview", **plan["batch"])["pass"])
~~~

## Image checks

Use render.device to probe OpenCL. render.audit renders in memory up to 1024 × 1024 at 16 samples. render.image writes a PNG. render.submit queues a range. Use job.status and job.cancel. The default cpu path uses the original renderer for opaque scenes. Transmission switches it to reference. The reference path runs the shared float32 integrator on CPU. gpu requires OpenCL. auto can fall back to reference unless verification requires GPU. GPU calls have a 120 second default worker timeout, adjustable from 1 to 3,600 seconds. Verified comparisons use a separate worker.

~~~python
report = c.call("render.audit", backend="gpu", verify=True, width=960, height=540,
                frame=9, samples=16, bounces=0, seed=71, smooth_angle=60,
                max_rmse=.003, max_error=.12, probes=[[494, 293]])
print(report["compute"], report["sha256"], report["pass"])
~~~

The shared integrator interpolates vertex shader samples, evaluates checker and bands in world space and samples painted atlases per pixel. It supports stochastic reflections and diffuse bounces, aperture and eight passes. material.create, material.modify and fluid.create accept transmission between 0 and 1 and ior between 1 and 3. The smooth dielectric approximation uses air interfaces, entry tint, Snell refraction and Fresnel reflection. Use enough bounces to pass through both sides. Nested media, transparent shadow rays and caustic transport remain open. Optional denoise from 0 to 1 applies a three-scale edge-aware CPU filter before compositing in display space. It can soften detail.

Verification compares raw quantized RGB before filtering and compositing. The default normalized RMSE threshold is .002 and maximum error threshold is 1. Supply both limits when local defects matter. The final image hash and probes include filtering and postprocessing. Matching a shared CPU implementation checks execution agreement. It cannot validate the physical model or guarantee agreement with the original CPU renderer. See [remaining requirements](PRD-STATUS.md).

## 0.6 controls and accuracy

Use gas.create for a visual smoke or fire grid. The grid starts empty and supports one domain. Set min, source, radius and cell in metres. counts are X, Y and Z grid dimensions from 4 to 192 with a total budget of 1.5 million cell-frames. Wind is a constant world velocity. Swirl adds horizontal circulation. Turbulence adds a time-dependent procedural velocity. Smoke, fuel and heat are normalized source rates. The stop frame is inclusive. For smoke alone set heat and fuel to zero and use vertical wind. Burning depletes fuel and produces smoke and excess heat. Cooling and dissipation attenuate heat and smoke. Buoyancy drives vertical speed. These are visual approximations without pressure projection, chemistry calibration or solid boundaries. Do not interpret them as real temperatures or predictions of hazards.

Select backend cpu, gpu or auto. GPU gas advection runs OpenCL float32. With verify=true an independent CPU trajectory runs the same discretization. The tolerance bounds the maximum absolute difference across all four channels at every stored frame. Use simulation.inspect with id, frame, start and count to page through cells. Index is x + nx*(y + ny*z). Use simulation.verify with peak_heat, smoke, smoke_z, heat, fuel, max_rise_speed and cpu_max_error. Integrated scalar diagnostics weight samples by cell volume. The renderer marches the beauty pass through the grid with trilinear sampling, absorption and emission. The other passes describe mesh surfaces. Particle proxies and gas previews in the viewport are for orientation.

For fluid.create, specify colliders as a list of Jolt body IDs. Sphere and oriented box contacts use relative point velocity and rotational inertia. The solver projects overlaps and applies equal and opposite normal impulses on each fixed step. Static colliders absorb momentum. This discrete approximation lacks shear friction, coupled pressure boundary conditions and continuous particle collision detection. Check escaped, increase substeps and compare results across resolutions. Inspect body_impulse and exchanges for each field. In mixed rigid and particle scenes check global combined_momentum.x, combined_momentum.y, combined_momentum.z and combined_kinetic. Gravity, external forces, static contacts and damping change conservation expectations.

Liquid backend gpu uses double-precision OpenCL for pressure multipliers and position corrections. Spatial search, density, advection and rigid collisions remain on CPU. The auto mode allows fallback unless verification is required. Verify compares every pressure correction at the same input positions against CPU. The tolerance is in metres. Check correction_error_m, pressure_backend and gpu_passes. An idle frame means there were no pressure kernels to dispatch. Small fields can cost more on GPU due to transfers.

On Windows call render.device with backend dxr to probe DirectX Raytracing 1.1 and shader model 6.5. Use backend dxr on render.audit, render.image or render.submit to require inline hardware ray queries. Unsupported devices fail explicitly. Auto still selects OpenCL with CPU fallback. DXR builds triangle acceleration structures per render and uses the shared lighting integrator. Verification compares the result against CPU software traversal. Small scenes often favor OpenCL due to DXR setup costs.

The supplied Ember report measured 34,496 cells on each of 37 frames. Worst grid disagreement was 0.00000596. At 320 × 240 with eight samples and zero secondary bounces, the hardware path differed from the reference on two pixels by at most one channel level. See data/ember-report.json and python/ember.py.

## Render verification in 0.7

Query render.device with backend metal on Mac or dxr on Windows and require_hardware=true when mandatory. Use the same policy on render.audit, render.image and render.submit. Set verify=true to compare GPU output against the CPU reference. Inspect compute.backend, hardware, verified, rmse and max_error for the actual frame. After job.status reports done, call job.verify with the job id, backend and require_verified=true. Check pass and inspect failed frames. This checks saved file integrity and recorded evidence. Rerender to independently repeat the comparison. A valid hash cannot establish dimensional accuracy.
