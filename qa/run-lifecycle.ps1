param([string]$Candidate=(Join-Path $PSScriptRoot '../out'),[string]$Toolchain="$env:LOCALAPPDATA/Programs/llvm-mingw-20261117-ucrt-x86_64")
$ErrorActionPreference='Stop'
$dir=(New-Item -ItemType Directory -Path (Join-Path $env:TEMP ('LaTaqnat-lifecycle-'+[guid]::NewGuid().ToString('N')))).FullName
Copy-Item -LiteralPath (Join-Path $Candidate 'LaTaqnat.exe') -Destination $dir
Copy-Item -LiteralPath (Join-Path $Candidate 'fonts') -Destination $dir -Recurse
$data=[IO.File]::ReadAllText((Join-Path $PSScriptRoot '../azkar.ini')).Replace('anim=2','anim=0').Replace('interval=110','interval=86400').Replace('zikr=0|0|','zikr=1|1|')
[IO.File]::WriteAllText((Join-Path $dir 'azkar.ini'),$data,[Text.UTF8Encoding]::new($false))
$cc=Join-Path $Toolchain 'bin/x86_64-w64-mingw32-clang.exe'
$observer=Join-Path $dir 'observer.exe'
& $cc -std=c11 -municode (Join-Path $PSScriptRoot 'lifecycle.c') -luser32 -o $observer
if ($LASTEXITCODE){throw 'Observer build failed'}
& $observer (Join-Path $dir 'LaTaqnat.exe')
if ($LASTEXITCODE){throw "Observation failed in $dir"}
Write-Host "Fixture after application exit: $dir"

