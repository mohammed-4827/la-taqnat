param([string]$Toolchain="$env:LOCALAPPDATA/Programs/llvm-mingw-20261117-ucrt-x86_64")
$ErrorActionPreference='Stop'
$src=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$dest=(New-Item -Type Directory (Join-Path $env:TEMP ('LaTaqnat-clean-'+[guid]::NewGuid().ToString('N')))).FullName
$inputs='main.c','artwork','artwork.h','art-catalog.inc','art-render.inc','wic-art.inc','preview-drag.inc','scheduler.inc','fonts.inc','storage.inc','personal.inc','settings.inc','text-layout.cpp','text-layout.h','resource.h','settings_ids.h','app.rc','app.ico','app.manifest','build.ps1','azkar.ini','fonts','notices','vendor'
$results=foreach($arch in 'x86','x64'){
    $identity=(Get-FileHash (Join-Path $src "out-$arch/LaTaqnat.exe")).Hash
    foreach($run in 'A','B'){
        $tree=New-Item -Type Directory (Join-Path $dest "$arch-$run")
        foreach($file in $inputs){Copy-Item -LiteralPath (Join-Path $src $file) -Destination $tree.FullName -Recurse}
        $qa=New-Item -Type Directory (Join-Path $tree.FullName 'qa')
        Copy-Item -LiteralPath (Join-Path $src 'qa/check-language.ps1') -Destination $qa.FullName
        & (Join-Path $tree.FullName 'build.ps1') -Architecture $arch -Toolchain $Toolchain | Out-Host
        $hash=(Get-FileHash (Join-Path $tree.FullName "out-$arch/LaTaqnat.exe")).Hash
        if($identity -ne $hash){throw "Rebuild mismatch ($arch, $run)"}
        [pscustomobject]@{architecture=$arch;run=$run;sha256=$hash}
    }
}
$results | ConvertTo-Json | Set-Content (Join-Path $PSScriptRoot 'clean-builds-addendum.json') -Encoding utf8
