param(
    [switch]$Configure,
    [string]$Port
)

$ErrorActionPreference = 'Stop'
if (-not $env:IDF_PATH -or -not (Test-Path -LiteralPath "$env:IDF_PATH/tools/idf.py")) {
    throw '请在已加载 ESP-IDF 6.1 的 PowerShell 中运行。'
}

$projectBytes = [System.Text.Encoding]::UTF8.GetBytes($PSScriptRoot)
$projectHash = [System.Security.Cryptography.SHA256]::Create()
try {
    $key = ([BitConverter]::ToString($projectHash.ComputeHash($projectBytes))).Replace('-', '').Substring(0, 12)
} finally {
    $projectHash.Dispose()
}
$stage = Join-Path $env:TEMP "HomeGuardOta-$key"
New-Item -ItemType Directory -Force -Path "$stage/esp32/main","$stage/common" | Out-Null
Copy-Item -LiteralPath "$PSScriptRoot/common/ota.h" -Destination "$stage/common"
Copy-Item -LiteralPath "$PSScriptRoot/esp32/CMakeLists.txt","$PSScriptRoot/esp32/sdkconfig.defaults","$PSScriptRoot/esp32/partitions.csv" -Destination "$stage/esp32"
Copy-Item -LiteralPath "$PSScriptRoot/esp32/main/CMakeLists.txt","$PSScriptRoot/esp32/main/Kconfig.projbuild","$PSScriptRoot/esp32/main/main.c","$PSScriptRoot/esp32/main/bridge.c","$PSScriptRoot/esp32/main/bridge.h" -Destination "$stage/esp32/main"
$idf = Join-Path $env:IDF_PATH 'tools/idf.py'
Push-Location -LiteralPath "$stage/esp32"
try {
    if ($Configure) {
        python $idf menuconfig
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    if ($Port) {
        python $idf -p $Port flash monitor
    } else {
        python $idf build
    }
    exit $LASTEXITCODE
} finally {
    Pop-Location
}
