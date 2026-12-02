param(
    [Parameter(Mandatory=$true)][string]$InstallDir,
    [Parameter(Mandatory=$true)][string]$GamesDir
)
$ErrorActionPreference = "Stop"
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
New-Item -ItemType Directory -Force -Path $InstallDir,$GamesDir | Out-Null
$runtime = Join-Path $env:TEMP "RetroStation-vc_redist.x64.exe"
$runtimePresent = (Test-Path (Join-Path $env:WINDIR "System32\vcruntime140.dll")) -and
                  (Test-Path (Join-Path $env:WINDIR "System32\msvcp140.dll"))
if (-not $runtimePresent) {
    Write-Output "Скачиваю Microsoft Visual C++ x64 Runtime"
    Invoke-WebRequest -UseBasicParsing -Uri "https://aka.ms/vs/17/release/vc_redist.x64.exe" -OutFile $runtime
    if ((Get-Item $runtime).Length -lt 1MB) { throw "Загрузчик Visual C++ Runtime повреждён." }
    $p = Start-Process -FilePath $runtime -ArgumentList @("/install","/quiet","/norestart") -Wait -PassThru
    if ($p.ExitCode -notin @(0,3010)) { throw "Установка Visual C++ Runtime завершилась с кодом $($p.ExitCode)." }
    Remove-Item $runtime -Force -ErrorAction SilentlyContinue
}
Write-Output "Получаю официальный релиз PCSX2"
$release = Invoke-RestMethod -Headers @{ "User-Agent" = "RetroStation-AutoSetup" } -Uri "https://api.github.com/repos/PCSX2/pcsx2/releases/latest"
$asset = $release.assets | Where-Object { $_.name -match "windows-x64-Qt\.7z$" } | Select-Object -First 1
if (-not $asset) { throw "В официальном релизе PCSX2 не найден архив Windows x64 Qt." }
$archive = Join-Path $env:TEMP $asset.name
$extractor = Join-Path $env:TEMP "RetroStation-7zr.exe"
$stage = Join-Path $env:TEMP ("RetroStation-PCSX2-" + [guid]::NewGuid().ToString("N"))
try {
    Write-Output ("Скачиваю PCSX2 " + $release.tag_name)
    Invoke-WebRequest -UseBasicParsing -Headers @{ "User-Agent" = "RetroStation-AutoSetup" } -Uri $asset.browser_download_url -OutFile $archive
    if ((Get-Item $archive).Length -lt 5MB) { throw "Архив PCSX2 повреждён или неполный." }
    Write-Output "Скачиваю 7-Zip extractor"
    Invoke-WebRequest -UseBasicParsing -Uri "https://www.7-zip.org/a/7zr.exe" -OutFile $extractor
    if ((Get-Item $extractor).Length -lt 100KB) { throw "Не удалось получить 7-Zip extractor." }
    New-Item -ItemType Directory -Force -Path $stage | Out-Null
    & $extractor x $archive ("-o" + $stage) -y
    if ($LASTEXITCODE -ne 0) { throw "Распаковка PCSX2 завершилась с кодом $LASTEXITCODE." }
    $exe = Get-ChildItem -Path $stage -Filter "pcsx2-qt.exe" -File -Recurse | Select-Object -First 1
    if (-not $exe) { throw "В архиве не найден pcsx2-qt.exe." }
    $sourceRoot = $exe.DirectoryName
    Write-Output "Распаковываю файлы PCSX2 в $InstallDir"
    # Copy the contents of the executable directory, not the directory itself.
    $robocopy = Join-Path $env:WINDIR "System32\\robocopy.exe"
    & $robocopy $sourceRoot $InstallDir /E /COPY:DAT /R:2 /W:1 /NFL /NDL /NJH /NJS /NC /NS
    $copyCode = $LASTEXITCODE
    if ($copyCode -ge 8) { throw "Копирование файлов PCSX2 завершилось с кодом robocopy $copyCode." }
    $installedExe = Join-Path $InstallDir "pcsx2-qt.exe"
    if (-not (Test-Path $installedExe)) {
        $foundExe = Get-ChildItem -Path $InstallDir -Filter "pcsx2-qt.exe" -File -Recurse | Select-Object -First 1
        if ($foundExe) { throw "PCSX2 распакован во вложенную папку: $($foundExe.FullName). Ожидался корень $InstallDir." }
        throw "После распаковки не найден $installedExe."
    }
    if ((Get-Item $installedExe).Length -lt 1MB) { throw "Файл pcsx2-qt.exe выглядит повреждённым." }
    $inis = Join-Path $InstallDir "inis"
    $bios = Join-Path $InstallDir "bios"
    $memcards = Join-Path $InstallDir "memcards"
    $sstates = Join-Path $InstallDir "sstates"
    $snaps = Join-Path $InstallDir "snaps"
    New-Item -ItemType Directory -Force -Path $inis,$bios,$memcards,$sstates,$snaps,$GamesDir | Out-Null
    New-Item -ItemType File -Force -Path (Join-Path $InstallDir "portable.txt") | Out-Null
    $ini = @"
[Folders]
Bios = $($bios -replace '\\','/')
MemoryCards = $($memcards -replace '\\','/')
Savestates = $($sstates -replace '\\','/')
Snapshots = $($snaps -replace '\\','/')
Logs = logs
Cheats = cheats
Patches = patches
Cache = cache
Textures = textures
Videos = videos
"@
    Set-Content -LiteralPath (Join-Path $inis "PCSX2.ini") -Value $ini -Encoding UTF8
    Write-Output "PCSX2 portable установлен."
    Write-Output "BIOS folder: $bios"
    Write-Output "Games folder: $GamesDir"
}
finally {
    Remove-Item $archive,$extractor -Force -ErrorAction SilentlyContinue
    Remove-Item $stage -Recurse -Force -ErrorAction SilentlyContinue
}
