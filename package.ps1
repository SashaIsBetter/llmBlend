$ErrorActionPreference="Stop"
Set-Location $PSScriptRoot
$release="dist/llmBlend-"+(Get-Date -Format yyyyMMdd-HHmmss)
New-Item -ItemType Directory -Path $release,"$release/data","$release/python" | Out-Null
Copy-Item app $release -Recurse
Copy-Item PHYSICS.md $release
Copy-Item PLATFORMS.md $release
Copy-Item python/ember.py "$release/python/"
Copy-Item data/ember-report.json,data/ember.mp4,data/ember.png,data/project-Ember.llmb "$release/data/"
Copy-Item deps/JoltPhysics-5.3.0/LICENSE "$release/Jolt-LICENSE.txt"
Copy-Item python/cascade.py "$release/python/"
Copy-Item data/project-Cascade.llmb,data/cascade-report.json,data/cascade-glass.png,data/cascade.png,data/cascade.mp4 "$release/data/"
Copy-Item permissions.json,PRD.md,PRD-STATUS.md,STUDIO.md,MODELING.md,README.md,AGENTS.md,'Open Studio.cmd' $release
Copy-Item python/llmblend.py,python/demo.py,python/show.py,python/fit_demo.py,python/rill.py,python/tandem.py "$release/python/"
Copy-Item deps/manifold-3.2.1/LICENSE "$release/Manifold-LICENSE.txt"
Copy-Item data/project-AX-09.llmb,data/tools.json,data/project-Tandem.llmb,data/tandem-report.json,data/tandem.png,data/tandem-uv.png,data/tandem.mp4,data/Tandem.glb,data/rill-report.json,data/rill.png,data/project-Rill.llmb,'data/project-Verified fit.llmb',data/fit-report.json,data/fit-specification.md,data/fit.png "$release/data/"
Copy-Item data/project-AX-09.llmb "$release/data/active.llmb"
Compress-Archive -Path $release -DestinationPath "$release.zip"
Get-Item "$release.zip" | Select-Object FullName,Length
