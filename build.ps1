param(
    [ValidateSet('x86','x64')][string]$Architecture='x64',
    [string]$Toolchain = "$env:LOCALAPPDATA/Programs/llvm-mingw-20261117-ucrt-x86_64",
    [string]$Output = (Join-Path $PSScriptRoot "out-$Architecture")
)
$ErrorActionPreference = 'Stop'
$target = if ($Architecture -eq 'x86') { 'i686' } else { 'x86_64' }
$cc = Join-Path $Toolchain "bin/$target-w64-mingw32-clang.exe"
$rc = Join-Path $Toolchain "bin/$target-w64-mingw32-windres.exe"
if ((& $cc --version | Select-Object -First 1) -notmatch '23\.1\.6') { throw 'Expected LLVM-MinGW 20261117 / Clang 23.1.6' }
$outDir = (New-Item -ItemType Directory -Path $Output -Force).FullName
$object = Join-Path ([IO.Path]::GetTempPath()) ('lat-' + [guid]::NewGuid().ToString('N') + '.res.o')
$layout=$object+".layout.o"
Push-Location $PSScriptRoot
try {
    & (Join-Path $PSScriptRoot 'qa/check-language.ps1')
    & $rc -c 65001 -i app.rc -o $object
    if ($LASTEXITCODE) { throw 'Failed to compile resources' }
    & (Join-Path $Toolchain "bin/$target-w64-mingw32-clang++.exe") -Os -fno-rtti -fno-exceptions -std=c++17 -c text-layout.cpp -o $layout
    if($LASTEXITCODE){throw "Text layout compile failed"}
    & $cc -static -std=c11 -Os -s -municode -mwindows -DUNICODE -D_UNICODE -ffunction-sections -fdata-sections '-Wl,--gc-sections,--no-insert-timestamp,--delayload=comdlg32.dll,--delayload=dwmapi.dll,--delayload=dwrite.dll,--delayload=bcrypt.dll' main.c $object $layout -lc++ '-Wl,--stack,8388608' -lwindowscodecs -lwtsapi32 -ldwrite -lole32 -o (Join-Path $outDir 'LaTaqnat.exe') -lcomdlg32 -lcomctl32 -lmsimg32 -lshcore -lgdi32 -luser32 -lshell32 -ladvapi32 -lbcrypt -ldwmapi -ldelayimp
    if ($LASTEXITCODE) { throw 'Failed to compile or link the application' }
    $toolsDir=New-Item -Type Directory -Path (Join-Path $outDir "tools") -Force
    Get-ChildItem -LiteralPath "vendor/ots/$Architecture" -File | Copy-Item -Destination $toolsDir
    foreach ($dir in @('fonts','notices','artwork')) { Copy-Item -LiteralPath $dir -Destination $outDir -Recurse -Force }
    if (!(Test-Path -LiteralPath (Join-Path $outDir 'azkar.ini'))) { Copy-Item -LiteralPath 'azkar.ini' -Destination $outDir }
} finally {
    if(Test-Path -LiteralPath $layout){Remove-Item -LiteralPath $layout}
    Pop-Location
    if (Test-Path -LiteralPath $object) { Remove-Item -LiteralPath $object }
}
Get-FileHash -Algorithm SHA256 (Join-Path $outDir 'LaTaqnat.exe')
