#requires -Version 5.1
<#
.SYNOPSIS
    构建汉化安装器（汉化安装器.exe）

.DESCRIPTION
    将 payload/ 下的文件打包为 payload.zip，再编译 Installer.cs
    并作为嵌入资源写入 EXE。

    依赖：
      - Windows 自带的 .NET Framework 4.x 的 csc.exe
      - payload/ 目录内需有：
          xinput1_3.dll      （由 proxy/ 编译得到）
          obf_zh_dict.txt    （词库）
          obf_font.ttf       （OFL 中文字体，如霞鹜文楷）

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File installer/build.ps1
#>

$ErrorActionPreference = "Stop"

$root      = Split-Path -Parent $PSScriptRoot
$installer = $PSScriptRoot
$payload   = Join-Path $installer "payload"
$zip       = Join-Path $installer "payload.zip"
$outExe    = Join-Path $installer "汉化安装器.exe"
$csc       = Join-Path $env:WINDIR "Microsoft.NET\Framework64\v4.0.30319\csc.exe"

if (-not (Test-Path $csc)) {
    throw "找不到 csc.exe：$csc（需要 .NET Framework 4.x）"
}

$required = @("xinput1_3.dll", "obf_zh_dict.txt", "obf_font.ttf")
foreach ($f in $required) {
    if (-not (Test-Path (Join-Path $payload $f))) {
        throw "payload 缺少文件：$f"
    }
}

Write-Host "[1/3] 打包 payload.zip ..."
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path (Join-Path $payload "*") -DestinationPath $zip -CompressionLevel Optimal

Write-Host "[2/3] 编译安装器 ..."
if (Test-Path $outExe) { Remove-Item $outExe -Force }
& $csc /nologo /target:winexe /codepage:65001 `
    /out:"$outExe" `
    /resource:"$zip",payload.zip `
    /r:System.Windows.Forms.dll `
    /r:System.Drawing.dll `
    /r:System.IO.Compression.FileSystem.dll `
    (Join-Path $installer "Installer.cs")

if ($LASTEXITCODE -ne 0 -or -not (Test-Path $outExe)) {
    throw "编译失败"
}

$size = [math]::Round((Get-Item $outExe).Length / 1MB, 2)
Write-Host "[3/3] 完成：$outExe（$size MB）"
