# Signs the built AAX with PACE's wraptool, so Pro Tools (release builds) loads it.
# Needs: PACE Eden tools installed (wraptool.exe), the iLok holding the Eden licence plugged in,
# the PACE developer account, the plugin's WCGUID (from PACE). And a code-signing certificate
# in the Windows store or on its USB token (its SHA1 thumbprint = SignId), or a .pfx file (-KeyFile).
#   powershell -File tools\sign-aax.ps1 -WcGuid XXXXXXXX-... [-Account onirique] [-SignId <thumbprint> | -KeyFile cert.pfx]
# On Windows wraptool always needs that certificate (checked 2026-12-15), the iLok alone is not enough. Account and
# SignId can also come from $env:PACE_ACCOUNT / $env:PACE_SIGNID. wraptool keeps the PACE password in its own keychain after the first run.
param(
    [Parameter(Mandatory)] [string] $WcGuid,
    [string] $Account = $env:PACE_ACCOUNT,
    [string] $SignId = $env:PACE_SIGNID,
    [string] $KeyFile = $env:PACE_KEYFILE,
    [string] $Plugin = "$PSScriptRoot\..\build\OniriquePitchBox_artefacts\Release\AAX\PitchBox.aaxplugin"
)
$ErrorActionPreference = 'Stop'

$wraptool = (Get-Command wraptool -ErrorAction SilentlyContinue).Source
if (-not $wraptool) {
    $wraptool = Get-ChildItem "${env:ProgramFiles(x86)}\PACEAntiPiracy", "$env:ProgramFiles\PACEAntiPiracy" -Recurse -Filter wraptool.exe -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName
}
if (-not $wraptool) { throw "wraptool.exe introuvable : installe les PACE Eden tools (portail développeur PACE)." }
if (-not $Account) { throw "Compte PACE manquant : -Account ou `$env:PACE_ACCOUNT." }
if (-not $SignId -and -not $KeyFile) { throw "Certificat manquant : -SignId <empreinte SHA1> (voir Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert) ou -KeyFile <fichier .pfx>." }
if (-not (Test-Path $Plugin)) { throw "Plugin introuvable : $Plugin (lance d'abord le build AAX)." }

$plugin = (Resolve-Path $Plugin).Path
$typed = [Net.NetworkCredential]::new('', (Read-Host "Mot de passe PACE ($Account), Entrée s'il est déjà enregistré" -AsSecureString)).Password
$password = if ($typed) { @('--password', $typed) } else { @() }

if ($KeyFile) {
    $keyPassword = [Net.NetworkCredential]::new('', (Read-Host "Mot de passe du certificat" -AsSecureString)).Password
    $cert = @('--keyfile', (Resolve-Path $KeyFile).Path, '--keypassword', $keyPassword)
} else {
    $cert = @('--signid', $SignId)
}

& $wraptool sign --verbose --account $Account @password --wcguid $WcGuid @cert --in $plugin --out $plugin
if ($LASTEXITCODE -ne 0) { throw "wraptool a échoué (code $LASTEXITCODE)." }
& $wraptool verify --verbose --in $plugin
