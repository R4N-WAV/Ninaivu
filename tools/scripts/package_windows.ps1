# Phase 8 packaging for Windows x64. NOT RUN in the development container (no Windows host).
param([string]$BuildDir = "build/win", [string]$Out = "artifacts", [string]$Config = "Release")
$ErrorActionPreference = "Stop"
$version = "0.3.0"
$zipName = "4_Audio_NINAIVU_v${version}_Windows_x64.zip"
$bundle = Join-Path $BuildDir "VST3/$Config/NINAIVU.vst3"
if (!(Test-Path $bundle)) { throw "bundle not found: $bundle (build $Config first)" }
$module = Join-Path $bundle "Contents/x86_64-win/NINAIVU.vst3"
# 1. version agreement: Windows file version, moduleinfo.json, expected 0.3.0.0
$fv = (Get-Item $module).VersionInfo
if ($fv.FileVersion -notlike "0.3.0*") { throw "FileVersion $($fv.FileVersion) != 0.3.0" }
$mi = Get-Content (Join-Path $bundle "Contents/Resources/moduleinfo.json") -Raw | ConvertFrom-Json
if ($mi.Version -ne $version -and $mi.Version -notlike "$version*") { throw "moduleinfo version $($mi.Version)" }
# 2. stage and zip the entire bundle
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$zip = Join-Path $Out $zipName
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path $bundle -DestinationPath $zip
# 3. extract into a clean location and validate THAT bundle
$clean = Join-Path ([IO.Path]::GetTempPath()) ("nnv_verify_" + [guid]::NewGuid())
Expand-Archive $zip -DestinationPath $clean
$validator = Get-ChildItem -Recurse -Filter validator.exe $BuildDir | Select-Object -First 1
& $validator.FullName -e (Join-Path $clean "NINAIVU.vst3") | Tee-Object (Join-Path $Out "validator_packaged.log")
if ($LASTEXITCODE -ne 0) { throw "validator failed on packaged bundle" }
# 4. fingerprint
$h = Get-FileHash $zip -Algorithm SHA256
$commit = (git rev-parse HEAD)
@{ archive = $zipName; sha256 = $h.Hash; bytes = (Get-Item $zip).Length; created = (Get-Date).ToString("o");
   commit = $commit; fileVersion = $fv.FileVersion } | ConvertTo-Json | Set-Content (Join-Path $Out "artifact_fingerprint.json")
Write-Host "packaged $zip ($($h.Hash))"
