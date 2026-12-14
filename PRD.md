# llmBlend
## Complete Product Requirements Document

**Version:** 1.0  
**Date:** December 2026  
**Product category:** AI-native 3D creation engine  
**Development approach:** Native, modular, GPU-accelerated architecture  
**Primary languages:** C++, Rust, Python, GLSL/HLSL  
**Initial platform:** Windows 11 x64  
**Long-term platform:** Windows and Linux, with future cross-platform expansion

---

# 1. Executive Summary

## 1.1 Product Vision

llmBlend is an AI-native, professional-grade 3D creation and production engine designed to give autonomous AI agents complete control over the entire 3D production pipeline.

The ultimate objective is to create a standalone alternative to Blender that supports everything a professional 3D artist can do, including:

- Advanced 3D modeling.
- High-resolution sculpting.
- Retopology and topology optimization.
- UV mapping and texture painting.
- Procedural geometry and node-based modeling.
- Advanced materials and shader creation.
- Character creation and development.
- Professional rigging and skinning.
- Complex character and environmental animation.
- Physics and simulation.
- Particle systems and visual effects.
- Real-time and offline rendering.
- Lighting, compositing and post-processing.
- Motion tracking and camera systems.
- 2D drawing and animation.
- Video editing and sequencing.
- Complete 3D scene composition.

However, llmBlend is not intended to be another conventional 3D application.

Its central design principle is that **every capability must be accessible directly to AI agents through structured, reliable and comprehensive programmatic interfaces.**

An AI agent should be able to independently create an extremely detailed character, sculpt its anatomy, construct its clothing and equipment, create materials, build a facial rig, generate animations, construct an environment, set up cameras and lighting, simulate physics, render the final result and inspect its own work.

The entire process should be possible without a person having to operate the graphical interface.

## 1.2 Core Product Differentiation

llmBlend will differentiate itself through five foundational capabilities:

1. **Complete AI accessibility:** Every feature, including advanced and low-level functionality, must be programmatically controllable.
2. **Headless-first architecture:** The engine runs in the background without displaying a 3D workspace.
3. **Autonomous production:** AI agents can plan, create, evaluate, correct and complete entire 3D projects.
4. **Professional-level creative depth:** Support detailed, complex assets and production-quality animation rather than limiting agents to primitive geometry and procedural shapes.
5. **Unified project architecture:** Geometry, sculpting, materials, rigs, animation, simulations and rendering all operate on the same coherent project.

## 1.3 Product Philosophy

llmBlend should follow these principles:

- Build a real 3D engine, not an interface around Blender.
- Make every operation accessible through APIs.
- Never restrict AI agents to simplified functionality.
- Preserve the full detail and editability of generated assets.
- Prioritize GPU acceleration and efficient memory management.
- Make operations deterministic and reversible where possible.
- Separate background computation from visual presentation.
- Support both autonomous AI workflows and conventional human workflows.
- Develop a modular architecture that can evolve without rebuilding the entire application.

---

# 2. Product Goals and Objectives

## 2.1 Primary Goals

**G1 — Complete 3D production capabilities**

Eventually match the breadth and depth of Blender's creative functionality, including its advanced modeling, sculpting, animation, simulation, rendering, compositing and video capabilities.

**G2 — Native AI agent integration**

Make every major feature directly accessible to external AI agents.

**G3 — High-quality asset generation**

Support highly detailed, production-quality assets, including complex characters, environments, mechanical objects, realistic organic models and cinematic scenes.

**G4 — Autonomous workflows**

Enable agents to complete entire production pipelines without human intervention when authorized.

**G5 — Native headless execution**

Allow the engine to operate without opening an application window.

**G6 — Performance**

Build a highly optimized GPU-accelerated engine capable of processing complex geometry, high-resolution textures, large scenes and long animations efficiently.

**G7 — Professional interoperability**

Support industry-standard 3D formats and workflows while preserving all native project capabilities.

**G8 — Independent engine**

Gradually build proprietary geometry, sculpting, rigging, animation and rendering systems rather than relying on another complete 3D application.

## 2.2 Competitive Objectives

The objective is not simply to reproduce Blender's interface.

llmBlend should outperform conventional 3D workflows in:

- Autonomous task completion.
- Agent accessibility.
- Programmatic scene manipulation.
- Procedural asset production.
- Automated quality assurance.
- Iterative refinement.
- Background processing.
- Parallel task execution.
- Workflow reproducibility.
- Project inspection and debugging.

Technical superiority should be measured using repeatable benchmarks, not assumed.

---

# 3. Target Users and Use Cases

## 3.1 Primary Users

**AI agents**

The primary user of the engine. Agents should have complete access to modeling, sculpting, animation and rendering tools.

**AI application developers**

Developers building autonomous creative systems, computer-use agents, 3D generation models and robotics or simulation software.

**3D artists**

Artists who want AI to assist with complex workflows while retaining control over the resulting assets.

**Game developers**

Teams generating characters, environments, objects, animations, materials and game-ready assets.

**Animation and VFX studios**

Teams producing characters, scenes, simulations and cinematic content.

## 3.2 Example Workflows

### Workflow A: Complete Character Production

An agent receives:

"Create a realistic medieval knight with highly detailed anatomy, layered steel armor, leather equipment, a fully functional facial and body rig, and several combat animations."

llmBlend should enable the agent to:

1. Establish the character's proportions and reference requirements.
2. Generate base geometry.
3. Sculpt detailed anatomical features.
4. Create armor, clothing, accessories and equipment.
5. Retopologize the high-resolution geometry.
6. Generate UV maps.
7. Create realistic materials and texture maps.
8. Generate a skeleton.
9. Construct a complete rig.
10. Automatically skin the character.
11. Validate deformation.
12. Create facial controls.
13. Generate multiple animations.
14. Test animation transitions.
15. Create lighting and camera setups.
16. Render previews.
17. Inspect visual and technical defects.
18. Correct problems.
19. Export the completed character and animations.

The final result must remain a genuinely editable professional 3D asset.

### Workflow B: Cinematic Environment

An agent should be able to create an entire environment containing terrain, architecture, vegetation, props, atmospheric effects, materials, lighting and multiple cameras.

It should also be able to create camera movements, animate environmental objects, simulate weather and render a complete cinematic sequence.

### Workflow C: Mechanical Product Design

An agent should be able to create detailed mechanical objects using parametric modeling, Boolean operations, precise dimensions, assemblies, materials and technical camera setups.

### Workflow D: Animation Production

An agent should be able to create or import characters, construct rigs, generate motion, retarget existing animations, add facial expressions, create an animation timeline and render an entire sequence.

---

# 4. Technology Stack

This is the mandatory core language stack.

| Technology | Responsibility |
|---|---|
| C++ | Main 3D engine and performance-critical graphics systems |
| Rust | Background runtime, orchestration, task scheduling and system services |
| Python | Scripting, creative automation, procedural workflows and agent SDK |
| GLSL | GPU shader development |
| HLSL | GPU shader development and compatibility |
| Vulkan | Primary cross-platform graphics and compute API |
| Qt 6 | Native desktop application and viewer |

No TypeScript, JavaScript, HTML, browser-based viewport, Electron, Tauri or WebView should be introduced.

## 4.1 C++ — Core 3D Engine

C++ is the foundation of llmBlend.

All performance-critical and geometry-intensive systems should be developed in C++.

Responsibilities:

- Geometry engine.
- Mesh data structures.
- Modeling operations.
- Sculpting engine.
- Topology operations.
- Retopology.
- UV mapping.
- Subdivision surfaces.
- Deformation systems.
- Rigging runtime.
- Animation evaluation.
- Physics integration.
- Particle systems.
- Material compilation.
- Renderer.
- Scene evaluation.
- Asset processing.
- Import and export.
- Native viewport rendering.
- GPU resource management.

C++ should provide the underlying implementation for the majority of creative operations.

