param([switch]$Tui, [string]$Executable)
$ErrorActionPreference = 'Stop'
$exe = (Get-Command openocd.exe -ErrorAction SilentlyContinue).Source
if (!$exe) {
    $exe = (Get-ChildItem 'D:\Espressif\tools\openocd-esp32' -Recurse -Filter openocd.exe -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending | Select-Object -First 1).FullName
}
if (!$exe) { throw 'Add OpenOCD to PATH before starting RTT.' }
$scripts = Join-Path (Split-Path (Split-Path $exe)) 'share\openocd\scripts'
$argsList = '-c "bindto 127.0.0.1" -c "gdb port disabled" -c "tcl port disabled" -c "telnet port disabled" '
if (Test-Path $scripts) { $argsList += "-s ""$scripts"" " }
$argsList += '-f interface/stlink.cfg -f target/stm32f4x.cfg -c "adapter speed 1800" -c init -c "rtt setup 0x20000000 0x30000" -c "rtt start" -c "rtt server start 9090 0"'
$log = Join-Path $PSScriptRoot 'openocd.log'
$proc = Start-Process -FilePath $exe -WindowStyle Hidden -PassThru -ArgumentList $argsList -RedirectStandardError $log
try {
    for ($i = 0; $i -lt 100; $i++) {
        if ($proc.HasExited) { Get-Content $log -Tail 15; throw 'OpenOCD stopped. Check ST-LINK and Debug firmware.' }
        if (Select-String -Path $log -Pattern 'Listening on port 9090' -Quiet) { break }
        Start-Sleep -Milliseconds 100
    }
    if ($i -eq 100) { throw "OpenOCD timeout. See $log" }
    if ($Tui) {
        if ($Executable) {
            & $Executable rtt --record
        } else {
            node (Join-Path $PSScriptRoot '../../desktop/backend/dist/cli/main.js') rtt --record
        }
        if ($LASTEXITCODE -ne 0) { throw 'RTT capture stopped without valid data.' }
    } else {
        python (Join-Path $PSScriptRoot 'capture.py')
    }
} finally {
    if (!$proc.HasExited) { Stop-Process -InputObject $proc }
}
