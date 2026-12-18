# Check the bilingual Win32 tables and paired diagnostic/format strings before compiling.
$ErrorActionPreference='Stop'
$root = Split-Path -Parent $PSScriptRoot
$ui = Get-Content -LiteralPath (Join-Path $root 'settings.inc') -Encoding utf8 -Raw
$text = $ui + (Get-Content -LiteralPath (Join-Path $root 'storage.inc') -Encoding utf8 -Raw) + (Get-Content -LiteralPath (Join-Path $root 'main.c') -Encoding utf8 -Raw)
$literal='"((?:\\.|[^"\\])*)"'
$pair=$literal+'\s*,\s*L?'+$literal
$rows=[regex]::Matches($ui,'(?m)^\s*U\((\w+),\s*\w+,\s*\w+,\s*'+$pair+'\)')
if($rows.Count -lt 30){throw 'Missing settings translation table'}
$ids=@{}
function Test-Pair([string]$arabic,[string]$english) {
    if(($arabic.Length -eq 0) -ne ($english.Length -eq 0)){throw "Missing translation: $arabic / $english"}
    if($english -match '[\u0600-\u06ff]' -and $english -cne 'العربية'){throw "Arabic in English label: $english"}
    $a=@([regex]::Matches($arabic,'%(?:[0-9.+-]*)(?:ll|l|z)?[diufscSxX]') | ForEach-Object Value)
    $e=@([regex]::Matches($english,'%(?:[0-9.+-]*)(?:ll|l|z)?[diufscSxX]') | ForEach-Object Value)
    if(($a -join '|') -cne ($e -join '|')){throw "Format placeholders differ: $arabic / $english"}
}
foreach($row in $rows) {
    $id=$row.Groups[1].Value
    if($ids.ContainsKey($id)){throw "Duplicate control ID $id"}
    $ids[$id]=$true
    Test-Pair $row.Groups[2].Value $row.Groups[3].Value
}
$extra=0
foreach($match in [regex]::Matches($text,'(?:UiT\s*\(\s*L|TR\([^,\n]+,\s*L|StorageError\([^,\n]+,\s*L|STORE_PARSE_FAIL\(\s*)'+$pair)) {
    Test-Pair $match.Groups[1].Value $match.Groups[2].Value
    $extra++
}
foreach($match in [regex]::Matches($ui,'\{L'+$pair+'\}')) {
    Test-Pair $match.Groups[1].Value $match.Groups[2].Value
    $extra++
}
Write-Output "Checked $($rows.Count) control definitions and $extra additional bilingual pairs."
