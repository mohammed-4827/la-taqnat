param([ValidateSet('x86','x64')][string]$Architecture='x64',[string]$Toolchain="$env:LOCALAPPDATA/Programs/llvm-mingw-20261117-ucrt-x86_64",[switch]$DelayedArt,[switch]$LanguageStress)
$ErrorActionPreference='Stop'
$work=(New-Item -Type Directory -Path (Join-Path $env:TEMP ('LaTaqnat-ui-'+[guid]::NewGuid().ToString('N')))).FullName
Write-Host $work
$target=if($Architecture -eq 'x86'){'i686'}else{'x86_64'}
$bin=Join-Path $Toolchain 'bin'
Push-Location (Join-Path $PSScriptRoot '..')
try{
    Copy-Item -LiteralPath 'azkar.ini','fonts','artwork' -Destination $work -Recurse
    Copy-Item -LiteralPath (Join-Path 'vendor/ots' $Architecture) -Destination (Join-Path $work 'tools') -Recurse
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'import-fixtures') -Destination (Join-Path $work 'fixtures') -Recurse
    $py=Join-Path $env:USERPROFILE '.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
    & $py (Join-Path $PSScriptRoot 'make-art-fixtures.py') "$work/fixtures"
    if($LASTEXITCODE){throw 'Fixture generation failed'}
    $obj=Join-Path $work 'resources.o'
    & (Join-Path $bin "$target-w64-mingw32-windres.exe") -c 65001 -i app.rc -o $obj
    if($LASTEXITCODE){throw 'Resource compile failed'}
    $layout=Join-Path $work "layout.o"
    & (Join-Path $bin "$target-w64-mingw32-clang++.exe") -Os -fno-exceptions -fno-rtti -DLAT_FONT_AUDIT -std=c++17 -c text-layout.cpp -o $layout
    if($LASTEXITCODE){throw "Layout build failed"}
    $exe=Join-Path $work 'dialog-check.exe'
    & (Join-Path $bin "$target-w64-mingw32-clang.exe") -std=c11 -Os -municode -DUNICODE -D_UNICODE -static qa/dialog-check.c $obj $layout -lc++ '-Wl,--stack,8388608' -lwindowscodecs -lwtsapi32 -ldwrite -lole32 -luser32 -lgdi32 -lshell32 -lcomctl32 -lcomdlg32 -lshcore -lmsimg32 -ldwmapi -ladvapi32 -lbcrypt -o $exe
    if($LASTEXITCODE){throw 'Compile failed'}
    $arguments=@('"'+$work+'"')
    if($DelayedArt){$arguments+='delayed-art'}
    if($LanguageStress){$arguments+='language-stress'}
    $p=Start-Process -WindowStyle Hidden -FilePath $exe -ArgumentList $arguments -PassThru -RedirectStandardOutput (Join-Path $work 'stdout.txt') -RedirectStandardError (Join-Path $work 'stderr.txt')
    if(!$p.WaitForExit(100000)){$p.Kill();throw "Test timed out. See $work"}
    Get-Content (Join-Path $work 'stdout.txt'),(Join-Path $work 'stderr.txt')
    if($p.ExitCode){throw "Test failed $($p.ExitCode)"}
} finally { Pop-Location }

