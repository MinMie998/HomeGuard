[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string] $SdkPath
)

$ErrorActionPreference = 'Stop'
$sdk = (Resolve-Path -LiteralPath $SdkPath).Path
$components = @(
    'Libraries/CMSIS/Include'
    'Libraries/CMSIS/Device'
    'Libraries/STM32F4xx_StdPeriph_Driver'
    'Utilities/Common'
    'Utilities/STM32F429I-Discovery'
)
foreach ($component in $components) {
    $source = Join-Path $sdk $component
    if (!(Test-Path -LiteralPath $source -PathType Container)) {
        throw "固件包缺少 $component。请指定 STM32F429I-Discovery_FW_V1.0.1 根目录。"
    }
}
foreach ($component in $components) {
    $source = Join-Path $sdk $component
    $target = Join-Path $PSScriptRoot $component
    New-Item -ItemType Directory -Path $target -Force | Out-Null
    robocopy $source $target /E /XJ /R:1 /W:1 /NFL /NDL /NJH /NJS /NP
    if ($LASTEXITCODE -ge 8) {
        throw "导入 $component 失败（robocopy $LASTEXITCODE）。"
    }
}
$cmsisLicense = Join-Path $sdk 'Libraries/CMSIS/CMSIS END USER LICENCE AGREEMENT.pdf'
if (Test-Path -LiteralPath $cmsisLicense -PathType Leaf) {
    Copy-Item -LiteralPath $cmsisLicense -Destination (Join-Path $PSScriptRoot 'Libraries/CMSIS')
}
$global:LASTEXITCODE = 0
Write-Output "STM32 固件包依赖已导入 $PSScriptRoot。"
