# llmBlend 0.6 | Windows and Apple Silicon

## Run

Open **Open Studio.cmd** on Windows. The Windows demo package includes Ember, a synthetic 37-frame gas bake. Open it and select Play or scrub to frame 32. The viewport uses a point proxy. Select GPU, DXR or Reference beside Render for integrated volume shading. See [the clip](data/ember.mp4) and [measurement report](data/ember-report.json). Run `python python/ember.py --gpu` to reproduce the bake without changing the active scene. Omit --gpu to use CPU.

The development repository contains source, scripts and workflows. It excludes local projects, logs, dependencies, executable builds and credentials. Clean CI releases start with an empty project. Use the supplied Python generators to create examples. Keep the distribution together in a writable directory.

## macOS build

The Mac port uses the same C++20, Rust, Python, Qt, Jolt, Manifold, shader and MCP code. It targets Apple Silicon. It uses Unix sockets and file locking, Vulkan via MoltenVK, the system OpenCL framework when available, and FFmpeg with libx264 and FFprobe for H.264 sequences. DXR is Windows-specific. There is no native Metal ray tracing path. Devices without double-precision OpenCL need CPU liquid pressure and sculpt smoothing. GPU support, image parity and performance on Mac require testing on the actual hardware.

For a source build install Xcode command line tools, Homebrew, current stable Rust (1.89 or newer) and Python 3.11+. Run `bash release/mac.sh` from the checkout. It installs Homebrew dependencies, checks pinned archive hashes, builds the service, engine and viewer, and creates a distribution under dist. Launch the llmBlend.app inside that folder. The launcher needs its sibling app directory. The Mac distribution currently depends on Homebrew qtbase, vulkan-loader, molten-vk and ffmpeg. It is a development build without Apple notarization. The Mac MCP command is the absolute path to app/llmblend followed by mcp. The Python client picks the native executable on macOS. Keep scripts, MCP and viewer attached to the same distribution.

## Releases and updates

The Studio workflow runs isolated CPU tests on Windows and macOS for pushes to main. Only when both jobs pass can it publish a build-numbered GitHub release. Hardware tests run separately on compatible systems. Local changes only reach the release channel after a commit and push. The workflow requires GitHub Actions and release write permission.

On a clean CI distribution the launcher checks for newer builds through the authenticated GitHub CLI and Python 3.11+. Private repository users need gh auth login. The updater matches repository, platform and increasing build number. It verifies the GitHub asset SHA-256 digest and tool catalog before swapping runtime files. It defers when the viewer, jobs or undo history are active. Previous files go to rollback-BUILD in that installation. Scene files and permissions are preserved. Keep backups. Repository administrators and release writers are trusted to publish executable code. The digest checks integrity. Independent publisher signing remains open.

Create an empty updates.off file beside release.json to disable checks. Missing credentials, no connection or an unavailable release leave the installed app usable. A source checkout or locally created demo ZIP stays independent of the automatic release channel. The Python updater and bootstrap launcher remain fixed until manually replaced. GitHub release publishing and live cross-platform updates require a configured remote and successful CI.

## Verification

Use `python tests/energy.py app --gpu --dxr` on compatible Windows hardware. Omit both flags for CPU-only checks. See [simulation controls](PHYSICS.md) for units, verification semantics and model limitations.
