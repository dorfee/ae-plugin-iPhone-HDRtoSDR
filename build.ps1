# Builds dist\iPhoneHDRtoSDR.aex (Release x64).
# Usage: powershell -ExecutionPolicy Bypass -File build.ps1 [-AeSdk C:\AE_SDK\SDK] [-Install]
param(
    [string]$AeSdk = "C:\AE_SDK\SDK",
    [switch]$Install
)
$ErrorActionPreference = "Stop"

$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
$msbuild = & $vswhere -latest -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" | Select-Object -First 1
if (-not $msbuild) { throw "MSBuild not found (Visual Studio 2022 with C++ workload required)." }

$proj = Join-Path $PSScriptRoot "Win\iPhoneHDRtoSDR.vcxproj"
& $msbuild $proj /nologo /m /p:Configuration=Release /p:Platform=x64 "/p:AESDK_ROOT=$AeSdk" /v:minimal
if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)." }

$aex = Join-Path $PSScriptRoot "dist\iPhoneHDRtoSDR.aex"
Write-Host "Built: $aex"

if ($Install) {
    # Shared MediaCore folder is seen by After Effects and Premiere Pro; needs admin rights.
    $dest = Join-Path $env:CommonProgramFiles "Adobe\Plug-ins\7.0\MediaCore"
    Copy-Item $aex $dest -Force
    Write-Host "Installed to: $dest"
}

