$ErrorActionPreference="Stop"
Set-Location "$PSScriptRoot/.."
function Invoke-BuildStep($program,[string[]]$arguments){
  & $program @arguments
  if($LASTEXITCODE -ne 0){throw "$program failed"}
}
Invoke-BuildStep python @("release/deps.py")
New-Item -ItemType Directory -Force app/platforms,data | Out-Null
Invoke-BuildStep cmake @("-S",".","-B","build","-G","Ninja","-DCMAKE_BUILD_TYPE=Release","-DCMAKE_POLICY_VERSION_MINIMUM=3.5","-DCMAKE_PREFIX_PATH=$env:QT_ROOT_DIR")
Invoke-BuildStep cmake @("--build","build","--parallel","4")
Invoke-BuildStep cargo @("build","--release","--locked")
Copy-Item target/release/llmblend.exe app/
foreach($name in "Core","Gui","Widgets"){Copy-Item "$env:QT_ROOT_DIR/bin/Qt6$name.dll" app/}
Copy-Item "$env:QT_ROOT_DIR/plugins/platforms/qwindows.dll" app/platforms/
Invoke-BuildStep python @("release/bundle.py")

