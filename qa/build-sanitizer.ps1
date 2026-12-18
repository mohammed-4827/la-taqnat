param(
    [Parameter(Mandatory)][string]$SourceArchive,
    [ValidateSet('x86','x64')][string]$Architecture='x64',
    [Parameter(Mandatory)][string]$Output,
    [string]$Toolchain="$env:LOCALAPPDATA/Programs/llvm-mingw-20261117-ucrt-x86_64"
)
# Development only. Input is the official ots-9.3.0.tar.xz source release.
# Requires Python 3.12, Meson 1.12.1, Ninja 1.13.2 and LLVM-MinGW 20261117.
# Meson retrieves the pinned subprojects in the OTS source wraps at build time.
$ErrorActionPreference='Stop'
$archive=(Get-Item -LiteralPath $SourceArchive).FullName
if ((Get-FileHash -LiteralPath $archive).Hash -ne '23814F8E90EE77379F54E86A012C09BBA2D133940E5257546B29CF087A73BEEC'){throw 'Unexpected sanitizer source'}
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$work=(New-Item -Type Directory -Path (Join-Path $env:TEMP ('ots-build-'+[guid]::NewGuid()))).FullName
$env:PATH=(Join-Path $Toolchain 'bin')+';'+$env:PATH
& python -c "import sys,tarfile;tarfile.open(sys.argv[1]).extractall(sys.argv[2],filter='data')" $archive $work
if ($LASTEXITCODE){throw 'Extraction failed'}
& meson setup "$work/build" "$work/ots-9.3.0" --cross-file "$root/vendor/ots/$Architecture/target.ini" --buildtype minsize -Dgraphite=false --force-fallback-for=zlib,libwoff2dec
if ($LASTEXITCODE){throw 'Sanitizer configuration failed'}
& ninja -C "$work/build" ots-sanitize.exe
if ($LASTEXITCODE){throw 'Sanitizer build failed'}
Copy-Item -LiteralPath "$work/build/ots-sanitize.exe" -Destination $Output -ErrorAction Stop
Get-FileHash -LiteralPath $Output
