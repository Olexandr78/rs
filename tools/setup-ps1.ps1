param(
    [Parameter(Mandatory=$true)][string]$CoreDir,
    [Parameter(Mandatory=$true)][string]$BiosDir
)
$ErrorActionPreference = "Stop"
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
Add-Type -AssemblyName System.IO.Compression.FileSystem
New-Item -ItemType Directory -Force -Path $CoreDir,$BiosDir | Out-Null
$temp = Join-Path $env:TEMP ("RetroStation-PS1-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force -Path $temp | Out-Null
try {
    $zip = Join-Path $temp "mednafen_psx_libretro.dll.zip"
    $dll = Join-Path $CoreDir "mednafen_psx_libretro.dll"
    $bios = Join-Path $BiosDir "SCPH1001.BIN"
    Write-Output "Скачиваю ядро Mednafen PSX с buildbot.libretro.com"
    Invoke-WebRequest -UseBasicParsing -Uri "https://buildbot.libretro.com/nightly/windows/x86_64/latest/mednafen_psx_libretro.dll.zip" -OutFile $zip
    if (-not (Test-Path $zip) -or (Get-Item $zip).Length -lt 100KB) { throw "Архив ядра пустой или слишком маленький." }
    $extract = Join-Path $temp "core"
    [System.IO.Compression.ZipFile]::ExtractToDirectory($zip, $extract)
    $coreFile = Get-ChildItem -Path $extract -Filter "mednafen_psx_libretro.dll" -File -Recurse | Select-Object -First 1
    if (-not $coreFile -or $coreFile.Length -lt 100KB) { throw "В ZIP не найден корректный mednafen_psx_libretro.dll." }
    Copy-Item $coreFile.FullName $dll -Force
    Write-Output "Ядро помещено в $dll"
    Write-Output "Скачиваю BIOS SCPH1001.BIN"
    Invoke-WebRequest -UseBasicParsing -Uri "https://ps1emulator.com/SCPH1001.BIN" -OutFile $bios
    if (-not (Test-Path $bios) -or (Get-Item $bios).Length -lt 128KB -or (Get-Item $bios).Length -gt 4MB) {
        Remove-Item $bios -Force -ErrorAction SilentlyContinue
        throw "BIOS SCPH1001.BIN не прошёл проверку размера (ожидается файл BIOS, а не HTML-страница)."
    }
    Write-Output "BIOS сохранён в $bios"
    Write-Output "PS1 core and BIOS setup completed."
}
finally {
    Remove-Item $temp -Recurse -Force -ErrorAction SilentlyContinue
}
