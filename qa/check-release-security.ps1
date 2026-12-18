param([string]$Toolchain="$env:LOCALAPPDATA/Programs/llvm-mingw-20261117-ucrt-x86_64")
$ErrorActionPreference='Stop'
$delivery=Join-Path $PSScriptRoot '../../La-Taqnat-delivery'
$scanner=Join-Path $env:ProgramFiles 'Windows Defender/MpCmdRun.exe'
$inspect=Join-Path $Toolchain 'bin/llvm-readobj.exe'
$results=foreach($arch in 'x64','x86'){
    $archive=Join-Path $delivery "La-Taqnat-Release-$arch.zip"
    $work=Join-Path $env:TEMP ('LaTaqnat-verified-'+[guid]::NewGuid())
    Expand-Archive -LiteralPath $archive -DestinationPath $work
    $folder=Join-Path $work 'La-Taqnat'
    $files=Get-ChildItem -LiteralPath $folder -File -Recurse
    $entries=foreach($file in $files){
        $relative=[IO.Path]::GetRelativePath($folder,$file.FullName)
        $reference=Join-Path "$PSScriptRoot/../out-$arch" $relative
        if($relative -in 'README.md','CHANGELOG.md','BACKUP-SCHEMA.md'){
            $reference=Join-Path "$PSScriptRoot/.." $relative
        }
        $digest=(Get-FileHash -LiteralPath $file.FullName).Hash
        if($digest -ne (Get-FileHash -LiteralPath $reference).Hash){throw "Mismatch in $relative"}
        [ordered]@{path=$relative;bytes=$file.Length;sha256=$digest}
    }
    $binaries=foreach($path in 'LaTaqnat.exe','tools/ots-sanitize.exe'){
        $exe=Join-Path $folder $path
        $pe=& $inspect --file-headers --coff-imports $exe
        if($LASTEXITCODE){throw "Could not inspect $exe"}
        $flags=@($pe | Where-Object {$_ -match 'IMAGE_DLL_CHARACTERISTICS_'} | ForEach-Object {$_.Trim()})
        $dlls=@($pe | Where-Object {$_ -match '^  Name: '} | ForEach-Object {$_.Substring(8)})
        if(!$dlls.Count -or !$flags.Count){throw 'Missing PE metadata'}
        [ordered]@{file=$path;flags=$flags;imports=$dlls;signature=[string](Get-AuthenticodeSignature -LiteralPath $exe).Status}
    }
    $scanLog=Join-Path $PSScriptRoot "addendum-defender-$arch.txt"
    $messages=& $scanner -Scan -ScanType 3 -File $folder -DisableRemediation 2>&1
    $code=$LASTEXITCODE
    $messages | Set-Content -LiteralPath $scanLog -Encoding utf8
    [ordered]@{architecture=$arch;zip_sha256=(Get-FileHash -LiteralPath $archive).Hash;files=$entries;executables=$binaries;
        defender_exit=$code;defender_log=(Split-Path $scanLog -Leaf);completed=(Get-Date -Format o)}
}
$results | ConvertTo-Json -Depth 7 | Set-Content -Encoding utf8 -LiteralPath "$PSScriptRoot/addendum-security.json"
foreach($result in $results){
    Write-Output "$($result.architecture) - $($result.files.Count) verified files, Defender exit $($result.defender_exit)"
}
