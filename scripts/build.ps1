<#
.SYNOPSIS
    Builds medit on Windows with g++ (MinGW / MSYS2) when CMake is not installed.

.EXAMPLE
    .\scripts\build.ps1            # build editor, tests and benchmark
    .\scripts\build.ps1 -Test      # ...and run the unit tests
    .\scripts\build.ps1 -Demo      # ...and run the scripted demo
#>
param(
    [switch]$Test,
    [switch]$Demo,
    [switch]$Bench,
    [string]$Compiler = "g++"
)

$ErrorActionPreference = "Stop"
$root  = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root "build"
New-Item -ItemType Directory -Force $build | Out-Null

$flags = @("-std=c++14", "-O2", "-Wall", "-Wextra", "-Wpedantic", "-Wshadow", "-I", (Join-Path $root "include"))
$core  = @("Editor", "History", "Kmp", "LineList", "SyntaxHighlighter", "Trie") |
         ForEach-Object { Join-Path $root "src\$_.cpp" }
$tests = Get-ChildItem (Join-Path $root "tests") -Filter *.cpp | ForEach-Object { $_.FullName }

function Invoke-Compile([string]$name, [string[]]$sources) {
    $out = Join-Path $build "$name.exe"
    Write-Host "Compiling $name ..."
    & $Compiler @flags @sources -o $out
    if ($LASTEXITCODE -ne 0) { throw "compilation of $name failed" }
}

Invoke-Compile "medit"       (@(Join-Path $root "src\main.cpp") + $core)
Invoke-Compile "medit_tests" ($tests + $core)
Invoke-Compile "medit_bench" (@(Join-Path $root "bench\benchmark.cpp") + $core)
Write-Host "Done. Binaries are in $build"

if ($Test) {
    Push-Location $build
    try {
        & .\medit_tests.exe
        if ($LASTEXITCODE -ne 0) { throw "unit tests failed" }
    } finally { Pop-Location }
}
if ($Demo)  { & (Join-Path $build "medit.exe") --demo }
if ($Bench) { & (Join-Path $build "medit_bench.exe") }
