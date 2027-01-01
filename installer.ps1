<#
.SYNOPSIS
  Construit Persona 5 Recomp sous Windows à partir de votre propre disque.
.DESCRIPTION
  Télécharge des outils portables (empreintes SHA-256 vérifiées), extrait l'ISO,
  déchiffre l'EBOOT, recompile le jeu et prépare un dossier prêt à lancer.
  Rien n'est installé dans Windows : tout va dans le dossier de travail.
  Relancer la commande reprend là où elle s'est arrêtée.
.EXAMPLE
  powershell -ExecutionPolicy Bypass -File installer.ps1 -Iso "D:\Persona 5.iso"
#>
param(
    [Parameter(Mandatory = $true)][string]$Iso,
    [string]$Travail = (Join-Path $PSScriptRoot 'travail'),
    # Compilations simultanées ; 0 : selon le processeur et la mémoire.
    [int]$Taches = 0
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

$Toolkit = @{ Url = 'https://github.com/dysasm/ps3recomp-ce.git'; Commit = '59e4dda88f0c79de2f0751a8bd1991382cef9bbd' }
$Outils = @(
    @{ Nom = 'winlibs'   # clang, CMake, Ninja, MinGW-w64
       Url = 'https://github.com/brechtsanders/winlibs_mingw/releases/download/16.2.0posix-23.1.3-14.0.0-ucrt-r3/winlibs-x86_64-posix-seh-gcc-16.2.0-llvm-23.1.3-mingw-w64ucrt-14.0.0-r3.7z'
       Sha = '122a0693808e426336ccf876434a26071c1780b6d1a50f544f54097409c35bf6' },
    @{ Nom = 'rpcs3'     # sert seulement à déchiffrer l'EBOOT
       Url = 'https://github.com/RPCS3/rpcs3-binaries-win/releases/download/build-726ef09504caf7c6f39311bfaccc845e7862b69b/rpcs3-v0.0.44-20816-726ef095_win64_msvc.7z'
       Sha = '892547bec5caaf6266d8fb77bf8369190fdbd24620fd8216a59f33906613923e' },
    @{ Nom = 'ffmpeg'    # vidéos du jeu, chargé à l'exécution
       Url = 'https://github.com/GyanD/codexffmpeg/releases/download/9.1/ffmpeg-9.1-full_build-shared.7z'
       Sha = '6bc6f09cd4379ed914489728044c1e0115861a9d47f7a1c07d71b8bec02708d7' }
)

function Write-Etape($texte) { Write-Host "`n== $texte" -ForegroundColor Cyan }
function Invoke-Outil {
    param([string]$Programme, [string[]]$Arguments)
    & $Programme @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Échec de $(Split-Path -Leaf $Programme) (code $LASTEXITCODE)." }
}
function Get-Outil($o) {
    $dossier = Join-Path $Travail "outils\$($o.Nom)"
    $temoin = Join-Path $dossier '.sha256'
    if ((Test-Path $temoin) -and ((Get-Content $temoin) -eq $o.Sha)) { return $dossier }
    $archive = Join-Path $Travail "telechargements\$(Split-Path -Leaf $o.Url)"
    if (-not (Test-Path $archive)) {
        Write-Host "  téléchargement de $($o.Nom)..."
        Invoke-WebRequest -UseBasicParsing -Uri $o.Url -OutFile "$archive.partiel"
        Move-Item "$archive.partiel" $archive
    }
    if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne $o.Sha) {
        throw "Empreinte incorrecte : supprimez $archive puis relancez."
    }
    New-Item -ItemType Directory -Force $dossier | Out-Null
    Invoke-Outil "$env:SystemRoot\System32\tar.exe" @('-xf', $archive, '-C', $dossier) | Out-Host
    Set-Content $temoin $o.Sha
    return $dossier
}

# ---------------------------------------------------------------- vérifications
$Iso = (Resolve-Path -LiteralPath $Iso).Path
New-Item -ItemType Directory -Force $Travail, "$Travail\telechargements" | Out-Null
$Travail = (Resolve-Path -LiteralPath $Travail).Path
if (-not (Get-Command git -ErrorAction SilentlyContinue)) { throw 'Git est introuvable : https://git-scm.com/download/win' }
if (-not (Get-Command py -ErrorAction SilentlyContinue)) { throw 'Python 3.10 ou plus récent est introuvable : https://www.python.org/downloads/' }
$Python = (& py -3 -c 'import sys; print(sys.executable if sys.version_info >= (3, 10) else str())')
if (-not $Python) { throw 'Python 3.10 ou plus récent est nécessaire.' }

$Jeu = Join-Path $Travail 'jeu'
$Elf = Join-Path $Jeu 'input\EBOOT.elf'
$Gen = Join-Path $Travail 'gen'
$Build = Join-Path $Travail 'build'
$Ce = Join-Path $Travail 'ps3recomp-ce'
$Port = Join-Path $PSScriptRoot 'port'

Write-Etape '1/6 Outils'
$dossiers = @{}
foreach ($o in $Outils) { $dossiers[$o.Nom] = Get-Outil $o }
$env:PATH = "$($dossiers.winlibs)\mingw64\bin;$env:PATH"
$Ffmpeg = (Get-ChildItem $dossiers.ffmpeg -Directory | Where-Object { Test-Path "$($_.FullName)\include\libavcodec" }).FullName

