param([switch]$Python)
$ErrorActionPreference="Stop"
Set-Location $PSScriptRoot
New-Item -ItemType Directory -Force deps,app,app/platforms,data | Out-Null
function Install-SourceArchive($org,$repo,$tag,$sha) {
    $zip="deps/$repo.zip"
    if(!(Test-Path $zip)){Invoke-WebRequest "https://codeload.github.com/$org/$repo/zip/refs/tags/$tag" -OutFile $zip}
    if((Get-FileHash $zip).Hash -ne $sha){throw "Unexpected checksum on $repo"}
    tar.exe -xf $zip -C deps
    if($LASTEXITCODE){throw "Extracting $repo failed"}
}
Install-SourceArchive jrouwe JoltPhysics v5.3.0 EE47DBD3DE026829BC9734EEED960118C3D0A1A61B16E172009731A407D1466A
Install-SourceArchive elalish manifold v3.2.1 46F1D045431216AB4FA5A118B9D878DA1671F7E5E58222BBA5B61F7BDDAC73D5
Install-SourceArchive KhronosGroup Vulkan-Headers v1.3.296 45A8C99F867A686B85BBB6FA460DAD41840ECFA1CA111A29F044387F47308DCE
Install-SourceArchive KhronosGroup glslang 15.1.0 C4CC5083DD198640F3AD9D2014AC9B31433495A57CD3FB2420CD4E8EA8EB4B2B
if($Python){
    uv pip install --python 3.11 --target integrations usd-core==26.11 materialx==1.39.6 opencolorio==2.6.0
    if($LASTEXITCODE){throw "Interchange packages failed"}
}
cargo fetch --locked
if($LASTEXITCODE){throw "Cargo dependencies failed"}
.\build.cmd
if($LASTEXITCODE){throw "Build failed"}
