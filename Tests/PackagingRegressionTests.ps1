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
if(!$git){$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe';if(Test-Path -LiteralPath $vswhere){$vsGit=& $vswhere -latest -prerelease -products * -find 'Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd\git.exe' | Select-Object -First 1;if($vsGit -and (Test-Path -LiteralPath $vsGit)){$git=$vsGit}}}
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
# Portable layout: the ZIP holds exactly one NativeHoppieBridge plugin folder, nothing loose for the X-Plane root.
$root=Join-Path $FixtureRoot 'layout'
foreach($dir in @('Source','Tests','ThirdParty\imgui','Requirements','BuildHistory','Build\Candidate-0.2.4')){New-Item -ItemType Directory -Path (Join-Path $root $dir) -Force | Out-Null}
'inline constexpr char Version[]="0.2.4";' | Set-Content -LiteralPath (Join-Path $root 'Source\BridgeCore.h')
foreach($f in @('README.txt','ThirdParty\imgui\LICENSE.txt','Tests\T.cpp','Requirements\R.txt','BuildHistory\H.txt','Build\B.cmd','.gitignore')){'SYNTHETIC' | Set-Content -LiteralPath (Join-Path $root $f)}
Copy-Item -LiteralPath (Join-Path $project 'Verify-Package.ps1') -Destination $root
'SYNTHETIC_BINARY' | Set-Content -LiteralPath (Join-Path $root 'Build\Candidate-0.2.4\NativeHoppieBridge.xpl')
& $git -C $root init -q;& $git -C $root add -A
& $packager -ProjectRoot $root -Version '0.2.4' | Out-Null
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip=[IO.Compression.ZipFile]::OpenRead((Join-Path $root 'Build\Candidate-0.2.4\NativeHoppieBridge-0.2.4-Release-Portable.zip'))
try{$entries=@($zip.Entries | ForEach-Object {$_.FullName.Replace('\','/')})}finally{$zip.Dispose()}
if(@($entries | Where-Object {$_ -notlike 'NativeHoppieBridge/*'}).Count -ne 0){throw 'Portable layout regression: files outside the plugin folder'}
foreach($required in @('NativeHoppieBridge/win_x64/NativeHoppieBridge.xpl','NativeHoppieBridge/README.txt','NativeHoppieBridge/Verify-Package.ps1','NativeHoppieBridge/CHECKSUMS.csv','NativeHoppieBridge/Licenses/Dear-ImGui-MIT.txt')){if($entries -notcontains $required){throw "Portable layout regression: missing $required"}}
if(@($entries | Where-Object {$_ -match '(?i)BridgeData|\.pdb$|\.dll$'}).Count -ne 0){throw 'Portable layout regression: private data or debug/test files packaged'}
++$checks
"PACKAGING_REGRESSIONS=$checks PASS; ALL_EXISTING_OUTPUTS_REFUSED_BEFORE_WRITES; PRIVATE_DATA_REFUSED; SINGLE_PLUGIN_FOLDER_LAYOUT; LIVE_REQUESTS=0"