The architecture must support parallel CPU execution, multithreading, SIMD optimization and GPU acceleration.

## 4.2 Rust — Background Runtime and Infrastructure

Rust should manage the infrastructure surrounding the core creative engine.

Responsibilities:

- Background engine process management.
- Agent communication.
- MCP server.
- Native API gateway.
- Task scheduling.
- Asynchronous job execution.
- Task dependency graphs.
- Project management.
- Versioning and snapshots.
- Operation history.
- Resource scheduling.
- Memory monitoring.
- Crash recovery.
- Plugin management.
- Permission management.
- Local IPC.
- Logging and diagnostics.
- Workflow orchestration.

Rust should not reimplement geometry or rendering systems already owned by the C++ engine.

The two systems must communicate through a stable, versioned interface.

## 4.3 Python — Creative Automation and SDK

Python is the high-level creative interface.

Agents should be able to use Python to combine native operations into complicated workflows.

Responsibilities:

- Procedural modeling.
- Automated scene construction.
- High-level geometry operations.
- Modeling sequences.
- Sculpting workflows.
- Material generation.
- Rigging automation.
- Animation scripting.
- Scene configuration.
- Asset generation.
- Batch operations.
- Custom procedural systems.
- Agent development SDK.
- Extension development.

Python should expose the full creative API rather than a restricted subset.

Performance-critical operations should always be executed in native C++ or GPU code.

Python should serve as orchestration and high-level control, not as the primary geometry processing implementation.

Use native bindings, such as pybind11, or an equivalent stable binding approach.

Python execution must be isolated from the privileged background runtime, with configurable filesystem, network and resource permissions.

## 4.4 GLSL and HLSL — GPU Programming

GPU programming is essential.

Both GLSL and HLSL should be supported through a shader compilation pipeline.

The engine should compile shader programs into an intermediate representation suitable for Vulkan execution, including SPIR-V.

GPU responsibilities include:

- Vertex processing.
- Fragment processing.
- Geometry processing where appropriate.
- Compute shaders.
- Sculpting operations.
- Mesh processing.
- Particle simulations.
- Material evaluation.
- Texture processing.
- Lighting.
- Shadow generation.
- Deformation.
- Ray tracing.
- Volumetric rendering.

The engine should avoid maintaining two separate implementations of every built-in shader.

A shared shader interface and compilation system should allow GLSL and HLSL source to produce compatible engine resources.

---

# 5. Overall System Architecture

llmBlend must use a modular, multi-process architecture.

The Rust runtime, C++ engine and native viewer should be independently managed components.

## 5.1 High-Level Architecture

**Layer 1 — External AI Agents**

Examples include Claude Code, Codex, custom autonomous agents and locally hosted models.

Communication methods:

- MCP.
- Python SDK.
- Native API.
- CLI.
- Local IPC.

**Layer 2 — Rust Runtime**

Responsible for interpreting operations, scheduling workloads, tracking progress and communicating with the creative engine.

**Layer 3 — Unified Project and Scene System**

Provides the common representation of:

- Objects.
- Geometry.
- Materials.
- Textures.
- Rigging.
- Animation.
- Cameras.
- Lighting.
- Simulations.
- Scene hierarchy.
- Dependencies.

**Layer 4 — C++ Creative Engine**

Contains all actual creative and computational functionality.

**Layer 5 — GPU Execution**

Vulkan graphics and compute pipelines, GPU memory management and shader execution.

**Layer 6 — Native Viewer**

Displays the project when explicitly requested.

## 5.2 Process Separation

The initial architecture should include these processes:

| Process | Responsibility |
|---|---|
| llmBlend Runtime | Persistent background services |
| llmBlend Engine | C++ modeling and graphics worker |
| llmBlend Viewer | Native interactive 3D application |
| Python Worker | Isolated automation and scripting |
| MCP Server | Agent-facing communication |

The processes should be independently restartable.

A viewer crash must not destroy the engine's project state.

A Python script failure must not crash the core engine.

The engine must support multiple jobs, subject to available hardware resources.

## 5.3 Interprocess Communication

Use a typed, versioned IPC protocol.

Recommended architecture:

- Protobuf or an equivalent schema-based message protocol for structured commands.
- Local named pipes on Windows.
- Unix domain sockets on Linux.
- Shared memory for large geometry and texture transfers.
- Asynchronous job IDs for long-running operations.
- Event streams for progress notifications.

Large assets should not be transferred as enormous JSON responses.

Instead, operations should return references to project resources or temporary artifacts.

Every IPC request must include request identification, version information, appropriate permissions and structured error information.

---

# 6. Headless-First Operation

This is one of the most important architectural requirements.

**llmBlend must not automatically open a 3D editor or graphical interface.**

The default state is a background engine.

## 6.1 Default Behavior

When installed and running:

- The Rust runtime starts in the background.
- The C++ engine initializes as needed.
- AI agents connect through the API.
- Projects are loaded and modified without showing a workspace.
- Renders can be created off-screen.
- Geometry can be processed without a viewport.
- Animations can be evaluated without an application window.
- Results are saved automatically.

There should be no requirement for a human to interact with the software.

## 6.2 On-Demand Viewer

The native viewer must open only when requested.

Possible agent operations:

- `viewer.open`
- `viewer.close`
- `viewer.focus`
- `viewer.show_object`
- `viewer.show_scene`
- `viewer.play_animation`
- `viewer.set_camera`
- `viewer.set_display_mode`

The viewer should support:

- Interactive 3D camera navigation.
- Orbit.
- Pan.
- Zoom.
- Object selection.
- Scene hierarchy.
- Mesh inspection.
- Wireframe display.
- Material inspection.
- UV inspection.
- Skeleton visualization.
- Bone inspection.
- Animation playback.
- Timeline navigation.
- Camera switching.
- Lighting previews.
- Rendered view.
- High-resolution image viewing.

The viewer must be a separate presentation process that attaches to the existing engine project.

Opening the viewer must not interrupt background computation.

## 6.3 Viewer Modes

**Preview mode**

A lightweight interface for viewing an asset or scene.

**Animation mode**

An interface for playing and inspecting animations.

**Inspection mode**

Provides detailed mesh, topology, material, rig and scene inspection tools.

**Full workspace mode**

Eventually provides conventional interactive editing functionality comparable to professional desktop 3D applications.

The complete production engine must remain functional even when none of these windows are open.

---

# 7. Native Desktop Application

## 7.1 Framework

Use Qt 6 with C++.

The desktop application must be genuinely native.

Do not use:

- Web-based interface frameworks.
- Electron.
- Browser rendering.
- JavaScript application frameworks.
- WebView-based application shells.

Use Qt Widgets for the native application interface and a Vulkan-backed rendering viewport.

Qt's QVulkanWindow is a suitable starting point for embedding Vulkan rendering within a native Qt window.

## 7.2 Visual Experience

The interface should prioritize:

- Professional appearance.
- Fast startup.
- Minimal unnecessary UI.
- Smooth viewport interaction.
- High-quality visual previews.
- Responsive controls.
- Clean scene navigation.

The initial experience should be a model viewer rather than an always-open Blender-style editing workspace.

## 7.3 Application Architecture

The viewer must be able to:

1. Attach to an existing project.
2. Request scene information.
3. Receive geometry and resource updates.
4. Display assets.
5. Play animations.
6. Display rendered images.
7. Request modifications through the runtime.
8. Receive updates without restarting.

Viewer-specific operations must never become a mandatory dependency for agent execution.

---

# 8. Unified Scene and Project System

A unified scene representation is foundational.

Every subsystem must work with the same scene, rather than producing independent outputs that have to be manually combined.

## 8.1 Scene Graph

The scene graph should support:

