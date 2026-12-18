param([Parameter(Mandatory)][ValidateSet('x64','x86')][string]$Architecture)
$ErrorActionPreference='Stop'
$work=Join-Path $env:TEMP ('La-Taqnat-original-interval-'+[guid]::NewGuid())
$release=Join-Path $PSScriptRoot "../../La-Taqnat-delivery/La-Taqnat-Release-$Architecture.zip"
Expand-Archive -LiteralPath $release -DestinationPath $work
$folder=Join-Path $work 'La-Taqnat'
$exe=Join-Path $folder 'LaTaqnat.exe'
$ini=Join-Path $folder 'azkar.ini'
$prefix=Join-Path $PSScriptRoot "addendum-final-results/$Architecture-shipped"
$cc=Join-Path $env:LOCALAPPDATA 'Programs/llvm-mingw-20261117-ucrt-x86_64/bin/x86_64-w64-mingw32-clang.exe'
& $cc -O2 -municode "$PSScriptRoot/bench/observer.c" -o "$work/observer.exe" -lpsapi -luser32 -lntdll -lgdi32
if($LASTEXITCODE){throw 'Could not compile the release observer'}
if((Get-FileHash $ini).Hash -ne (Get-FileHash "$PSScriptRoot/../azkar.ini").Hash){throw 'Unexpected sample configuration'}
[IO.File]::WriteAllText("$prefix.sha256",(Get-FileHash $exe).Hash)
$previous=$env:LAT_DIAGNOSTICS
try {
    $env:LAT_DIAGNOSTICS="$work/events.csv"
    $child=Start-Process -WindowStyle Hidden -FilePath "$work/observer.exe" -ArgumentList @('"'+$exe+'"','candidate',110,2,1,'shipped') -WorkingDirectory $folder -RedirectStandardOutput "$prefix.csv" -RedirectStandardError "$prefix.stderr" -PassThru
} finally {
    $env:LAT_DIAGNOSTICS=$previous
}
$child.WaitForExit()
Copy-Item -LiteralPath "$work/events.csv" -Destination "$prefix-events.csv"
if($child.ExitCode -ne 0){throw "Observer failure $($child.ExitCode)"}
if(!(Select-String -LiteralPath $ini -Pattern '^interval=110$' -Quiet)){throw 'The portable sample lost its interval'}
Get-Content -LiteralPath "$prefix-events.csv"
