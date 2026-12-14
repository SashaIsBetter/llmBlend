# Publish the current committed source tree to a NEW private repository.
$ErrorActionPreference="Stop"
Set-Location "$PSScriptRoot/.."
$cli=Join-Path $PWD "build/github-cli/bin/gh.exe"
if(!(Test-Path $cli)){$cli=(Get-Command gh).Source}
if((git remote) -contains "origin"){throw "This repository already has an origin. Review it before pushing."}
if((git branch --show-current) -ne 'main'){throw "Expected the main branch"}
$excluded=git ls-files app build data deps integrations stage target dist
if($excluded){throw "Private or generated files tracked. Review the index first."}
& $cli auth status --hostname github.com
if($LASTEXITCODE){
    & $cli auth login --hostname github.com --web --git-protocol https --skip-ssh-key --scopes workflow
    if($LASTEXITCODE){throw "GitHub authorization is required."}
}
$owner=& $cli api user --jq .login
if($LASTEXITCODE -or !$owner){throw "Cannot identify the authenticated GitHub owner."}
& $cli repo create "$owner/llmBlend" --private --source . --remote origin --description "Local MCP-first 3D studio for precise modeling, simulation and rendering"
if($LASTEXITCODE){throw "No new repository created. Existing repositories are never overwritten."}
$helper="!'"+($cli.Replace('\','/'))+"' auth git-credential"
git -c credential.helper= -c "credential.helper=$helper" push --set-upstream origin main
if($LASTEXITCODE){throw "Push failed. A private repository was created. Inspect git remote -v."}
& $cli repo view "$owner/llmBlend" --json url,visibility,defaultBranchRef