- Multiple scenes.
- Nested collections.
- Object hierarchies.
- Mesh objects.
- Curve objects.
- Surface objects.
- Text.
- Volumes.
- Point clouds.
- Cameras.
- Lights.
- Materials.
- Textures.
- Skeletons.
- Animation data.
- Constraints.
- Simulation systems.
- Procedural node graphs.

Objects should have persistent unique identifiers.

The system must support referencing assets without duplicating their underlying data unnecessarily.

## 8.2 Recommended Foundation: OpenUSD

OpenUSD should be a central scene-description and interoperability foundation.

Use its capabilities for:

- Scene hierarchy.
- Layering.
- Composition.
- References.
- Variants.
- Animation interchange.
- Scene organization.
- Collaborative asset workflows.
- Material representation.

However, OpenUSD should not be mistaken for a complete 3D modeling engine.

llmBlend must develop native systems and custom schemas for functionality that requires more specialized authoring data.

This includes detailed sculpt layers, modifier evaluation, procedural operations, advanced rig controls and proprietary animation systems.

## 8.3 Native Project Format

Create a native project format:

`.llmb`

The project should contain:

- Scene description.
- Geometry data.
- Sculpting data.
- Modifier stacks.
- Procedural graphs.
- Materials.
- Texture assets.
- Rigging information.
- Animation data.
- Simulation caches.
- Cameras.
- Lighting.
- Render settings.
- Asset references.
- Operation history.
- Version information.
- Project metadata.

The project format must preserve all editable functionality.

Exports to other formats should never be treated as replacements for the complete native project.

## 8.4 Non-Destructive Editing

The project system must support:

- Undo and redo.
- Operation history.
- Scene snapshots.
- Project checkpoints.
- Non-destructive modifiers.
- Layered modifications.
- Version comparison.
- Branching.
- Rollback.
- Recovery after interruptions.

AI agents must be able to inspect previous operations and revert individual changes without rebuilding entire projects.

---

# 9. Geometry and Modeling Engine

The geometry engine is one of the most important components.

It must support both conventional modeling and highly advanced procedural construction.

## 9.1 Mesh System

Support:

- Vertices.
- Edges.
- Faces.
- Polygons.
- Triangles.
- N-gons.
- Mesh attributes.
- Vertex groups.
- Face sets.
- Normals.
- Tangents.
- UV coordinates.
- Custom attributes.
- Multiple material assignments.
- Mesh instancing.

The mesh system must support both low-poly and extremely high-resolution geometry.

## 9.2 Modeling Operations

Required operations:

- Extrusion.
- Inset.
- Bevel.
- Bridge.
- Loop cuts.
- Knife operations.
- Dissolve.
- Merge.
- Subdivide.
- Decimate.
- Remesh.
- Boolean union.
- Boolean difference.
- Boolean intersection.
- Edge sliding.
- Vertex sliding.
- Face manipulation.
- Loop selection.
- Symmetry.
- Mirror operations.
- Array operations.
- Transformations.
- Deformation.
- Separation.
- Mesh joining.

All operations must be accessible through the native API and Python SDK.

## 9.3 Advanced Modeling

Support:

- Polygon modeling.
- Curve-based modeling.
- Surface modeling.
- Procedural modeling.
- Parametric modeling.
- Mesh deformation.
- Metaballs.
- Point clouds.
- Instancing.
- Geometry generation from external data.
- Precision modeling.
- Complex mechanical assemblies.

## 9.4 Modifier Architecture

Create a non-destructive modifier stack.

Initial modifier families:

- Subdivision.
- Bevel.
- Mirror.
- Array.
- Boolean.
- Solidify.
- Decimate.
- Remesh.
- Smooth.
- Displacement.
- Shrinkwrap.
- Curve deformation.
- Lattice deformation.
- Geometry deformation.

Modifiers must be reorderable, configurable, reversible and evaluable.

The engine should support procedural dependency tracking so changing one modifier does not unnecessarily recalculate unrelated geometry.

---

# 10. Advanced Sculpting Engine

Sculpting must be a first-class subsystem.

It cannot be a simple mesh deformation tool.

## 10.1 Sculpting Architecture

Support both polygonal sculpting and volumetric sculpting.

Recommended foundation:

- Custom C++ sculpting runtime.
- OpenVDB for sparse volumetric data.
- GPU-accelerated sculpt operations where practical.
- OpenSubdiv for subdivision-surface evaluation.

OpenVDB should be used as an underlying volumetric technology, not treated as the complete sculpting solution.

## 10.2 Required Sculpting Features

Brushes:

- Draw.
- Clay.
- Clay Strips.
- Crease.
- Smooth.
- Flatten.
- Scrape.
- Inflate.
- Pinch.
- Grab.
- Snake Hook.
- Elastic Deform.
- Blob.
- Mask.
- Paint.
- Trim.
- Pose.
- Layer.

Brush controls:

- Radius.
- Strength.
- Falloff.
- Pressure sensitivity.
- Spacing.
- Stroke behavior.
- Direction.
- Symmetry.
- Custom alpha.
- Texture influence.

## 10.3 Advanced Sculpting Capabilities

- Dynamic topology.
- Voxel remeshing.
- Multiresolution sculpting.
- Sculpt layers.
- Face sets.
- Masking.
- Mask extraction.
- Symmetry.
- Custom brushes.
- Surface deformation.
- Displacement.
- High-resolution detail preservation.
- Sculpt-to-mesh conversion.
- Mesh-to-volume conversion.
- Volume-to-mesh conversion.
- Surface smoothing.
- Adaptive resolution.
- Detail transfer.

## 10.4 AI Accessibility

Agents must be able to sculpt using both high-level and low-level operations.

Example high-level operation:

`sculpt.add_facial_anatomical_detail(...)`

Example lower-level operations:

- Apply a specific brush to a surface region.
- Modify brush falloff.
- Set mask values.
- Adjust local geometry.
- Remesh a region.
- Inspect surface curvature.
- Compare the resulting mesh against references.

The engine must provide sufficient control for complex sculpting rather than restricting agents to automatically generated base meshes.

---

# 11. Retopology and UV Systems

## 11.1 Retopology

Support:

- Automatic retopology.
- Manual topology editing.
- Quad-based topology.
- Edge-flow management.
- Symmetry.
- Surface snapping.
- Shrinkwrapping.
- Polycount targets.
- Edge-loop generation.
- Topology analysis.
- Non-manifold detection.
- Mesh repair.

The system should preserve important anatomical and deformation-related edge flows.

## 11.2 UV Mapping

Support:

- Automatic UV unwrapping.
- Seam placement.
- Manual UV editing.
- UV packing.
- Multiple UV sets.
- UV distortion analysis.
- Texel density management.
- UDIM workflows.
- UV baking.
- Overlapping UV detection.

AI agents must be able to inspect UV layouts and automatically repair problematic regions.

---

# 12. Procedural Geometry and Node System

Create a powerful procedural system comparable in depth to Blender Geometry Nodes.

It should allow complex assets and entire environments to be generated through reusable node graphs.

## 12.1 Node Types

- Geometry input.
- Geometry output.
- Mesh generation.
- Curve operations.
- Transform.
- Boolean.
- Subdivision.
- Deformation.
- Instance generation.
- Attribute manipulation.
- Field operations.
- Noise.
- Mathematics.
- Simulation.
- Material assignment.
- Texture generation.
- Collection input.
- Object information.
- Procedural distribution.

## 12.2 Graph Capabilities

- Nested groups.
- Reusable groups.
- Typed inputs and outputs.
- Graph validation.
- Dependency evaluation.
- Caching.
- Parallel evaluation.
- GPU execution where appropriate.
- Versioning.
- Debugging.
- Visual inspection.

Agents should be able to build, inspect and modify entire procedural graphs programmatically.

## 12.3 Procedural Asset Generation

Required applications:

- Buildings.
- Terrain.
- Vegetation.
- Rocks.
- Roads.
- Cities.
- Mechanical systems.
- Repeated architectural components.
- Character accessories.
- Large environmental scenes.

