param(
    [Parameter(Mandatory=$true)][string]$InstallDir
)
$ErrorActionPreference = "Stop"
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
New-Item -ItemType Directory -Force -Path $InstallDir | Out-Null
$runtime = Join-Path $env:TEMP "RetroStation-vc_redist.x64.exe"
$runtimePresent = Test-Path (Join-Path $env:WINDIR "System32\\vcruntime140.dll")
if (-not $runtimePresent) {
    Write-Output "Скачиваю Microsoft Visual C++ x64 Runtime"
    Invoke-WebRequest -Uri "https://aka.ms/vs/17/release/vc_redist.x64.exe" -OutFile $runtime
    $runtimeProcess = Start-Process -FilePath $runtime -ArgumentList @("/install","/quiet","/norestart") -Wait -PassThru
    if ($runtimeProcess.ExitCode -notin @(0,3010)) { throw "Установка Visual C++ Runtime завершилась с кодом $($runtimeProcess.ExitCode)." }
    Remove-Item $runtime -Force -ErrorAction SilentlyContinue
}
$release = Invoke-RestMethod -Headers @{ "User-Agent" = "RetroStation-AutoSetup" } -Uri "https://api.github.com/repos/PCSX2/pcsx2/releases/latest"
$asset = $release.assets | Where-Object { $_.name -match "windows-x64-Qt\.7z$" } | Select-Object -First 1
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
New-Item -ItemType File -Force -Path (Join-Path $exe.DirectoryName "portable.txt") | Out-Null
Remove-Item $archive,$extractor -Force -ErrorAction SilentlyContinue
Write-Output ("PCSX2 " + $release.tag_name + " установлен: " + $InstallDir)