Write-Etape '2/6 Toolkit ps3recomp-ce'
$patch = Join-Path $PSScriptRoot 'patches\ps3recomp-ce.patch'
$version = "$($Toolkit.Commit) $((Get-FileHash $patch -Algorithm SHA256).Hash)"
$temoin = Join-Path $Travail 'toolkit.txt'
if (-not (Test-Path $temoin) -or (Get-Content $temoin) -ne $version) {
    if (-not (Test-Path "$Ce\.git")) { Invoke-Outil git @('clone', '--quiet', '-c', 'core.autocrlf=false', $Toolkit.Url, $Ce) }
    Invoke-Outil git @('-C', $Ce, 'fetch', '--quiet', 'origin')
    Invoke-Outil git @('-C', $Ce, 'checkout', '--quiet', '--force', $Toolkit.Commit)
    # Retire les fichiers ajoutés par une version précédente du correctif.
    Invoke-Outil git @('-C', $Ce, 'clean', '-fdq')
    Invoke-Outil git @('-C', $Ce, 'apply', '--ignore-whitespace', $patch)
    Set-Content $temoin $version
}

Write-Etape '3/6 Disque'
Invoke-Outil $Python @("$PSScriptRoot\outils\extraire_iso.py", $Iso, "$Jeu\Game")
if (-not (Test-Path $Elf)) {
    New-Item -ItemType Directory -Force "$Jeu\input" | Out-Null
    Copy-Item "$Jeu\Game\PS3_GAME\USRDIR\EBOOT.BIN" "$Jeu\input\EBOOT.BIN"
    Start-Process -Wait -WindowStyle Hidden "$($dossiers.rpcs3)\rpcs3.exe" -ArgumentList '--decrypt', "`"$Jeu\input\EBOOT.BIN`""
    if (-not (Test-Path $Elf)) { throw "RPCS3 n'a pas pu déchiffrer EBOOT.BIN." }
}

Write-Etape '4/6 Recompilation du code du jeu'
$empreinte = "$version $((Get-FileHash $Elf -Algorithm SHA256).Hash) $((Get-FileHash "$Port\lift_jobs.py").Hash) $((Get-FileHash "$Port\fps60.json").Hash)"
$temoin = Join-Path $Gen 'version.txt'
if (-not (Test-Path $temoin) -or (Get-Content $temoin) -ne $empreinte -or -not (Test-Path "$Port\jobs\p5_jobs.c")) {
    $t = "$Ce\tools"
    Invoke-Outil $Python @("$t\ppu_loader.py", $Elf, '-o', "$Gen\analyse")
    # Fin de la dernière section exécutable : au-delà, ce sont des données et non du code.
    $fin = & $Python "$PSScriptRoot\outils\fin_du_code.py" $Elf
    if ($LASTEXITCODE -ne 0) { throw "Sections de l'EBOOT illisibles." }
    Invoke-Outil $Python @("$t\ppu_lifter.py", $Elf, '--functions', "$Gen\analyse\EBOOT.functions.json",
        '--hle-stubs', "$Gen\analyse\EBOOT.imports.json", '--code-end', $fin, '--chunks', '96',
        '--insn-patches', "$Port\fps60.json", '-o', "$Gen\recompiled")
    Invoke-Outil $Python @("$Port\lift_jobs.py", $Elf, $t, "$Port\jobs", '--regcache')
    Set-Content $temoin $empreinte
}

Write-Etape '5/6 Compilation (longue la première fois)'
if ($Taches -le 0) {
    $go = [math]::Floor((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB)
    $Taches = [math]::Max(1, [math]::Min([Environment]::ProcessorCount, $go - 3))
}
$cm = { param($p) $p -replace '\\', '/' }   # CMake attend des barres obliques
Invoke-Outil cmake @('-S', $Port, '-B', $Build, '-G', 'Ninja',
    "-DCMAKE_TOOLCHAIN_FILE=$(& $cm "$PSScriptRoot\outils\mingw-natif.cmake")",
    "-DPS3RECOMP_DIR=$(& $cm $Ce)", "-DRECOMP_DIR=$(& $cm "$Gen\recompiled")", "-DPORT_SPU_INPUTS=$(& $cm $Elf)",
    "-DPython3_EXECUTABLE=$(& $cm $Python)",
    '-DPS3RECOMP_X86_LEVEL=x86-64-v3',   # AVX2
    '-DPS3RECOMP_FFMPEG_RUNTIME=ON', "-DPS3RECOMP_FFMPEG_INCLUDE_DIR=$(& $cm "$Ffmpeg\include")")
Invoke-Outil ninja @('-C', $Build, '-j', "$Taches")

Write-Etape '6/6 Assemblage'
Copy-Item "$Build\MyGameRecomp.exe" "$Jeu\Persona5Recomp.exe"
Copy-Item "$PSScriptRoot\lanceur\LANCER.bat" $Jeu
if (-not (Test-Path "$Jeu\REGLAGES.txt")) { Copy-Item "$PSScriptRoot\lanceur\REGLAGES.txt" $Jeu }   # garde ceux du joueur
foreach ($dll in 'avcodec-*.dll', 'avutil-*.dll', 'swresample-*.dll') { Copy-Item "$Ffmpeg\bin\$dll" $Jeu }
Write-Host "`nTerminé. Lancez : $Jeu\LANCER.bat" -ForegroundColor Green