A procedural graph should be reproducible using saved input parameters and deterministic random seeds where appropriate.

---

# 13. Materials, Textures and Shaders

The material system must provide complete professional-level material creation.

## 13.1 Material Architecture

Use a node-based material system.

Recommended interchange foundation: MaterialX.

MaterialX provides a platform-independent way to describe material and shading graphs and their standard nodes.

The llmBlend material system must additionally provide native compilation, evaluation and editing.

## 13.2 Material Requirements

Support:

- Physically based rendering.
- Metallic/roughness materials.
- Specular workflows.
- Subsurface scattering.
- Transmission.
- Refraction.
- Emission.
- Anisotropy.
- Clearcoat.
- Layered materials.
- Volumetric materials.
- Hair shading.
- Skin shading.
- Custom shader models.
- Non-photorealistic shading.

## 13.3 Texture System

Support:

- Albedo.
- Roughness.
- Metallic.
- Normal maps.
- Displacement.
- Height maps.
- Ambient occlusion.
- Emission.
- Opacity.
- Procedural textures.
- Image textures.
- Texture painting.
- Texture baking.
- UDIM.
- Texture layering.
- Resolution management.

## 13.4 Node Editor

Provide a complete material node editor with:

- Node creation.
- Connections.
- Grouping.
- Parameters.
- Preview.
- Validation.
- Custom nodes.
- Shader compilation.
- Reusable libraries.

The system must allow agents to generate extremely complex material networks rather than only assigning basic PBR values.

---

# 14. Rigging and Character Systems

Rigging needs to be developed as a complete professional subsystem.

## 14.1 Skeleton System

Support:

- Bone hierarchies.
- Parent-child relationships.
- Custom bone orientations.
- Bone constraints.
- Transform inheritance.
- Multiple skeletons.
- Custom control rigs.
- Skeleton visualization.

## 14.2 Rigging Features

- Forward kinematics.
- Inverse kinematics.
- IK/FK switching.
- Pole targets.
- Bone constraints.
- Custom controllers.
- Automated rig generation.
- Facial rigs.
- Hand rigs.
- Foot controls.
- Spine systems.
- Eye controls.
- Jaw controls.
- Muscle deformation.
- Corrective deformation.
- Custom rigging systems.

## 14.3 Skinning

Support:

- Automatic skinning.
- Weight painting.
- Weight transfer.
- Weight normalization.
- Multi-bone influence.
- Dual quaternion skinning.
- Linear blend skinning.
- Corrective shape keys.
- Deformation testing.

Agents must be able to inspect problematic deformation regions and automatically improve skin weights.

## 14.4 Facial Systems

Support:

- Facial skeletons.
- Blendshapes.
- Shape keys.
- Facial animation controls.
- Eye movement.
- Jaw movement.
- Lip synchronization.
- Expression systems.
- Corrective shapes.

---

# 15. Animation Engine

Animation should be treated as a complete production system rather than a basic keyframe editor.

## 15.1 Animation Fundamentals

Support:

- Keyframes.
- Transform animation.
- Rotation.
- Scale.
- Location.
- Interpolation.
- Bezier curves.
- Linear curves.
- Constant interpolation.
- Animation tracks.
- Animation layers.
- Constraints.
- Drivers.
- Timeline management.

## 15.2 Advanced Animation

- Skeletal animation.
- Facial animation.
- Shape-key animation.
- Procedural animation.
- Motion capture.
- Retargeting.
- Animation blending.
- Inverse kinematics.
- Motion warping.
- Animation state machines.
- Animation graphs.
- Root motion.
- Physics-driven animation.
- Secondary motion.
- Crowd animation.

## 15.3 Non-Linear Animation

Create a non-linear animation system supporting:

- Multiple animation clips.
- Clip sequencing.
- Blending.
- Layering.
- Time scaling.
- Looping.
- Transition blending.
- Animation masking.
- Reusable animation libraries.

## 15.4 Motion Capture

Support importing and processing motion-capture data.

Required functionality:

- Motion capture import.
- Skeleton mapping.
- Retargeting.
- Motion cleanup.
- Foot locking.
- Trajectory inspection.
- Pose correction.
- Motion smoothing.
- Animation conversion.

## 15.5 AI Animation

AI agents should be able to create animations through multiple levels of control.

High-level:

"Create a realistic walking animation for this character."

Intermediate:

- Generate a walking cycle.
- Set stride length.
- Set speed.
- Adjust hip movement.
- Modify arm movement.
- Add secondary motion.

Low-level:

- Directly modify bone transforms.
- Generate keyframes.
- Modify interpolation.
- Adjust animation curves.
- Apply constraints.
- Evaluate individual frames.

The engine must provide all levels.

Animations should be editable after generation.

---

# 16. Rendering Engine

Rendering is a major independent subsystem.

llmBlend should eventually include both real-time and offline rendering.

## 16.1 Real-Time Renderer

Support:

- Physically based shading.
- Real-time lighting.
- Shadow maps.
- Screen-space effects.
- Ambient occlusion.
- Reflections.
- Global illumination solutions.
- Volumetric lighting.
- Atmospheric effects.
- HDR rendering.
- Anti-aliasing.
- Temporal effects.
- GPU-based post-processing.

## 16.2 Offline Renderer

Develop a high-quality path-tracing renderer.

Capabilities:

- Global illumination.
- Multiple light bounces.
- Accurate reflections.
- Refractions.
- Area lights.
- Subsurface scattering.
- Volumetric rendering.
- Motion blur.
- Depth of field.
- Displacement.
- Complex materials.
- High-resolution output.

The renderer must be capable of producing professional-quality images and animation sequences.

## 16.3 GPU Acceleration

Use Vulkan as the primary graphics and compute foundation.

Support hardware ray tracing when available.

Include a fallback path for GPUs without the required ray-tracing features.

Rendering must support resource management across GPU and system memory.

## 16.4 Render Management

Allow:

- Still-image rendering.
- Animation rendering.
- Frame ranges.
- Resolution settings.
- Sample settings.
- Denoising.
- Render layers.
- Render passes.
- Render queues.
- Batch rendering.
- Distributed rendering in future releases.

## 16.5 Off-Screen Rendering

Rendering must work without an open viewport.

The engine should be able to produce:

- Preview images.
- Full-resolution images.
- Animation sequences.
- Render passes.
- Depth maps.
- Normal maps.
- Object masks.
- Other evaluation outputs.

Off-screen rendering is essential for AI visual inspection.

---

# 17. Lighting and Camera Systems

## 17.1 Lighting

Support:

- Point lights.
- Spotlights.
- Directional lights.
- Area lights.
- Environment lighting.
- HDRI lighting.
- Mesh lights.
- Volumetric lighting.
- Emissive materials.
- Light linking.
- Shadow controls.
- Light groups.

Agents should be able to create complete lighting setups and systematically evaluate the results.

## 17.2 Cameras

Support:

- Perspective cameras.
- Orthographic cameras.
- Focal length.
- Aperture.
- Depth of field.
- Focus distance.
- Camera tracking.
- Camera constraints.
- Camera animation.
- Multiple cameras.
- Stereoscopic cameras.
- Motion blur.

---

# 18. Physics and Simulation Engine

Simulation should become a major component of llmBlend.

## 18.1 Required Simulation Systems

- Rigid-body physics.
- Soft-body simulation.
- Cloth.
- Hair.
- Particles.
- Fluid simulation.
- Smoke.
- Fire.
- Destruction.
- Collision systems.
- Rope and spring systems.
- Deformable objects.
- Crowd simulation.

## 18.2 Physics Integration

A suitable initial approach is to integrate established physics technology for specific domains, such as Jolt for rigid-body simulation.

Develop custom simulation systems where the required functionality cannot be provided by external libraries.

OpenVDB can support volumetric storage and processing, but fluid and smoke solvers must be implemented or integrated separately.

