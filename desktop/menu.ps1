$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot 'backend')
$cli = 'dist/cli/main.js'
while ($true) {
    Write-Host @"

  HOMEGUARD   /   开发终端
  进入后按 T 切换主题，5-8 直选，空格冻结对比

  1   体验传感器模拟
  2   体验 RTT 性能模拟
  3   连接 ST-LINK 并录制性能   (Debug)
  4   连接二进制串口并录制     (Release)
  5   查看本机上位机后端或 ESP32
  6   回放最近一次录制
  7   汇总最近一次录制
  8   打开记录文件夹
  Q   退出

"@ -ForegroundColor Cyan
    switch (Read-Host '选择') {
        '1' { node $cli demo --record }
        '2' { node $cli demo-rtt --record }
        '3' { try { & (Join-Path $PSScriptRoot '../tools/rtt/start.ps1') -Tui } catch { Write-Warning $_ } }
        '4' {
            node $cli devices
            $port = Read-Host '端口，如 COM5'
            if ($port -match '^COM[0-9]+$') { node $cli serial $port --record }
        }
        '5' {
            $address = Read-Host '网关 IP 或主机:端口，回车使用本机 8787'
            if (!$address) { $address = '127.0.0.1:8787' }
            if ($address -notmatch '^http://') { $address = "http://$address" }
            node $cli http $address
        }
        '6' { node $cli replay last }
        '7' { node $cli analyze last }
        '8' { if (Test-Path sessions) { Invoke-Item -LiteralPath sessions } else { Write-Host '暂无记录' } }
        'q' { return }
    }
}
