param([ValidateSet('x86','x64')][string]$Architecture,[ValidateSet('deadlines','loaded','pause15','idle-paused','idle-enabled','cycle','first-cycle','cold-cycle','frame','fallback','imports','stress','burst','scheduled-memory','endurance')][string]$Mode,[int]$Motion=0,[int]$Dwell=3,[int]$Overlay=1,[switch]$TextOnly,[ValidateRange(1,12)][int]$Series=1,[switch]$Recheck)
$ErrorActionPreference='Stop'
$src=(Get-Item (Join-Path $PSScriptRoot "..\out-$Architecture")).FullName
$work=(New-Item -ItemType Directory (Join-Path $env:TEMP ('La-art-qa-'+[guid]::NewGuid()))).FullName
$dest=Join-Path $PSScriptRoot 'addendum-final-results'
if($Recheck){$dest=Join-Path $dest 'recheck'}
[void][IO.Directory]::CreateDirectory($dest)
Copy-Item -LiteralPath "$src/LaTaqnat.exe","$src/artwork","$src/fonts" -Destination $work -Recurse
$bin="$env:LOCALAPPDATA/Programs/llvm-mingw-20261117-ucrt-x86_64/bin"
$extraFlags=@()
if($Mode -eq 'endurance'){$extraFlags=@('-DLAT_ENDURANCE','-liphlpapi')}
& "$bin/x86_64-w64-mingw32-clang.exe" -O2 -municode "$PSScriptRoot/bench/observer.c" -o "$work/observer.exe" -lpsapi -luser32 -lntdll -lgdi32 @extraFlags
if($LASTEXITCODE){throw 'Build observer failed'}
$interval=switch($Mode){deadlines{60} loaded{60} pause15{5} 'scheduled-memory'{5} default{86400}}
$art=(Get-Content -Encoding utf8 "$PSScriptRoot/artwork-inventory.json" -Raw|ConvertFrom-Json)[0].id
if($Mode -eq 'fallback'){$art='f'*64}
$artLine=if($TextOnly){'; text-only selection'}else{"artwork=$art"}
$ini=@"
latconfig=3
style=7
anim=$Motion
interval=$interval
duration=$Dwell
startup=0
lastdate=$(Get-Date -Format yyyyMMdd)
position=0
yoffset=112
xmargin=12
autofit=1
fontindex=0
fontsize=31
language=0
cardmode=2
cardwidth=480
cardheight=160
overlay=$Overlay
$artLine
fontid=aref-ruqaa
entries=1
id=1
zikr=0|0|سُبْحَانَ اللَّهِ وَبِحَمْدِهِ سُبْحَانَ اللَّهِ الْعَظِيمِ
"@
[IO.File]::WriteAllText("$work/azkar.ini",$ini)
if($Mode -in 'burst','endurance'){
    $originalHash=(Get-FileHash -LiteralPath "$work/azkar.ini").Hash
}
if($Mode -eq 'burst'){
    $peer=if($Architecture -eq 'x64'){'x86'}else{'x64'}
    Copy-Item -LiteralPath "$PSScriptRoot/../out-$peer/LaTaqnat.exe" -Destination "$work/peer.exe"
}
if($Mode -eq 'imports'){
    $py=Join-Path $env:USERPROFILE '.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
    & $py -c "from pathlib import Path; from PIL import Image; import sys; p=Path(sys.argv[1]); Image.new('RGB',(2000,2000),'ivory').save(p/'four-million.png'); Image.new('RGB',(400,900),'purple').save(p/'orientation.jpg')" $work
    if($LASTEXITCODE){throw 'Import sample generation failed'}
}
$label="$Architecture-$Mode-m$Motion-d$Dwell-o$Overlay"
if($TextOnly){$label+='-text'}
if($Mode -eq 'first-cycle'){$label+="-p$Series"}
[IO.File]::WriteAllText("$dest/$label.sha256",(Get-FileHash "$work/LaTaqnat.exe").Hash)
$observerMode=if($Mode -eq 'fallback'){'frame'}else{$Mode}
$count=if($Mode -eq 'first-cycle'){1}else{12}
$priorDiagnostics=$env:LAT_DIAGNOSTICS
try {
    $env:LAT_DIAGNOSTICS=if($Mode -in 'deadlines','loaded','pause15','fallback'){"$work/events.csv"}else{$null}
    $app=Start-Process -FilePath "$work/observer.exe" -ArgumentList @('"'+ "$work/LaTaqnat.exe"+'"','candidate',$interval,$Motion,1,$observerMode,$count) -WorkingDirectory $work -RedirectStandardOutput "$dest/$label.csv" -RedirectStandardError "$dest/$label.stderr" -WindowStyle Hidden -PassThru
} finally {
    $env:LAT_DIAGNOSTICS=$priorDiagnostics
}
$app.WaitForExit()
if(Test-Path "$work/events.csv"){Copy-Item -LiteralPath "$work/events.csv" -Destination "$dest/$label-events.csv"}
if(Test-Path "$work/dwell.bmp"){Copy-Item -LiteralPath "$work/dwell.bmp" -Destination "$dest/$label.bmp"}
if(Test-Path "$work/repeat.bmp"){Copy-Item -LiteralPath "$work/repeat.bmp" -Destination "$dest/$label-repeat.bmp"}
if($app.ExitCode){throw "Observer $($app.ExitCode), $work"}
if($Mode -in 'burst','endurance'){
    if((Get-FileHash -LiteralPath "$work/azkar.ini").Hash -ne $originalHash){throw "Settings changed during $Mode"}
    Add-Content -LiteralPath "$dest/$label.csv" -Value "Unchanged INI SHA-256: $originalHash"
}