## 18.3 Simulation Requirements

- Deterministic simulation where practical.
- Adjustable simulation settings.
- Simulation caching.
- Bake and rebake.
- Frame-range control.
- Collision inspection.
- Performance monitoring.
- GPU acceleration where appropriate.
- Simulation playback.
- Cache versioning.

AI agents must be able to inspect simulation failures, adjust parameters and run simulations again.

---

# 19. Visual Effects and Compositing

The final platform must support professional post-processing and visual effects.

## 19.1 Compositor

Support a node-based compositor.

Required nodes:

- Color correction.
- Exposure.
- Contrast.
- Blur.
- Sharpen.
- Glare.
- Bloom.
- Fog.
- Distortion.
- Lens effects.
- Masking.
- Alpha compositing.
- Keying.
- Image mixing.
- Transform.
- Tracking data.
- Render-pass combination.

## 19.2 Visual Effects

Support:

- Particle effects.
- Procedural effects.
- Volumetrics.
- Fire.
- Smoke.
- Explosions.
- Motion blur.
- Optical effects.
- Camera effects.
- Object destruction.
- Compositing.

## 19.3 Color Management

Use OpenColorIO as the initial color-management foundation.

Support ACES-compatible workflows, consistent color transformations and configurable display transforms.

---

# 20. Additional Creative Capabilities

These are necessary for long-term Blender-level feature coverage.

## 20.1 2D Drawing and Animation

Develop an integrated 2D drawing system.

Support:

- 2D strokes.
- Vector-like drawing operations.
- Layers.
- Frame-based animation.
- 2D/3D integration.
- Brushes.
- Onion skinning.
- Drawing transforms.
- Compositing.

## 20.2 Video Sequencer

Support:

- Video clips.
- Audio tracks.
- Image sequences.
- Timeline editing.
- Transitions.
- Effects.
- Color adjustment.
- Audio synchronization.
- Rendered output.

## 20.3 Motion Tracking

Support:

- Point tracking.
- Camera tracking.
- Object tracking.
- Motion reconstruction.
- Camera solving.
- Scene reconstruction.
- Tracking markers.
- 3D scene integration.

## 20.4 Asset Management

Support:

- Asset libraries.
- Reusable materials.
- Reusable rigs.
- Animation libraries.
- Object libraries.
- Procedural presets.
- Metadata.
- Search.
- Versioning.
- Dependencies.
- Asset linking.

---

# 21. AI Agent Integration Architecture

This is llmBlend's most important product differentiator.

The agent interface must expose every meaningful engine capability.

MCP should be supported, but it must not be the only integration method.

## 21.1 Integration Methods

**MCP**

For integration with existing agents.

**Native API**

A complete typed interface for external applications.

**Python SDK**

For advanced scripting, workflows and procedural asset generation.

**CLI**

For background tasks, batch execution and automation.

**Local WebSocket or IPC event transport**

For receiving progress and status updates. This is an internal communication mechanism, not a web-based application or UI.

## 21.2 Tool Design

Tools should be organized by subsystem.

### Project Tools

- `project.create`
- `project.open`
- `project.save`
- `project.close`
- `project.snapshot`
- `project.restore`
- `project.inspect`
- `project.compare`
- `project.export`

### Scene Tools

- `scene.create`
- `scene.inspect`
- `scene.list_objects`
- `scene.modify`
- `scene.delete_object`
- `scene.duplicate_object`
- `scene.get_hierarchy`
- `scene.validate`

### Geometry Tools

- `geometry.create_mesh`
- `geometry.create_curve`
- `geometry.extrude`
- `geometry.bevel`
- `geometry.boolean`
- `geometry.subdivide`
- `geometry.remesh`
- `geometry.inspect`
- `geometry.modify_topology`
- `geometry.analyze_topology`

### Sculpting Tools

- `sculpt.apply_brush`
- `sculpt.set_mask`
- `sculpt.remesh`
- `sculpt.subdivide`
- `sculpt.smooth`
- `sculpt.modify_region`
- `sculpt.inspect_surface`

### Retopology and UV Tools

- `retopo.generate`
- `retopo.inspect`
- `retopo.repair`
- `uv.unwrap`
- `uv.pack`
- `uv.inspect`
- `uv.analyze_distortion`

### Material Tools

- `material.create`
- `material.modify`
- `material.generate_graph`
- `material.connect_nodes`
- `material.compile`
- `material.inspect`

### Rigging Tools

- `rig.create`
- `rig.generate_skeleton`
- `rig.add_bone`
- `rig.create_ik`
- `rig.auto_skin`
- `rig.paint_weights`
- `rig.validate`
- `rig.inspect_deformation`

### Animation Tools

- `animation.create`
- `animation.add_keyframe`
- `animation.modify_curve`
- `animation.generate_clip`
- `animation.retarget`
- `animation.blend`
- `animation.evaluate`
- `animation.inspect`

### Rendering Tools

- `render.preview`
- `render.image`
- `render.animation`
- `render.set_quality`
- `render.set_camera`
- `render.get_status`
- `render.inspect_output`

### Simulation Tools

- `simulation.configure`
- `simulation.run`
- `simulation.bake`
- `simulation.inspect`
- `simulation.validate`

### Viewer Tools

- `viewer.open`
- `viewer.close`
- `viewer.show_asset`
- `viewer.show_scene`
- `viewer.play_animation`
- `viewer.set_display_mode`

This is an initial interface inventory, not an exhaustive limit on the available tools.

## 21.3 Tool Design Requirements

Every operation should have:

- A clear description.
- Typed input parameters.
- Typed output data.
- Validation.
- Error handling.
- Permission requirements.
- Asynchronous job support where necessary.
- Progress reporting.
- Cancellation support.
- Optional undo or rollback support.

Avoid ambiguous tools that perform many unrelated operations.

The agent should be able to understand exactly what each tool does.

## 21.4 High-Level and Low-Level APIs

llmBlend must support multiple abstraction levels.

**High-level semantic operations**

Examples:

- Create a complete character.
- Generate a detailed building.
- Rig a humanoid.
- Create a walking animation.
- Produce a realistic material.
- Create a cinematic scene.

**Intermediate operations**

Examples:

- Generate anatomical geometry.
- Create a facial rig.
- Set up skinning.
- Generate UVs.
- Create material graphs.
- Generate motion curves.

**Low-level operations**

Examples:

- Modify individual vertices.
- Edit bone transforms.
- Change individual weights.
- Apply sculpt strokes.
- Connect individual shader nodes.
- Edit specific animation keyframes.

An agent must never be restricted to high-level operations.

Low-level access is necessary for precision, debugging and complex creative work.

---

# 22. Autonomous Creation and Quality Improvement

This is another central feature.

llmBlend should include a complete system that allows external agents to create assets, inspect results and improve them autonomously.

## 22.1 Autonomous Workflow

The expected workflow:

1. Receive a creative request.
2. Inspect the current project.
3. Break the request into production tasks.
4. Build a dependency graph.
5. Create a production plan.
6. Execute modeling operations.
7. Create materials and textures.
8. Generate rigs where needed.
9. Create animation systems.
10. Configure lighting and cameras.
11. Render previews.
12. Inspect visual output.
13. Validate technical properties.
14. Identify problems.
15. Apply corrections.
16. Repeat relevant steps.
17. Run final validation.
18. Save the finished project.
19. Export requested deliverables.

## 22.2 Visual Evaluation

The engine must provide tools that make visual inspection possible without opening the viewer.

Generate:

- Viewport screenshots.
- Off-screen rendered images.
- Turntable sequences.
- Wireframe previews.
- Normal maps.
- Depth maps.
- Object masks.
- UV previews.
- Rig previews.
- Animation frame previews.

Agents can use their own visual understanding to inspect these outputs.

llmBlend should also provide structured technical diagnostics.

## 22.3 Technical Validation

