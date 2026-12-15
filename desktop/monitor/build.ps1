$ErrorActionPreference = 'Stop'
$compiler = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
$dist = Join-Path $PSScriptRoot '..\dist'
[void][IO.Directory]::CreateDirectory($dist)
$exe = Join-Path $dist 'HomeGuardMonitor.exe'
& $compiler /nologo /codepage:65001 /target:winexe /optimize+ "/out:$exe" "$PSScriptRoot\Monitor.cs"
if ($LASTEXITCODE) { throw 'Monitor build failed' }
Write-Output $exe
