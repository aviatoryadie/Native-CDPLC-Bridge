param([Parameter(Mandatory=$true)][string]$FixtureRoot)
$ErrorActionPreference='Stop'
$project=Split-Path $PSScriptRoot -Parent
$packager=Join-Path $project 'Build\PackageCandidate.ps1'
$checks=0
function Snapshot($root){return ((Get-ChildItem -LiteralPath $root -Recurse -File | Sort-Object FullName | ForEach-Object {$_.FullName.Substring($root.Length)+':'+(Get-FileHash -LiteralPath $_.FullName).Hash}) -join "`n")}
foreach($name in @('NativeHoppieBridge-0.2.4-Release-Portable.zip','NativeHoppieBridge-0.2.4-Source.zip','SOURCE_CHECKSUMS.csv','DELIVERY_CHECKSUMS.csv','BUILD_IDENTITY.json','STAGE','EXTRACT')){
 $root=Join-Path $FixtureRoot ('guard-'+$checks)
 New-Item -ItemType Directory -Path (Join-Path $root 'Source'),(Join-Path $root 'Build\Candidate-0.2.4') -Force | Out-Null
 'inline constexpr char Version[]="0.2.4";' | Set-Content -LiteralPath (Join-Path $root 'Source\BridgeCore.h')
 'SYNTHETIC_BINARY' | Set-Content -LiteralPath (Join-Path $root 'Build\Candidate-0.2.4\NativeHoppieBridge.xpl')
 if($name -eq 'STAGE'){$guard=Join-Path $root 'Staging\0.2.4';New-Item -ItemType Directory -Path $guard -Force | Out-Null;'KEEP' | Set-Content -LiteralPath (Join-Path $guard 'sentinel.txt')}
 elseif($name -eq 'EXTRACT'){$guard=Join-Path $root 'Extraction-0.2.4';New-Item -ItemType Directory -Path $guard -Force | Out-Null;'KEEP' | Set-Content -LiteralPath (Join-Path $guard 'sentinel.txt')}
 else{'KEEP_ORIGINAL' | Set-Content -LiteralPath (Join-Path $root ('Build\Candidate-0.2.4\'+$name))}
 $before=Snapshot $root;$rejected=$false
 try{& $packager -ProjectRoot $root -Version '0.2.4' | Out-Null}catch{if($_.Exception.Message -notlike 'Preserve existing package output:*'){throw};$rejected=$true}
 if(!$rejected -or (Snapshot $root) -ne $before){throw "Preflight mutation detected: $name"}
 ++$checks
}
# Privacy guard: untracked files, personal strings and binaries embedding local paths are refused before any write.
$git=(Get-Command git -ErrorAction SilentlyContinue | Select-Object -First 1).Source
if(!$git){$vsGit=Join-Path ${env:ProgramFiles} 'Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd\git.exe';if(Test-Path -LiteralPath $vsGit){$git=$vsGit}}
if(!$git){throw 'git required for privacy guard regressions'}
foreach($case in @('UNTRACKED','PERSONAL','BINARY')){
 $root=Join-Path $FixtureRoot ('privacy-'+$case)
 foreach($dir in @('Source','Tests','ThirdParty\imgui','Requirements','BuildHistory','Build\Candidate-0.2.4')){New-Item -ItemType Directory -Path (Join-Path $root $dir) -Force | Out-Null}
 'inline constexpr char Version[]="0.2.4";' | Set-Content -LiteralPath (Join-Path $root 'Source\BridgeCore.h')
 foreach($f in @('README.txt','Verify-Package.ps1','ThirdParty\imgui\LICENSE.txt','Tests\T.cpp','Requirements\R.txt','BuildHistory\H.txt','Build\B.cmd','.gitignore')){'SYNTHETIC' | Set-Content -LiteralPath (Join-Path $root $f)}
 $binaryText=$(if($case -eq 'BINARY'){'PDB '+$root+'\NativeHoppieBridge.pdb'}else{'SYNTHETIC_BINARY'})
 $binaryText | Set-Content -LiteralPath (Join-Path $root 'Build\Candidate-0.2.4\NativeHoppieBridge.xpl')
 & $git -C $root init -q;& $git -C $root add -A
 if($case -eq 'UNTRACKED'){'NOT_FOR_RELEASE' | Set-Content -LiteralPath (Join-Path $root 'Source\Untracked.txt')}
 if($case -eq 'PERSONAL'){('see C'+':\Users\someone\Desktop') | Set-Content -LiteralPath (Join-Path $root 'BuildHistory\H.txt');& $git -C $root add -A}
 $before=Snapshot $root;$rejected=$false
 try{& $packager -ProjectRoot $root -Version '0.2.4' | Out-Null}catch{if($_.Exception.Message -notlike 'Privacy guard:*'){throw};$rejected=$true}
 if(!$rejected -or (Snapshot $root) -ne $before){throw "Privacy guard regression: $case"}
 ++$checks
}
"PACKAGING_REGRESSIONS=$checks PASS; ALL_EXISTING_OUTPUTS_REFUSED_BEFORE_WRITES; PRIVATE_DATA_REFUSED; LIVE_REQUESTS=0"
