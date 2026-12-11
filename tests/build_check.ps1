<#
.SYNOPSIS
    Compile-check for esp32_webcontroller, run from anywhere in the repo.

    Builds the sketch both ways it is actually used:
      1. default     - as committed (feature includes commented out)
      2. all-modules - a TEMP copy with esp32_site/led/lcd/onewire/dht +
                       esp32_subscriber enabled (the "burn" configuration;
                       proves the sensor -> publish -> subscribe paths
                       compile together)

    Builds land in %TEMP%; the repo is never modified.
    Finds arduino-cli on PATH, falling back to the copy bundled with the
    Arduino IDE installation.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File tests\build_check.ps1

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File tests\build_check.ps1 -Fqbn esp32:esp32:esp32
#>
param(
    [string]$Fqbn = "esp32:esp32:esp32"
)

$ErrorActionPreference = "Stop"
$root      = Split-Path -Parent $PSScriptRoot
$sketchDir = Join-Path $root "esp32_webcontroller"
$tmpRoot   = Join-Path $env:TEMP "esp32_build_check_$(Get-Random)"
New-Item -ItemType Directory -Path $tmpRoot | Out-Null

function Find-ArduinoCli {
    $cmd = Get-Command arduino-cli -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $bundled = "C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
    if (Test-Path $bundled) { return $bundled }
    throw "arduino-cli not found on PATH and no bundled IDE copy. Install arduino-cli or the Arduino IDE."
}

function Test-SketchBuild {
    param(
        [string]$Name,
        [string]$Dir,
        [string]$Out
    )
    # CWD must be the sketch dir: esp32_site.h's incbin resolves asset paths
    # relative to the assembler's working directory, not the header.
    Push-Location $Dir
    $output = & $Cli compile . -b $Fqbn --output-dir $Out 2>&1
    $code   = $LASTEXITCODE
    Pop-Location
    if ($code -eq 0) {
        Write-Host "[PASS] $Name" -ForegroundColor Green
        return $true
    }
    Write-Host "[FAIL] $Name (arduino-cli exit $code)" -ForegroundColor Red
    $output | Select-Object -Last 20 | ForEach-Object { Write-Host "  $_" }
    return $false
}

try {
    Write-Host "Sketch: $sketchDir"
    Write-Host "FQBN:   $Fqbn"
    $Cli = Find-ArduinoCli
    Write-Host "CLI:    $Cli"
    Write-Host ""

    $ok1 = Test-SketchBuild -Name "default build"     -Dir $sketchDir -Out (Join-Path $tmpRoot "build-default")

    $ok2 = $false
    # Folder must keep the sketch name so arduino-cli finds the main .ino.
    $copyDir = Join-Path $tmpRoot "esp32_webcontroller"
    Copy-Item -Recurse $sketchDir $copyDir
    $h = Join-Path $copyDir "esp32_webcontroller.h"
    $lines = (Get-Content $h) -replace '//#include "(esp32_(?:site|led|lcd|onewire|dht|subscriber)\.h)"', '#include "$1"'
    Set-Content -Path $h -Value $lines
    $ok2 = Test-SketchBuild -Name "all-modules build" -Dir $copyDir -Out (Join-Path $tmpRoot "build-allmod")

    Write-Host ""
    if ($ok1 -and $ok2) {
        Write-Host "RESULT: PASS (both builds)" -ForegroundColor Green
        exit 0
    }
    Write-Host "RESULT: FAIL" -ForegroundColor Red
    exit 1
}
finally {
    Remove-Item -Recurse -Force $tmpRoot
}
