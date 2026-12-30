param(
    [string]$CompilerPath = (Join-Path $env:ProgramFiles 'Windhawk\Compiler\bin\clang++.exe')
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

if (-not (Test-Path -LiteralPath $CompilerPath)) {
    throw "Windhawk Clang derleyicisi bulunamadı. -CompilerPath ile clang++.exe yolunu belirtin."
}

$flags = @(
    '-target','x86_64-w64-mingw32','-std=c++23','-O2','-DUNICODE','-D_UNICODE',
    '-DWINVER=0x0A00','-D_WIN32_WINNT=0x0A00','-D_WIN32_IE=0x0A00',
    '-DNTDDI_VERSION=0x0A000008','-D__USE_MINGW_ANSI_STDIO=0',
    '-Wno-pragma-pack','-Wno-pragma-system-header-outside-header',
    '-include','native-port/standalone_api.h','-municode','-mwindows',
    'native-port/dynamic-island.cpp','native-port/standalone_main.cpp',
    'native-port/DinamikAda.res','-o','native-port/DinamikAda.exe',
    '-lole32','-loleaut32','-lshcore','-ld2d1','-ldwrite','-ldwmapi','-lgdi32',
    '-luser32','-lshell32','-lruntimeobject','-lwindowscodecs','-lsetupapi',
    '-lwinhttp','-lpdh','-lwinmm','-liphlpapi','-lws2_32','-lcomctl32',
    '-luxtheme','-luuid','-lpropsys','-lavrt','-lbthprops','-lwindowsapp','-ladvapi32'
)

& $CompilerPath @flags
if ($LASTEXITCODE -ne 0) {
    throw "x64 derlemesi başarısız oldu (kod: $LASTEXITCODE)."
}

Get-Item 'native-port/DinamikAda.exe' | Select-Object FullName, Length, LastWriteTime
