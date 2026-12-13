param([string]$Root=$PSScriptRoot,[string]$Manifest=(Join-Path $PSScriptRoot 'CHECKSUMS.csv'))
$ErrorActionPreference='Stop'
$rows=Import-Csv -LiteralPath $Manifest
foreach($row in $rows){$path=Join-Path $Root $row.Path;if(-not(Test-Path -LiteralPath $path -PathType Leaf)){throw "Missing file: $($row.Path)"};if((Get-FileHash -LiteralPath $path).Hash -ne $row.SHA256){throw "Hash mismatch: $($row.Path)"}}
Write-Output "NATIVE_BRIDGE_PACKAGE=PASS FILES=$($rows.Count)"
