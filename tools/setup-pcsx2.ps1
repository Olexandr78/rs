param(
    [Parameter(Mandatory=$true)][string]$InstallDir
)
$ErrorActionPreference = "Stop"
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
New-Item -ItemType Directory -Force -Path $InstallDir | Out-Null
$release = Invoke-RestMethod -Headers @{ "User-Agent" = "RetroStation-AutoSetup" } -Uri "https://api.github.com/repos/PCSX2/pcsx2/releases/latest"
$asset = $release.assets | Where-Object { $_.name -match "windows-x64-Qt\\.7z$" } | Select-Object -First 1
if (-not $asset) { throw "Официальный релиз PCSX2 не содержит Windows x64 portable archive." }
$archive = Join-Path $env:TEMP $asset.name
$extractor = Join-Path $env:TEMP "RetroStation-7zr.exe"
Write-Output ("Скачиваю PCSX2 " + $release.tag_name)
Invoke-WebRequest -Headers @{ "User-Agent" = "RetroStation-AutoSetup" } -Uri $asset.browser_download_url -OutFile $archive
Write-Output "Скачиваю официальный 7-Zip extractor"
Invoke-WebRequest -Uri "https://www.7-zip.org/a/7zr.exe" -OutFile $extractor
& $extractor x $archive ("-o" + $InstallDir) -y | Out-Null
if ($LASTEXITCODE -ne 0) { throw "Не удалось распаковать архив PCSX2 (7-Zip exit code $LASTEXITCODE)." }
$exe = Get-ChildItem -Path $InstallDir -Filter "pcsx2-qt.exe" -File -Recurse | Select-Object -First 1
if (-not $exe) { throw "После распаковки не найден pcsx2-qt.exe." }
New-Item -ItemType Directory -Force -Path (Join-Path $exe.DirectoryName "inis"), (Join-Path $exe.DirectoryName "bios") | Out-Null
if ($exe.DirectoryName -ne $InstallDir) {
    $portable = Join-Path $InstallDir "pcsx2-qt.exe"
    if (-not (Test-Path $portable)) { Copy-Item $exe.FullName $portable }
}
Remove-Item $archive,$extractor -Force -ErrorAction SilentlyContinue
Write-Output ("PCSX2 " + $release.tag_name + " установлен: " + $InstallDir)