The engine should be able to detect:

- Non-manifold geometry.
- Degenerate faces.
- Invalid normals.
- Self-intersections.
- Broken mesh relationships.
- Unconnected material nodes.
- Missing textures.
- Invalid UV maps.
- Broken rig hierarchies.
- Incorrect weight distributions.
- Animation discontinuities.
- Unintended object intersections.
- Simulation instability.
- Missing scene dependencies.
- Rendering errors.

## 22.4 Iterative Improvement Loop

The system should support:

Create → Inspect → Diagnose → Modify → Validate → Repeat.

The agent should be able to target individual defects without regenerating an entire asset.

Examples:

- Correct an elbow deformation by modifying weights.
- Fix an intersecting armor plate by changing geometry.
- Improve a material by adjusting shader parameters.
- Correct an animation foot slide by modifying the relevant curves.
- Repair shading artifacts by analyzing normals and topology.

## 22.5 Autonomous Task Management

The Rust runtime should maintain a task graph.

Each task needs:

- Task identifier.
- Dependencies.
- Status.
- Priority.
- Resource requirements.
- Input artifacts.
- Output artifacts.
- Retry policy.
- Cancellation support.
- Execution history.

Independent operations can run concurrently, but the scheduler must respect dependencies and GPU memory limits.

Autonomous workflows need configurable execution budgets, stop conditions and maximum retry limits to avoid infinite refinement loops.

## 22.6 Important AI Boundary

llmBlend is the creative engine and agent infrastructure, not necessarily the language model itself.

External AI agents remain responsible for interpreting creative instructions and making semantic decisions.

llmBlend is responsible for accurately executing their instructions, providing useful feedback and exposing the complete state of the project.

The architecture should be model-agnostic.

---

# 23. Performance and Optimization

Performance is a primary design consideration.

## 23.1 GPU Architecture

Vulkan should provide the main graphics and compute backend.

The engine should use GPU acceleration for applicable workloads, including:

- Rendering.
- Geometry processing.
- Sculpting operations.
- Subdivision evaluation.
- Texture operations.
- Particle processing.
- Animation deformation.
- Simulation.
- Image processing.

GPU execution should use asynchronous compute when supported and beneficial.

## 23.2 CPU Architecture

The engine should use:

- Multithreading.
- Task-based execution.
- SIMD.
- Memory pooling.
- Efficient data-oriented structures.
- Cache-aware algorithms.
- Asynchronous asset loading.
- Parallel scene evaluation.

## 23.3 Memory Management

llmBlend must efficiently manage:

- System RAM.
- GPU VRAM.
- Asset caches.
- Texture memory.
- Geometry buffers.
- Render targets.
- Simulation caches.

Large projects should not require the entire project to remain resident in VRAM.

Implement streaming, caching, selective loading and memory-aware evaluation.

## 23.4 Performance Targets

Initial engineering targets:

| Metric | Target |
|---|---|
| Background startup | Under 5 seconds on supported hardware |
| Metadata API queries | Under 100 ms p95 under normal local load |
| Command submission | Under 250 ms p95, excluding actual execution |
| Viewer startup | Under 3 seconds after engine initialization |
| Standard viewport | Aim for 60 FPS at 1080p on recommended hardware for an agreed benchmark scene |
| Autosave | Configurable, with a 60-second default interval |
| Crash recovery | Restore from the most recent valid checkpoint |
| Long operations | Non-blocking with progress reporting and cancellation |

These are engineering targets to validate, not guarantees for arbitrary scenes.

Performance must be measured using multiple scene complexity classes.

---

# 24. Native Viewer and Rendering Performance

The viewer must support:

- Smooth camera navigation.
- GPU-based display.
- Asynchronous resource uploads.
- Progressive previews.
- LOD handling.
- Viewport culling.
- Instancing.
- Efficient scene updates.
- Animation playback.
- Real-time rendering.

The viewer should not duplicate the entire project state unnecessarily.

It should reference engine-managed resources and request only what is needed for the current display.

---

# 25. Import and Export

llmBlend must support interoperability with established 3D applications and production tools.

## 25.1 Required Formats

| Format | Intended use |
|---|---|
| USD / USDA / USDC | Full scene interchange |
| USDZ | Packaged scene delivery |
| GLTF / GLB | Real-time assets and animation |
| FBX | Character and animation interchange |
| OBJ | Static geometry |
| STL | 3D printing |
| 3MF | 3D printing |
| Alembic | Geometry and animation caches |
| BVH | Motion data |
| EXR | Professional render output |
| PNG / TIFF | Image output |

## 25.2 Native Project Preservation

The `.llmb` format must preserve all editable project information.

Interchange formats must be tested for data fidelity.

Some formats cannot preserve every proprietary feature. For example, glTF 2.0 has defined constraints on its core animation and material representations.

Therefore:

- Native projects must retain complete functionality.
- Exports must identify unsupported or converted features.
- Lossy exports must generate warnings.
- Round-trip tests must be available.
- Export reports should identify lost information.

## 25.3 Import Pipeline

Imported assets should be analyzed automatically.

The engine should detect:

- Geometry.
- Topology.
- Materials.
- Textures.
- Skeletons.
- Animations.
- Missing references.
- Invalid data.
- Compatibility issues.

Where possible, the agent should be able to repair imported assets.

---

# 26. Plugin and Extension System

llmBlend must be extensible.

Support:

- Native C++ extensions.
- Python extensions.
- Custom geometry operations.
- Custom modeling tools.
- Custom sculpt brushes.
- Custom material nodes.
- Custom animation systems.
- Custom import/export modules.
- Custom simulation modules.
- Agent tool extensions.

Plugins must be versioned and isolated where possible.

Native plugins are trusted code and should require explicit installation and appropriate permissions.

The plugin system should expose stable public interfaces rather than allowing plugins to depend on internal implementation details.

---

# 27. Security and Reliability

Since AI agents can execute operations autonomously, safety and project integrity are essential.

## 27.1 Permission System

Allow users to configure:

- Project read access.
- Project modification access.
- File import permissions.
- File export permissions.
- Python execution permissions.
- Native plugin permissions.
- Network access.
- Viewer launch permissions.
- Render permissions.
- Resource usage limits.

## 27.2 Project Safety

Implement:

- Automatic checkpoints.
- Transactional edits.
- Operation rollback.
- Crash recovery.
- Project integrity checks.
- Asset path validation.
- Dependency validation.

Agents should not be able to silently overwrite unrelated user files.

## 27.3 Runtime Reliability

A failure in one subsystem should not bring down the entire product.

Examples:

- A failed render should not destroy the scene.
- A failed Python script should not crash C++.
- A viewer crash should not interrupt background operations.
- A failed import should not corrupt an existing project.

---

# 28. Testing and Quality Assurance

Testing must be continuous throughout development.

## 28.1 Engine Testing

- Geometry unit tests.
- Topology validation.
- Sculpting operation tests.
- Modifier tests.
- UV tests.
- Material compilation tests.
- Shader tests.
- Animation evaluation tests.
- Rigging tests.
- Physics tests.
- Rendering comparisons.
- Import/export tests.

## 28.2 Agent Integration Testing

Create a standardized suite of agent tasks.

Examples:

1. Build a complex mechanical assembly.
2. Sculpt a detailed organic character.
3. Generate a complete humanoid rig.
4. Create and modify a walking animation.
5. Create a multi-material object.
6. Produce a detailed environment.
7. Create a cinematic render.
8. Identify and fix malformed geometry.
9. Repair broken UVs.
10. Correct animation deformation issues.

Measure:

- Task completion.
- Tool reliability.
- Number of required operations.
- Time to completion.
- Geometry validity.
- Visual quality.
- Recovery from errors.
- Reproducibility.

## 28.3 Benchmarking

Maintain repeatable benchmark scenes for:

