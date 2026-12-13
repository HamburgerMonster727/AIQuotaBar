param(
    [string]$Compiler = 'C:\msys64\ucrt64\bin\g++.exe',
    [string]$Windres = 'C:\msys64\ucrt64\bin\windres.exe',
    [switch]$DebugBuild
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$src = Join-Path $root 'src'
$out = Join-Path $root 'artifacts'
New-Item -ItemType Directory -Path $out -Force | Out-Null

# Ensure MSYS2 bin is on PATH for compiler DLLs
$binDir = Split-Path $Compiler -Parent
if ($env:PATH -notlike "*$binDir*") { $env:PATH = "$binDir;$env:PATH" }

Push-Location $src
try {
    Write-Host "[1/3] Compiling Win32 resources..." -ForegroundColor Cyan
    & $Windres '-I.' 'app.rc' '-O' 'coff' '-o' (Join-Path $out 'app.res')
    if ($LASTEXITCODE -ne 0) { throw 'windres failed' }

    $opts = @(
        '-std=c++17', '-DUNICODE', '-D_UNICODE', '-D_WIN32_WINNT=0x0A00',
        '-municode', '-mwindows', '-static', '-static-libgcc', '-static-libstdc++',
        '-Wall', '-Wextra', '-Wno-missing-field-initializers', '-Wno-cast-function-type',
        '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections'
    )
    if ($DebugBuild) { $opts += @('-O0', '-g') } else { $opts += @('-Os', '-s') }

    $sources = @('core.cpp', 'deepseek.cpp', 'mimo.cpp', 'minimax.cpp', 'usage_stats.cpp', 'providers.cpp', 'history_notify.cpp', 'taskbar_uia.cpp', 'drawing.cpp', 'app.cpp', 'settings_window.cpp', 'settings_general.cpp', 'settings_stats.cpp', 'settings_providers.cpp', 'main.cpp')
    $objects = @()
    Write-Host "[2/3] Compiling C++17 modules..." -ForegroundColor Cyan
    foreach ($s in $sources) {
        $obj = Join-Path $out ($s + '.o')
        Write-Host "  -> $s"
        & $Compiler @opts '-c' $s '-o' $obj
        if ($LASTEXITCODE -ne 0) { throw "Compilation failed: $s" }
        $objects += $obj
    }

    $exe = Join-Path $out 'AIQuotaBar.exe'
    Write-Host "[3/3] Linking $exe..." -ForegroundColor Cyan
    & $Compiler @opts @objects (Join-Path $out 'app.res') '-o' $exe `
        '-lgdiplus' '-lcomctl32' '-ldwmapi' '-lcomdlg32' '-lshell32' '-lshlwapi' `
        '-lole32' '-ladvapi32' '-luuid' '-lgdi32' '-luser32' '-lwinhttp' '-lcredui' '-lwtsapi32' '-liphlpapi'
    if ($LASTEXITCODE -ne 0) { throw 'Linking failed' }

    Get-Item $exe | Select-Object FullName, Length, LastWriteTime
} finally {
    Pop-Location
}
