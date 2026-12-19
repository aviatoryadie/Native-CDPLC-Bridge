param([string]$ProjectRoot=(Split-Path $PSScriptRoot -Parent),[string]$Version='',[string]$SourceGitCommit='')
$ErrorActionPreference='Stop'
$ProjectRoot=[IO.Path]::GetFullPath($ProjectRoot)
if($SourceGitCommit -and $SourceGitCommit -notmatch '^[0-9a-f]{40}$'){throw 'Invalid source commit identity'}
$central=[regex]::Match([IO.File]::ReadAllText((Join-Path $ProjectRoot 'Source\BridgeCore.h')),'Version\[\]="([0-9.]+)"').Groups[1].Value
if(!$Version){$Version=$central}
if($Version -notmatch '^\d+\.\d+\.\d+$' -or $Version -ne $central){throw 'Package version must match the central source version'}
$candidate=Join-Path $ProjectRoot "Build\Candidate-$Version"
$stage=Join-Path $ProjectRoot "Staging\$Version"
$extracted=Join-Path $ProjectRoot "Extraction-$Version"
$portableName="NativeHoppieBridge-$Version-Release-Portable.zip"
$sourceName="NativeHoppieBridge-$Version-Source.zip"
$names=@($portableName,$sourceName,'SOURCE_CHECKSUMS.csv','DELIVERY_CHECKSUMS.csv','BUILD_IDENTITY.json')
$finalPaths=@($names | ForEach-Object {Join-Path $candidate $_})+@($stage,$extracted)
# Preflight before ANY mutation: sealed or incomplete outputs are preserved.
foreach($path in $finalPaths){if(Test-Path -LiteralPath $path){throw "Preserve existing package output: $path"}}
$binary=Join-Path $candidate 'NativeHoppieBridge.xpl'
if(!(Test-Path -LiteralPath $binary -PathType Leaf)){throw 'Build the versioned Release candidate first'}
foreach($required in @('README.txt','Verify-Package.ps1','ThirdParty\imgui\LICENSE.txt')){if(!(Test-Path -LiteralPath (Join-Path $ProjectRoot $required) -PathType Leaf)){throw "Missing required package input: $required"}}
$inputs=@()
foreach($dir in @('Source','Tests','ThirdParty','Requirements','BuildHistory')){$inputs+=Get-ChildItem -LiteralPath (Join-Path $ProjectRoot $dir) -Recurse -File | Where-Object {$_.Extension -notin '.obj','.pdb','.ilk','.exe','.dll','.xpl','.zip'}}
$inputs+=Get-ChildItem -LiteralPath (Join-Path $ProjectRoot 'Build') -File | Where-Object {$_.Extension -in '.cmd','.ps1'}
$inputs+=Get-Item -LiteralPath (Join-Path $ProjectRoot 'README.txt'),(Join-Path $ProjectRoot 'Verify-Package.ps1'),(Join-Path $ProjectRoot '.gitignore')
# Privacy guard: ship only git-tracked source and refuse private runtime data or personal strings.
$git=(Get-Command git -ErrorAction SilentlyContinue | Select-Object -First 1).Source
if(!$git){$vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe';if(Test-Path -LiteralPath $vswhere){$vsGit=& $vswhere -latest -prerelease -products * -find 'Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd\git.exe' | Select-Object -First 1;if($vsGit -and (Test-Path -LiteralPath $vsGit)){$git=$vsGit}}}
if(!$git){throw 'Privacy guard: git is required to restrict the source package to tracked files'}
$tracked=@{};foreach($line in (& $git -C $ProjectRoot ls-files)){$tracked[$line]=$true};if($LASTEXITCODE -ne 0){throw 'Privacy guard: git ls-files failed'}
$privateName='(?i)(^|/)(BridgeData|PrivateStore|Evidence|Staging|Reports|Extraction-[^/]*)(/|$)|\.(log|env|key|pem|pfx)$|(^|/)\.env'
$personal=@('(?i)[A-Z]:[\\/]+Users[\\/]','(?i)(^|[\s"''(])/Users/','(?i)[A-Z0-9._%+-]+@[A-Z0-9.-]+\.[A-Z]{2,}')
if($env:USERNAME -and $env:USERNAME.Length -ge 3){$personal+=('(?i)'+[regex]::Escape($env:USERNAME))}
foreach($file in $inputs){
 $rel=$file.FullName.Substring($ProjectRoot.Length+1).Replace('\','/')
 if(-not $tracked.ContainsKey($rel)){throw "Privacy guard: untracked file refused: $rel"}
 if($rel -match $privateName){throw "Privacy guard: private runtime path refused: $rel"}
 if($rel -like 'ThirdParty/*'){continue}
 $text=[IO.File]::ReadAllText($file.FullName)
 if($text.IndexOf($ProjectRoot,[StringComparison]::OrdinalIgnoreCase) -ge 0){throw "Privacy guard: local project path found in $rel"}
 if($rel -notlike 'Build/*' -and $text -match '(?i)(^|[^A-Za-z0-9])[A-Z]:[\\/][A-Za-z0-9]'){throw "Privacy guard: local drive path found in $rel"}
 foreach($pattern in $personal){if($text -match $pattern){throw "Privacy guard: personal data pattern found in $rel"}}
}
$latin=[Text.Encoding]::GetEncoding(28591);$binaryText=$latin.GetString([IO.File]::ReadAllBytes($binary))
$needles=@($ProjectRoot,(Split-Path $ProjectRoot -Leaf))+$(if($env:USERNAME -and $env:USERNAME.Length -ge 3){@($env:USERNAME)}else{@()})
foreach($needle in $needles){foreach($encoding in @([Text.Encoding]::ASCII,[Text.Encoding]::Unicode)){
 $probe=$latin.GetString($encoding.GetBytes($needle))
 if($binaryText.IndexOf($probe,[StringComparison]::OrdinalIgnoreCase) -ge 0){throw 'Privacy guard: binary embeds a local path or user name (rebuild with /PDBALTPATH)'}
}}
$work=Join-Path $candidate ('.package-work-'+[guid]::NewGuid().ToString('N'))
# Portable layout: one self-contained plugin folder, dropped into <X-Plane>\Resources\plugins.
$payload=Join-Path $work 'NativeHoppieBridge'
New-Item -ItemType Directory -Path (Join-Path $payload 'win_x64'),(Join-Path $payload 'Licenses') -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $ProjectRoot 'README.txt'),(Join-Path $ProjectRoot 'Verify-Package.ps1') -Destination $payload
Copy-Item -LiteralPath $binary -Destination (Join-Path $payload 'win_x64\NativeHoppieBridge.xpl')
Copy-Item -LiteralPath (Join-Path $ProjectRoot 'ThirdParty\imgui\LICENSE.txt') -Destination (Join-Path $payload 'Licenses\Dear-ImGui-MIT.txt')
$manifest=Join-Path $work 'SOURCE_CHECKSUMS.csv'
$inputs | Sort-Object FullName | ForEach-Object {[pscustomobject]@{Path=$_.FullName.Substring($ProjectRoot.Length+1).Replace('\','/');SHA256=(Get-FileHash -LiteralPath $_.FullName).Hash}} | Export-Csv -LiteralPath $manifest -NoTypeInformation
$binaryHash=(Get-FileHash -LiteralPath $binary).Hash
$identity=Join-Path $work 'BUILD_IDENTITY.json'
[ordered]@{Version=$Version;Configuration='Release x64 static runtime (/O2, PDB kept out of package)';BuildId=($Version+'-Release-'+[DateTime]::UtcNow.ToString('yyyyMMdd'));SHA256=$binaryHash;SourceManifestSHA256=(Get-FileHash -LiteralPath $manifest).Hash;SourceGitCommit=$(if($SourceGitCommit){$SourceGitCommit}else{$null});SourceBackup=$(if($SourceGitCommit){'Matching source commit verified on GitHub; source snapshot ZIP alongside candidate'}else{'Matching source snapshot ZIP alongside candidate; not pushed'});Validation='Offline regression and native-module checks; see matching BuildHistory report';LiveRequestsDuringDevelopment=0;Installed=$false;SayIntentionsLiveValidated=$false} | ConvertTo-Json | Set-Content -LiteralPath $identity
Copy-Item -LiteralPath $identity,$manifest -Destination $payload
$rows=@(Get-ChildItem -LiteralPath $payload -Recurse -File | Sort-Object FullName | ForEach-Object {[pscustomobject]@{Path=$_.FullName.Substring($payload.Length+1).Replace('\','/');SHA256=(Get-FileHash -LiteralPath $_.FullName).Hash}})
$rows | Export-Csv -LiteralPath (Join-Path $payload 'CHECKSUMS.csv') -NoTypeInformation
Add-Type -AssemblyName System.IO.Compression.FileSystem
$portable=Join-Path $work $portableName
[IO.Compression.ZipFile]::CreateFromDirectory($payload,$portable,[IO.Compression.CompressionLevel]::Optimal,$true)
$source=Join-Path $work $sourceName
$archive=[IO.Compression.ZipFile]::Open($source,[IO.Compression.ZipArchiveMode]::Create)
try{foreach($file in $inputs){[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive,$file.FullName,$file.FullName.Substring($ProjectRoot.Length+1).Replace('\','/')) | Out-Null};[IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive,$manifest,'SOURCE_CHECKSUMS.csv') | Out-Null}finally{$archive.Dispose()}
$verify=Join-Path $work 'VerifiedPortable';[IO.Compression.ZipFile]::ExtractToDirectory($portable,$verify)
$topLevel=@(Get-ChildItem -LiteralPath $verify -Force);if($topLevel.Count -ne 1 -or $topLevel[0].Name -ne 'NativeHoppieBridge' -or !$topLevel[0].PSIsContainer){throw 'Portable package must contain only the NativeHoppieBridge plugin folder'}
& (Join-Path $verify 'NativeHoppieBridge\Verify-Package.ps1')
if((Get-FileHash -LiteralPath (Join-Path $verify 'NativeHoppieBridge\win_x64\NativeHoppieBridge.xpl')).Hash -ne $binaryHash){throw 'Extracted binary mismatch'}
$sourceVerify=Join-Path $work 'VerifiedSource';[IO.Compression.ZipFile]::ExtractToDirectory($source,$sourceVerify)
foreach($row in (Import-Csv -LiteralPath (Join-Path $sourceVerify 'SOURCE_CHECKSUMS.csv'))){if((Get-FileHash -LiteralPath (Join-Path $sourceVerify $row.Path)).Hash -ne $row.SHA256){throw "Source snapshot mismatch: $($row.Path)"}}
$delivery=Join-Path $work 'DELIVERY_CHECKSUMS.csv'
Get-FileHash -LiteralPath $portable,$source | ForEach-Object {[pscustomobject]@{Name=[IO.Path]::GetFileName($_.Path);SHA256=$_.Hash}} | Export-Csv -LiteralPath $delivery -NoTypeInformation
# Verify the live source did not change during snapshotting.
foreach($row in (Import-Csv -LiteralPath $manifest)){if((Get-FileHash -LiteralPath (Join-Path $ProjectRoot $row.Path)).Hash -ne $row.SHA256){throw "Source changed during packaging: $($row.Path)"}}
foreach($path in $finalPaths){if(Test-Path -LiteralPath $path){throw "Output appeared during packaging; preserve it: $path"}}
foreach($pair in @(@($portable,$portableName),@($source,$sourceName),@($manifest,'SOURCE_CHECKSUMS.csv'),@($delivery,'DELIVERY_CHECKSUMS.csv'),@($identity,'BUILD_IDENTITY.json'))){[IO.File]::Move($pair[0],(Join-Path $candidate $pair[1]))}
if(!(Test-Path -LiteralPath (Split-Path $stage -Parent))){New-Item -ItemType Directory -Path (Split-Path $stage -Parent) | Out-Null}
[IO.Directory]::Move($payload,$stage)
[IO.Directory]::Move($verify,$extracted)
"PACKAGE_VERIFIED_VERSION=$Version SOURCE_FILES=$($inputs.Count) BINARY_SHA256=$binaryHash"
Get-Content -LiteralPath (Join-Path $candidate 'DELIVERY_CHECKSUMS.csv')