- Small objects.
- Dense mechanical models.
- High-poly sculpts.
- Complex characters.
- Large environments.
- Multiple animated characters.
- Heavy simulations.
- High-resolution rendering.

Performance regression tests should run against every major engine release.

## 28.4 Blender Comparison

Use comparable tasks and assets in Blender and llmBlend.

Compare:

- Geometry quality.
- Sculpting capability.
- Animation quality.
- Render quality.
- Performance.
- Memory consumption.
- Workflow completion.
- Agent tool efficiency.
- Error handling.

Do not declare superiority without measurable results.

---

# 29. Development Roadmap

The development should be phased, but the architecture must account for the final product from the beginning.

The initial release does not need every Blender feature. It must establish the underlying systems correctly so later features integrate without major architectural rewrites.

## Phase 0 — Architecture and Technical Foundation

**Objective:** Establish the project structure and validate the central architecture.

Tasks:

- Create C++ engine repository.
- Create Rust runtime repository or module.
- Establish Python SDK structure.
- Configure CMake and Cargo.
- Set up Vulkan.
- Set up Qt 6.
- Establish IPC protocol.
- Create initial project format.
- Integrate OpenUSD.
- Create logging and diagnostics.
- Create task management infrastructure.
- Build a minimal headless engine.
- Build a minimal native viewer.
- Establish automated testing.

Deliverable:

A functioning native application architecture where an external agent can connect to the background engine, create a simple object, save a project and request the viewer.

## Phase 1 — Core Engine and Agent Integration

**Objective:** Build the first usable version of llmBlend.

Tasks:

- Scene graph.
- Object management.
- Basic mesh structures.
- Transform systems.
- Primitive generation.
- Mesh operations.
- Material assignment.
- Basic camera and lighting.
- Off-screen rendering.
- Native viewer.
- Python bindings.
- MCP server.
- CLI.
- Project saving.
- Undo and redo.
- Checkpoint system.

Deliverable:

An agent can create, modify, inspect, save and display 3D projects without manually interacting with an application.

## Phase 2 — Advanced Geometry and Modeling

**Objective:** Build serious professional modeling capabilities.

Tasks:

- Advanced mesh operations.
- Modifier architecture.
- Boolean engine.
- Subdivision.
- Curves.
- Surface modeling.
- Parametric geometry.
- Geometry node system.
- Instancing.
- Topology inspection.
- Mesh validation.
- Import/export foundation.

Deliverable:

Agents can construct complex mechanical objects, structures and procedural assets.

## Phase 3 — Professional Sculpting

**Objective:** Make detailed organic asset creation possible.

Tasks:

- Sculpt data architecture.
- Dynamic topology.
- Voxel remeshing.
- Sculpt brushes.
- Multiresolution system.
- Sculpt layers.
- Masking.
- Face sets.
- Surface smoothing.
- Retopology.
- UV tools.
- High-resolution detail preservation.

Deliverable:

Agents can produce and refine detailed organic 3D assets.

## Phase 4 — Materials, Textures and Rendering

**Objective:** Build professional material and rendering systems.

Tasks:

- Material graph.
- MaterialX integration.
- Texture system.
- Texture painting.
- UV baking.
- PBR shader system.
- Real-time renderer.
- Path tracer.
- Lighting.
- Camera system.
- Denoising.
- Render passes.
- Color management.

Deliverable:

Agents can create detailed, textured and realistically rendered scenes.

## Phase 5 — Rigging and Character Animation

**Objective:** Enable complete animated character production.

Tasks:

- Skeleton system.
- Bone hierarchy.
- Skinning.
- Automatic weight assignment.
- IK/FK.
- Rig controls.
- Facial systems.
- Animation curves.
- Keyframes.
- Animation tracks.
- Animation layers.
- Motion capture import.
- Retargeting.
- Animation blending.
- Deformation diagnostics.

Deliverable:

Agents can create, rig, animate and validate characters.

## Phase 6 — Physics and Simulation

**Objective:** Build advanced dynamic scene capabilities.

Tasks:

- Rigid bodies.
- Soft bodies.
- Cloth.
- Hair.
- Particles.
- Fluids.
- Smoke.
- Fire.
- Destruction.
- Simulation caching.
- Collision systems.
- GPU acceleration where practical.

Deliverable:

Agents can generate, simulate and render dynamic environments and effects.

## Phase 7 — Advanced Production Systems

**Objective:** Complete the broader 3D production workflow.

Tasks:

- Compositor.
- Visual effects.
- Motion tracking.
- 2D animation.
- Video sequencer.
- Advanced asset management.
- Additional animation systems.
- Professional pipeline integration.
- Complete format interoperability.

Deliverable:

A much broader professional creative application with the major functionality of a full production suite.

## Phase 8 — Autonomous Production Intelligence

**Objective:** Make llmBlend especially powerful for AI agents.

Tasks:

- Advanced semantic operations.
- Autonomous task graphs.
- Quality inspection.
- Visual evaluation workflows.
- Automated debugging.
- Incremental correction.
- Multi-agent operation support.
- Scene-level optimization.
- Intelligent resource scheduling.
- Production-quality benchmarks.

Deliverable:

AI agents can independently complete complex 3D production workflows and use visual and technical feedback to improve results.

## Phase 9 — Performance and Professional Parity

**Objective:** Optimize and complete the long-term Blender alternative.

Tasks:

- Performance optimization.
- Large-scene management.
- GPU memory improvements.
- Advanced rendering.
- High-resolution sculpt optimization.
- Complex simulation optimization.
- Workflow refinement.
- Compatibility improvements.
- Full documentation.
- Professional usability testing.

Deliverable:

llmBlend becomes a mature, standalone 3D platform capable of competing with professional creative software.

---

# 30. Initial MVP Definition

The MVP must not attempt to implement every advanced subsystem immediately.

However, it must demonstrate the final architecture rather than becoming a throwaway prototype.

## MVP Required Features

**Runtime**
- Rust background service.
- C++ engine process.
- Typed IPC.
- Task management.
- Python integration.

**Agent integration**
- MCP server.
- Python SDK.
- CLI.
- Project inspection.
- Typed modeling operations.

**Geometry**
- Scene graph.
- Mesh creation.
- Primitive creation.
- Mesh transforms.
- Extrusion.
- Bevel.
- Boolean operations.
- Subdivision.

**Materials**
- Basic PBR materials.
- Texture assignment.
- Material inspection.

**Rendering**
- Off-screen rendering.
- Basic real-time viewport renderer.
- Basic offline rendering.

**Viewer**
- Native Qt application.
- On-demand launch.
- Model inspection.
- Orbit, zoom and pan.
- Material preview.
- Animation playback foundation.

**Project**
- Native `.llmb` format.
- Save and load.
- Undo and redo.
- Checkpoints.

## MVP Demonstration

An external AI agent should be able to:

1. Connect to llmBlend.
2. Create a new project.
3. Generate a complex mechanical object.
4. Modify its geometry.
5. Assign multiple materials.
6. Set up lighting and a camera.
7. Produce a render without opening the viewer.
8. Inspect the result.
9. Save the project.
10. Request the native viewer.
11. Display the finished model to the user.

This is the first complete proof of the architecture.

---

# 31. System Requirements

## Initial Development Target

**Operating system:** Windows 11 x64.

**CPU:** Modern multi-core processor.

**RAM:** 32 GB minimum development target; 64 GB or more recommended for heavier scenes.

**GPU:** Vulkan-compatible discrete GPU.

**VRAM:** 8 GB minimum development target, with 12 GB or more recommended.

**Storage:** SSD, preferably NVMe.

The engine must scale with available resources and should not assume all users have workstation GPUs.

## Hardware Scalability

Support:

- NVIDIA GPUs.
- AMD GPUs.
- Intel GPUs where Vulkan support is sufficient.

GPU-specific acceleration should be optional rather than mandatory.

Do not make CUDA a core dependency.

