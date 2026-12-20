# Make-Msix.ps1 — pack 4Tab into a signed MSIX (makeappx + signtool).
#
# Per architecture (one package holds one binary): the matching release EXE
# (4Tab32/4Tab64/4TabA64.exe) is copied into the layout as 4Tab.exe together
# with the INI catalogues, LICENSE and README; AppxManifest.xml placeholders
# are filled (version comes from 4Tab.h) and makeappx packs 4Tab-<Arch>.msix.
#
# Usage (from the repo root, after a release build):
#   powershell -File msix\Make-Msix.ps1 -Arch x64
#   powershell -File msix\Make-Msix.ps1 -Arch x64 -Sign -PfxPath my.pfx -PfxPassword ...
#   powershell -File msix\Make-Msix.ps1 -Arch x64 -Sign          # self-signed test cert
#   Store submission: -IdentityName/-IdentityPublisher from Partner Center,
#   signed with the Store-issued certificate (Partner Center re-signs anyway).
param(
    [ValidateSet("x86", "x64", "arm64")]
    [string]$Arch = "x64",
    [string]$Version = "",
    [string]$IdentityName = "4Tab",
    [string]$IdentityPublisher = "CN=4Tab Dev",
    [switch]$Sign,
    [string]$PfxPath = "",
    [string]$PfxPassword = ""
)
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot

# APP_VERSION from 4Tab.h -> identity version x.y.0.0 (e.g. L"2.05" -> 2.5.0.0).
$h = Join-Path $root "4Tab.h"
$m = Select-String -Path $h -Pattern 'APP_VERSION\s+L"(\d+)\.(\d+)"' | Select-Object -First 1
if (-not $m) { throw "APP_VERSION not found in $h" }
if (-not $Version) { $Version = "{0}.{1}.0.0" -f [int]$m.Matches[0].Groups[1].Value, [int]$m.Matches[0].Groups[2].Value }

$member = @{ x86 = "4Tab32.exe"; x64 = "4Tab64.exe"; arm64 = "4TabA64.exe" }[$Arch]
$exe = Join-Path $root $member
if (-not (Test-Path $exe)) { throw "$member not found in the repo root - build (or unzip) the release first" }

function Find-SdkTool([string]$name) {
    $kits = "C:\Program Files (x86)\Windows Kits\10\bin"
    if (Test-Path $kits) {
        foreach ($v in (Get-ChildItem $kits -Directory | Sort-Object Name -Descending)) {
            foreach ($b in @("x64", $Arch)) {
                $p = Join-Path $v.FullName "$b\$name"
                if (Test-Path $p) { return $p }
            }
        }
    }
    $c = Get-Command $name -ErrorAction SilentlyContinue
    if ($c) { return $c.Source }
    throw "$name not found - install the Windows SDK"
}
$makeappx = Find-SdkTool "makeappx.exe"
$signtool = Find-SdkTool "signtool.exe"

$layout = Join-Path $PSScriptRoot "layout"
if (Test-Path $layout) { Remove-Item $layout -Recurse -Force }
New-Item -ItemType Directory -Force -Path $layout | Out-Null

Copy-Item $exe (Join-Path $layout "4Tab.exe")
Copy-Item (Join-Path $root "4Tab.ini") $layout
Copy-Item (Join-Path $root "4Tab-*.ini") $layout
Copy-Item (Join-Path $root "LICENSE") $layout
Copy-Item (Join-Path $root "README.md") $layout
Copy-Item (Join-Path $PSScriptRoot "assets") (Join-Path $layout "assets") -Recurse

$mf = Get-Content (Join-Path $PSScriptRoot "AppxManifest.xml") -Raw
$mf = $mf.Replace("__NAME__", $IdentityName)
$mf = $mf.Replace("__PUBLISHER__", $IdentityPublisher)
$mf = $mf.Replace("__VERSION__", $Version)
$mf = $mf.Replace("__ARCH__", $Arch)
Set-Content -Path (Join-Path $layout "AppxManifest.xml") -Value $mf -Encoding UTF8 -NoNewline

$msix = Join-Path $root "4Tab-$Arch.msix"
& $makeappx pack /o /d $layout /p $msix
if ($LASTEXITCODE -ne 0) { throw "makeappx failed" }

if ($Sign) {
    if ($PfxPath) {
        & $signtool sign /fd SHA256 /f $PfxPath /p $PfxPassword $msix
    } else {
        # Self-signed test certificate: installable, not a Store submission.
        $cer = New-SelfSignedCertificate -Type Custom -Subject $IdentityPublisher `
            -KeyUsage DigitalSignature -FriendlyName "4Tab MSIX test" `
            -CertStoreLocation "Cert:\CurrentUser\My" -TextExtension @("2.5.29.37={text}1.3.6.1.4.1.311.10.3.13")
        $pfx = Join-Path $env:TEMP "4Tab-msix-test.pfx"
        $pw = ConvertTo-SecureString -String "4tab" -Force -AsPlainText
        Export-PfxCertificate -Cert $cer -FilePath $pfx -Password $pw | Out-Null
        & $signtool sign /fd SHA256 /a /f $pfx /p 4tab $msix
        Write-Host "Test certificate installed: trust it before installing the package:"
        Write-Host "  certutil -user -addstore TrustedPeople (export .cer from Cert:\CurrentUser\My\$($cer.Thumbprint))"
    }
    if ($LASTEXITCODE -ne 0) { throw "signtool failed" }
}

Write-Host "Package version: $Version"
Write-Host "MSIX           : $msix"
Write-Host "Store note     : Partner Center assigns Identity Name/Publisher and re-signs;"
Write-Host "                 submit this package with the Store-issued certificate."
