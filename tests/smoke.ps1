# Usage: .\tests\smoke.ps1 -GameFolder 'D:\Games\Game_files'
param(
    [Parameter(Mandatory)][string]$GameFolder,
    [string]$BuildFolder = (Join-Path $PSScriptRoot '..\dist'),
    [string]$TestParent = [IO.Path]::GetTempPath()
)
$ErrorActionPreference = 'Stop'
$patcher = (Resolve-Path -LiteralPath (Join-Path $BuildFolder 'ApplyCrocFix.exe')).Path
$source = (Resolve-Path -LiteralPath $GameFolder).Path
$root = Join-Path $TestParent ('CrocTest-' + [Guid]::NewGuid().ToString('N'))
$target = Join-Path $root 'Copy with spaces'
$expected = '8CE3E274C13EF726CC25E57A507BC24557B810FAE96C305EFFBC72E3B60AAB3A'

function Invoke-CrocCopyTest([string]$From, [string]$To, [int]$Code) {
    $arguments = @('--copy', ('"' + $From + '"'), ('"' + $To + '"'))
    $process = Start-Process -FilePath $patcher -ArgumentList $arguments -Wait -PassThru
    if ($process.ExitCode -ne $Code) { throw "Expected exit $Code. Received $($process.ExitCode)." }
}

New-Item -ItemType Directory -Path $root | Out-Null
Write-Host "Test copies will be left in $root"
$original = (Get-FileHash -LiteralPath (Join-Path $source 'croc.exe')).Hash
Invoke-CrocCopyTest $source $target 0
if ((Get-FileHash -LiteralPath (Join-Path $target 'CrocPlay.exe')).Hash -ne $expected) {
    throw 'The patched executable hash differs from the tested build.'
}
if ((Get-FileHash -LiteralPath (Join-Path $target 'CrocFix.dll')).Hash -ne
    (Get-FileHash -LiteralPath (Join-Path $BuildFolder 'CrocFix.dll')).Hash) {
    throw 'Incorrect compatibility library.'
}
Invoke-CrocCopyTest $source $target 2
$bad = Join-Path $root 'Unsupported'
New-Item -ItemType Directory -Path $bad | Out-Null
[IO.File]::WriteAllBytes((Join-Path $bad 'croc.exe'), (New-Object byte[] 1663488))
Invoke-CrocCopyTest $bad (Join-Path $root 'Rejected') 2
if (Test-Path -LiteralPath (Join-Path $root 'Rejected')) { throw 'Unsupported input created a new copy.' }
if ((Get-FileHash -LiteralPath (Join-Path $source 'croc.exe')).Hash -ne $original) {
    throw 'Input changed.'
}
Write-Host 'Copy, hash, existing destination and unsupported build checks passed.'