The primary graphics and compute path should remain Vulkan-based.

---

# 32. Repository Structure

Suggested initial repository organization:

```text
llmBlend/
│
├── engine/
│   ├── core/
│   ├── scene/
│   ├── geometry/
│   ├── modeling/
│   ├── sculpting/
│   ├── retopology/
│   ├── uv/
│   ├── modifiers/
│   ├── procedural/
│   ├── materials/
│   ├── textures/
│   ├── rigging/
│   ├── animation/
│   ├── physics/
│   ├── simulation/
│   ├── rendering/
│   ├── compositing/
│   ├── camera/
│   ├── lighting/
│   ├── assets/
│   ├── import_export/
│   └── gpu/
│
├── runtime/
│   ├── orchestration/
│   ├── scheduler/
│   ├── ipc/
│   ├── project/
│   ├── persistence/
│   ├── permissions/
│   ├── recovery/
│   └── diagnostics/
│
├── python/
│   ├── llmblend/
│   ├── sdk/
│   ├── automation/
│   ├── procedural/
│   └── extensions/
│
├── agents/
│   ├── mcp/
│   ├── tools/
│   ├── schemas/
│   └── examples/
│
├── viewer/
│   ├── application/
│   ├── viewport/
│   ├── scene_inspector/
│   ├── animation_viewer/
│   └── rendering/
│
├── shaders/
│   ├── glsl/
│   ├── hlsl/
│   ├── materials/
│   └── compute/
│
├── integrations/
│   ├── openusd/
│   ├── openvdb/
│   ├── opensubdiv/
│   ├── materialx/
│   ├── opencolorio/
│   └── physics/
│
├── tests/
│   ├── unit/
│   ├── integration/
│   ├── geometry/
│   ├── sculpting/
│   ├── animation/
│   ├── rendering/
│   ├── performance/
│   └── agent_benchmarks/
│
├── docs/
│   ├── architecture/
│   ├── api/
│   ├── sdk/
│   ├── engine/
│   └── development/
│
├── CMakeLists.txt
├── Cargo.toml
└── README.md
```

The repository structure may evolve as subsystems mature, but module boundaries must remain clear.

---

# 33. Engineering Standards

All development must follow these requirements.

## Architecture

- Modular subsystems.
- Explicit interfaces.
- Minimal circular dependencies.
- Versioned APIs.
- Clear process boundaries.
- Independent subsystem testing.
- Extensible plugin architecture.

## C++

- Modern C++.
- RAII.
- Explicit resource ownership.
- Consistent memory management.
- Multithreaded execution where beneficial.
- Avoid unnecessary allocations in performance-critical paths.
- Extensive unit tests.

## Rust

- Safe concurrency.
- Explicit ownership.
- Async task management where appropriate.
- Structured errors.
- Graceful process management.
- Strict IPC validation.

## Python

- Type annotations.
- Documented SDK.
- Stable API contracts.
- Isolated execution for untrusted workflows.
- Avoid unnecessary Python-side computation.

## GPU

- Explicit GPU resource lifetime management.
- Shader validation.
- GPU profiling.
- Device capability detection.
- Graceful fallback for unsupported features.
- Memory budget awareness.

## Documentation

Every public API must have documentation and working examples.

Every subsystem must document:

- Purpose.
- Inputs.
- Outputs.
- Data structures.
- Dependencies.
- Limitations.
- Performance considerations.
- Error conditions.

---

# 34. Key Architectural Decisions

The following decisions should be considered foundational.

| Decision | Requirement |
|---|---|
| Core engine | C++ |
| Infrastructure | Rust |
| Creative automation | Python |
| GPU shaders | GLSL / HLSL |
| Graphics API | Vulkan |
| Native application | Qt 6 |
| Scene foundation | OpenUSD |
| Sculpting foundation | Custom engine + OpenVDB |
| Subdivision | OpenSubdiv |
| Materials interchange | MaterialX |
| Color management | OpenColorIO |
| Agent protocol | MCP + native API + Python SDK |
| Application behavior | Headless by default |
| Visual interface | Native and on demand |
| Project format | `.llmb` |
| Browser dependencies | None |
| TypeScript dependencies | None |
| Blender runtime dependency | None |

The use of external libraries is encouraged when they provide mature, well-defined functionality. However, llmBlend must own its central creative engine, project architecture, agent interface and autonomous production workflow.

---

# 35. Definition of Done

llmBlend should not be considered a complete Blender alternative until it meets the following requirements.

### Creative capabilities

- Professional geometry modeling.
- Advanced sculpting.
- Retopology.
- UV editing.
- Procedural modeling.
- Material authoring.
- Texture painting.
- Advanced rigging.
- Professional animation.
- Motion capture and retargeting.
- Physics and simulations.
- Real-time rendering.
- Offline path tracing.
- Compositing.
- Visual effects.
- Camera systems.
- 2D drawing and animation.
- Video sequencing.

### AI integration

- Every major feature is accessible programmatically.
- Complete Python SDK.
- Stable native API.
- MCP integration.
- Background execution.
- Long-running asynchronous operations.
- Progress reporting.
- Project inspection.
- Automated validation.
- Visual feedback.
- Autonomous iterative improvements.

### Product architecture

- No dependency on Blender for execution.
- No requirement for a visible 3D window.
- Native viewer can open independently.
- Projects remain fully editable.
- Native project recovery works.
- Multiple tasks can be scheduled.
- GPU and CPU resources are managed.
- Third-party extensions are supported.

### Quality

- Comparable creative functionality to Blender across defined feature areas.
- Production-quality results in tested workflows.
- Stable operation on supported hardware.
- Repeatable benchmark results.
- No major data loss or project corruption.
- Reliable import/export workflows.

### Competitive success

llmBlend should ultimately be more effective than Blender for autonomous AI-driven 3D workflows.

It must demonstrate measurable advantages in agent integration, task execution, programmatic control, iterative refinement and background operation.

---

# 36. Final Product Direction

llmBlend is intended to become a foundational creative engine for the next generation of autonomous AI agents.

It should not merely allow an AI to generate a few meshes or execute a handful of modeling commands.

It should give an AI agent the complete capabilities of a professional 3D production environment.

An agent should be able to independently:

- Build characters from scratch.
- Sculpt intricate details.
- Create complex mechanical assemblies.
- Generate sophisticated environments.
- Construct advanced material systems.
- Build complete character rigs.
- Create realistic animations.
- Simulate complex physical interactions.
- Produce cinematic scenes.
- Render final production-quality output.
- Inspect and correct its own work.

All of this should happen through the underlying engine without requiring a visible application window.

When a person wants to see the result, the agent should be able to open the native llmBlend viewer and present the finished work.

**The ultimate vision: llmBlend is to AI agents what a complete professional 3D production studio is to a human artist — except every tool, every operation and every stage of production is designed to be directly accessible, controllable and usable by autonomous AI systems.**

---

# 37. Technical Reference Material

The following projects and specifications should be studied during implementation. They are foundations and references, not substitutes for the llmBlend product itself.

| Project / Standard | Relevant documentation |
|---|---|
| OpenUSD | https://openusd.org/release/ |
| OpenVDB | https://www.openvdb.org/documentation/ |
| OpenSubdiv | https://opensubdiv.org/ |
| MaterialX | https://materialx.org/ |
| Vulkan | https://docs.vulkan.org/ |
| Qt 6 | https://doc.qt.io/qt-6/ |
| OpenColorIO | https://opencolorio.org/ |
| OpenImageIO | https://openimageio.readthedocs.io/ |
| glTF | https://registry.khronos.org/glTF/ |
| Assimp | https://github.com/assimp/assimp |
| Jolt Physics | https://github.com/jrouwe/JoltPhysics |

**Implementation priority:** Establish the architecture, project system, native engine and agent interface first. Build the production capabilities incrementally on top of that foundation without compromising the full long-term vision.