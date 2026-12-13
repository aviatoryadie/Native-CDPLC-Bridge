$ErrorActionPreference='Stop'
$version=[regex]::Match((Get-Content -LiteralPath (Join-Path $PSScriptRoot '..\Source\BridgeCore.h') -Raw),'Version\[\]="([0-9.]+)"').Groups[1].Value
if(-not $version){throw 'Central bridge version missing'}
Push-Location $PSScriptRoot
try{& cmd /c BuildGuiCandidate.cmd $version;if($LASTEXITCODE -ne 0){throw "Native GUI build failed ($LASTEXITCODE); preserve completed versions"}}finally{Pop-Location}
