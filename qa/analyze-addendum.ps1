param([ValidateSet('x64','x86')][string]$Architecture)
$ErrorActionPreference='Stop'
$target=if($Architecture -eq 'x86'){'i686'}else{'x86_64'}
$bin=Join-Path $env:LOCALAPPDATA 'Programs/llvm-mingw-20261117-ucrt-x86_64/bin'
$result=Join-Path $PSScriptRoot "addendum-analysis-$Architecture.txt"
$root=Split-Path $PSScriptRoot -Parent
Push-Location -LiteralPath $root
try {
    $output=foreach($unit in 'main.c','text-layout.cpp'){
        $cxx=$unit.EndsWith('.cpp')
        $compiler=if($cxx){'clang++'}else{'clang'}
        $standard=if($cxx){'-std=c++17'}else{'-std=c11'}
        $flags=if($cxx){@('-fno-rtti','-fno-exceptions')}else{@()}
        "Translation unit $unit ($target)"
        & (Join-Path $bin "$target-w64-mingw32-$compiler.exe") --analyze -Xanalyzer -analyzer-output=text -DUNICODE -D_UNICODE $standard @flags $unit 2>&1 | ForEach-Object {"$_"}
        if($LASTEXITCODE){throw "Static analysis failed for $unit"}
    }
    $output | Set-Content -Encoding utf8 -LiteralPath $result
    Select-String -Path $result -Pattern 'warning:|error:' | ForEach-Object Line
} finally {Pop-Location}
