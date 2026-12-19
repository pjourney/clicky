$ErrorActionPreference = 'Stop'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Visual Studio C++ Build Tools and the Windows SDK are required.' }
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (-not (Test-Path $cmake)) { $cmake = (Get-Command cmake -ErrorAction Stop).Source }
& $cmake -S $PSScriptRoot -B "$PSScriptRoot\build" -A x64
if ($LASTEXITCODE) { throw 'CMake configuration failed.' }
& $cmake --build "$PSScriptRoot\build" --config Release --clean-first
if ($LASTEXITCODE) { throw 'Build failed.' }
New-Item -ItemType Directory -Force "$PSScriptRoot\dist" | Out-Null
$destination = "$PSScriptRoot\dist\AutoClick.exe"
try {
    Copy-Item -Force "$PSScriptRoot\build\Release\AutoClick.exe" $destination -ErrorAction Stop
} catch {
    $destination = "$PSScriptRoot\dist\AutoClick-styled.exe"
    Copy-Item -Force "$PSScriptRoot\build\Release\AutoClick.exe" $destination -ErrorAction Stop
    Write-Warning 'The usual executable could not be replaced; built the alternate filename instead.'
}
Write-Host "Built $destination. To run tests separately: ctest --test-dir build -C Release --output-on-failure"
