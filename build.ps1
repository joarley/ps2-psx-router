# Builds inside the official ps2dev container using WSL containers (wslc).
# Usage: .\build.ps1
$ErrorActionPreference = 'Stop'
$image = 'docker.io/ps2dev/ps2dev:latest'
$cmd = 'apk add --no-cache make git curl >/dev/null 2>&1 || true; git config --global --add safe.directory /src; make -C /src'
wslc run --rm -v "${PSScriptRoot}:/src" $image sh -c $cmd
if ($LASTEXITCODE -ne 0) { throw "build failed ($LASTEXITCODE)" }
Write-Host "Output: $PSScriptRoot\build\router.elf"
