param([string]$Out = "$PSScriptRoot\DesktopSnow.exe", [switch]$Test)
# 需要 PATH 里有 MinGW-w64 的 g++。加 -Test 会先不开窗口把每种天气玩一遍，有一项不对就不出正式版
$ErrorActionPreference = 'Stop'
if (!(Get-Command g++ -ErrorAction SilentlyContinue)) { throw '找不到 g++，请先安装 MinGW-w64 并加入 PATH' }
$work = "$env:TEMP\desktop-snow-build"
New-Item -ItemType Directory -Force "$work\shots" | Out-Null
$flags = '-std=c++17', '-O2', '-fno-math-errno', '-DUNICODE', '-D_UNICODE', '-Wall', '-Wno-misleading-indentation', '-Wno-unused-function', "-I$PSScriptRoot"
if ($Test) {
    Set-Content "$work\test.cpp" '#include "src/test.h"' -Encoding ascii
    & g++ @flags -Wno-unused-variable -DTOOLS "$work\test.cpp" -o "$work\test.exe" -static
    if ($LASTEXITCODE) { throw '测试编译失败' }
    & "$work\test.exe" "$work\shots" | Select-String 'FAIL|passed' | ForEach-Object { $_.Line }
    if ($LASTEXITCODE) { throw "测试没通过，截图在 $work\shots" }
}
Push-Location $PSScriptRoot
try { & windres -c 65001 snow.rc -O coff -o "$work\snow.res" } finally { Pop-Location }
if ($LASTEXITCODE) { throw '图标和版本信息编译失败' }
& g++ @flags -municode -mwindows -s -static "$PSScriptRoot\snow.cpp" "$work\snow.res" -o "$work\DesktopSnow.exe" -ld3d11 -ldxgi -luuid -lole32 -loleaut32 -lgdi32
if ($LASTEXITCODE) { throw '编译失败' }
Copy-Item "$work\DesktopSnow.exe" $Out -Force
Get-Item $Out | Select-Object FullName, Length
