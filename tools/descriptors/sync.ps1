# Runs sync.py (Windows PowerShell 5.1, pwsh on any system) with, in this order: $env:PYTHON, the repository's .venv, the active
# virtualenv, the first py -3 / python3 / python with jsonschema, else the first Python 3.8+ (sync.py then says what is missing).
#   tools/descriptors/sync.ps1 [--check] [--out DIR] [--boards DIR]
# Continue: a probe's stderr (a Python without jsonschema) must not stop Windows PowerShell 5.1; exit codes decide.
$ErrorActionPreference = 'Continue'
$here = $PSScriptRoot
$root = Split-Path (Split-Path $here -Parent) -Parent
$sync = Join-Path $here 'sync.py'
if ($env:PYTHON) { & $env:PYTHON $sync @args; exit $LASTEXITCODE }
$venvs = @($root) + @($env:VIRTUAL_ENV | Where-Object { $_ })
foreach ($venv in $venvs) {
    $base = if ($venv -eq $root) { Join-Path $root '.venv' } else { $venv }
    foreach ($py in @((Join-Path $base 'Scripts/python.exe'), (Join-Path $base 'bin/python'))) {
        if (Test-Path -LiteralPath $py -PathType Leaf) { & $py $sync @args; exit $LASTEXITCODE }
    }
}
$fallback = $null
foreach ($candidate in @(@('py', '-3'), @('python3'), @('python'))) {
    $exe = Get-Command $candidate[0] -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $exe) { continue }
    $pre = @($candidate | Select-Object -Skip 1)
    & $exe.Source @pre -c 'import sys; sys.exit(sys.version_info < (3, 8))' 2>$null | Out-Null
    if ($LASTEXITCODE -ne 0) { continue }
    & $exe.Source @pre -c 'import jsonschema' 2>$null | Out-Null
    if ($LASTEXITCODE -eq 0) { & $exe.Source @pre $sync @args; exit $LASTEXITCODE }
    if (-not $fallback) { $fallback = @($exe.Source) + $pre }
}
if ($fallback) {
    $pre = @($fallback | Select-Object -Skip 1)
    & $fallback[0] @pre $sync @args; exit $LASTEXITCODE
}
[Console]::Error.WriteLine("sync.ps1: Python 3.8+ not found (py, python3 or python, or a .venv in $root)")
exit 1
