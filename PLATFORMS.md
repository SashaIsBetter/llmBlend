# llmBlend 0.7 | Windows and Apple Silicon

## Run

Open **Open Studio.cmd** on Windows. The Windows demo package includes Ember, a synthetic 37-frame gas bake. Open it and select Play or scrub to frame 32. The viewport uses a point proxy. Select GPU, DXR or Reference beside Render for integrated volume shading. See [the clip](data/ember.mp4) and [measurement report](data/ember-report.json). Run `python python/ember.py --gpu` to reproduce the bake without changing the active scene. Omit --gpu to use CPU.

The development repository contains source, scripts and workflows. It excludes local projects, logs, dependencies, executable builds and credentials. Clean CI releases start with an empty project. Use the supplied Python generators to create examples. Keep the distribution together in a writable directory.

## Apple Silicon

The Mac build targets arm64 and macOS 14 or later. It shares the Rust service, C++ engine, Qt interface, Python client, scene files and MCP protocol with Windows. The Mac viewer uses Metal, offline rendering can trace triangles through Metal acceleration structures, and AVFoundation encodes H.264. The CPU reference is available independently. Double-precision OpenCL operations still require a compatible device.

Extract llmBlend-macos-arm64.zip to a writable folder and open llmBlend.app. The app contains its own Qt frameworks. It is ad hoc signed and lacks Apple notarization. Only install a build you trust. For an installation in /Applications configure the MCP command as /Applications/llmBlend.app/Contents/MacOS/llmblend with the single argument mcp. Projects and settings live under ~/Library/Application Support/llmBlend. LLMBLEND_HOME overrides that directory for isolated tests.

To build from source install Xcode command line tools, Homebrew, stable Rust and Python 3.11+. Run bash release/mac.sh on Apple Silicon. The script installs build dependencies through Homebrew when QT_ROOT_DIR is unset. Run python3 tests/mac_bundle.py after packaging. A hosted runner without Metal ray tracing skips GPU execution. Run python3 tests/backend.py app metal on a compatible Mac to exercise all eight passes and compare to CPU.

## Releases and updates

The Studio workflow runs isolated CPU tests on Windows and macOS for pushes to main. Only when both jobs pass can it publish a build-numbered GitHub release. Hardware tests run separately on compatible systems. Local changes only reach the release channel after a commit and push. The workflow requires GitHub Actions and release write permission.

On a clean CI distribution the launcher checks for newer builds through the authenticated GitHub CLI and Python 3.11+. Build 7 uses gh auth login for automatic checks. You can always download and run the [latest release](https://github.com/SashaIsBetter/llmBlend/releases/latest) without signing in. The updater matches repository, platform and increasing build number. It verifies the GitHub asset SHA-256 digest and tool catalog before swapping runtime files. It defers when the viewer, jobs or undo history are active. Windows keeps rollback-BUILD in the installation. Mac replaces the whole app and retains the previous bundle in a hidden sibling folder beginning with .llmBlend-previous-. Scene files and permissions are preserved. Keep backups. Repository administrators and release writers are trusted to publish executable code. The digest checks integrity. Independent publisher signing remains open.

Use studio.status to inspect release metadata and the last check. Use studio.auto_update with enabled set to false or true to pause or resume startup checks. An empty updates.off in the Windows installation or the Mac support directory disables updates independently. Missing credentials, no connection or an unavailable release leave the installed app usable. A source checkout or locally created demo ZIP stays independent of the automatic release channel. The Windows bootstrap and updater require manual replacement. On Mac the launcher checks for Python in /opt/homebrew/bin and /usr/local/bin, then tries system Python if developer tools are installed. GitHub release publishing and live cross-platform updates require a configured remote and successful CI.

## Verification

Use `python tests/energy.py app --gpu --dxr` on compatible Windows hardware. Omit both flags for CPU-only checks. See [simulation controls](PHYSICS.md) for units, verification semantics and model limitations.
