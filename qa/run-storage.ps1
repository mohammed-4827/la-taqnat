param([ValidateSet('x86','x64')][string]$Architecture='x64',[string]$Toolchain = "$env:LOCALAPPDATA/Programs/llvm-mingw-20261117-ucrt-x86_64",
    [ValidateSet('export','restore','restore-images')][string]$Exchange,[string]$BackupPath,[switch]$RegistryAudit)
$ErrorActionPreference = 'Stop'
$src = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$target=if($Architecture -eq 'x86'){'i686'}else{'x86_64'}
$cc = Join-Path $Toolchain "bin/$target-w64-mingw32-clang.exe"
$tmp = [IO.Path]::Combine([IO.Path]::GetTempPath(), ('lat-storage-build-' + [guid]::NewGuid().ToString('N')))
[void][IO.Directory]::CreateDirectory($tmp)
$header = Join-Path $tmp 'storage-domain.h'
$exe = Join-Path $tmp 'storage-test.exe'
try {
    $main = [IO.File]::ReadAllText((Join-Path $src 'main.c'))
    $marker = '#include "storage.inc"'
    $offset = $main.IndexOf($marker, [StringComparison]::Ordinal)
    if ($offset -lt 0) { throw 'Production storage include was not found' }
    $domain = $main.Substring(0,$offset+$marker.Length)
    if ($RegistryAudit) {
        if ($Exchange) { throw 'Choose either registry audit or backup exchange.' }
        $domain = $domain.Replace($marker, '#include "registry-audit.inc"')
    }
    [IO.File]::WriteAllText($header, $domain, [Text.UTF8Encoding]::new($false))
    $layout=Join-Path $tmp 'layout.o'
    & (Join-Path $Toolchain "bin/$target-w64-mingw32-clang++.exe") -Os -std=c++17 -fno-exceptions -fno-rtti -c (Join-Path $src 'text-layout.cpp') -o $layout
    if($LASTEXITCODE){throw 'Layout build failed'}
    & $cc -static -std=c11 -O1 -DUNICODE -D_UNICODE -municode "-I$src" "-I$tmp" "-I$PSScriptRoot" (Join-Path $PSScriptRoot 'storage-test.c') $layout '-Wl,--stack,8388608' -lc++ -ldwrite -lole32 -lwindowscodecs -lgdi32 -o $exe -luser32 -ladvapi32
    if ($LASTEXITCODE) { throw "Storage test compile exited $LASTEXITCODE" }
    if ($Exchange) { & $exe $Exchange $BackupPath } else { & $exe }
    if ($LASTEXITCODE) { throw "Storage test exited $LASTEXITCODE" }
} finally {
    if (Test-Path -LiteralPath $exe) { Remove-Item -LiteralPath $exe }
    if (Test-Path -LiteralPath $header) { Remove-Item -LiteralPath $header }
    if($layout -and (Test-Path -LiteralPath $layout)){Remove-Item -LiteralPath $layout}
    [IO.Directory]::Delete($tmp)
}
