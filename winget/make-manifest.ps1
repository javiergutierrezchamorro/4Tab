# make-manifest.ps1 — build the winget manifest trio for a 4Tab release tag.
#
# Reads the version from 4Tab.h (APP_VERSION, e.g. L"2.05" -> package 2.5.0),
# hashes the built 4Tab.zip, fills the placeholders in the three YAML files and
# writes the submittable copies to winget\out\. Optional `winget validate` run
# at the end when winget.exe is on PATH.
#
# Usage (from the repo root, after building and zipping a release):
#   powershell -File winget\make-manifest.ps1 -ZipPath 4Tab.zip [-ReleaseTag 2.05] [-RepoUrl https://...] [-Validate]
#
# The output trio goes to the microsoft/winget-pkgs pull request, one folder:
#   manifests/j/JavierGutierrezChamorro/4Tab/<package-version>/
param(
    [string]$ZipPath = "4Tab.zip",
    [string]$ReleaseTag = "",
    [string]$RepoUrl = "https://github.com/javiergutierrezchamorro/4Tab",
    [switch]$Validate
)
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot

# APP_VERSION from 4Tab.h decides both the package version (zero-stripped, x.y.0)
# and the default release tag (the raw string, e.g. 2.05).
$h = Join-Path $root "4Tab.h"
$m = Select-String -Path $h -Pattern 'APP_VERSION\s+L"(\d+)\.(\d+)"' | Select-Object -First 1
if (-not $m) { throw "APP_VERSION not found in $h" }
$major = $m.Matches[0].Groups[1].Value
$minor = $m.Matches[0].Groups[2].Value
$pkgVersion = "{0}.{1}.0" -f [int]$major, [int]$minor
if (-not $ReleaseTag) { $ReleaseTag = "$major.$minor" }

if (-not (Test-Path $ZipPath)) { throw "installer not found: $ZipPath (build 4Tab.zip first)" }
$sha = (Get-FileHash -Algorithm SHA256 -Path $ZipPath).Hash

$out = Join-Path $PSScriptRoot "out"
New-Item -ItemType Directory -Force -Path $out | Out-Null
foreach ($f in @("4Tab.yaml", "4Tab.installer.yaml", "4Tab.locale.en-US.yaml")) {
    $t = (Get-Content (Join-Path $PSScriptRoot $f) -Raw)
    $t = $t.Replace("__PKGVERSION__", $pkgVersion)
    $t = $t.Replace("__TAG__", $ReleaseTag)
    $t = $t.Replace("__SHA256__", $sha)
    $t = $t.Replace("__REPO__", $RepoUrl.TrimEnd("/"))
    Set-Content -Path (Join-Path $out $f) -Value $t -Encoding UTF8 -NoNewline
}

Write-Host "Package version : $pkgVersion"
Write-Host "Release tag     : $ReleaseTag"
Write-Host "Installer SHA256: $sha"
Write-Host "Manifest trio   : $out"

if ($Validate) {
    winget validate $out
    if ($LASTEXITCODE -ne 0) { throw "winget validate failed" }
}
