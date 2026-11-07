# Arma el instalador de Windows: dist\BARRAS-Setup-<version>.exe
#   powershell -ExecutionPolicy Bypass -File build_installer.ps1
#
# Requisitos (solo en la máquina que arma el instalador):
#   Visual Studio con C++ (trae CMake) e Inno Setup 6 (winget install JRSoftware.InnoSetup).
# La versión sale de project(... VERSION x.y.z) en CMakeLists.txt.
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
Set-Location $root

function Find-Exe($candidates) { foreach ($c in $candidates) { if ($c -and (Test-Path $c)) { return $c } }; return $null }

$cmake = Find-Exe @((Get-Command cmake -ErrorAction SilentlyContinue).Source,
                    (Get-ChildItem "C:\Program Files\Microsoft Visual Studio" -Recurse -Filter cmake.exe -ErrorAction SilentlyContinue | Select-Object -First 1).FullName)
$iscc  = Find-Exe @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "C:\Program Files (x86)\Inno Setup 6\ISCC.exe", "C:\Program Files\Inno Setup 6\ISCC.exe")
if (-not $cmake) { throw "No encuentro CMake (viene con Visual Studio)." }
if (-not $iscc)  { throw "No encuentro Inno Setup 6: winget install JRSoftware.InnoSetup" }

$version = [regex]::Match((Get-Content CMakeLists.txt -Raw), 'project\(Barras VERSION ([0-9.]+)').Groups[1].Value
if (-not $version) { throw "No encuentro la versión en CMakeLists.txt" }

# A build folder configured from another location (the project was moved) cannot be reused.
$cache = "build\CMakeCache.txt"
if (Test-Path $cache) {
    $cachedHome = (Select-String -Path $cache -Pattern '^CMAKE_HOME_DIRECTORY:INTERNAL=(.*)$').Matches.Groups[1].Value
    if ($cachedHome -and ((Resolve-Path $cachedHome -ErrorAction SilentlyContinue).Path -ne (Resolve-Path $root).Path)) {
        Write-Host "La carpeta build es de otra ubicación ($cachedHome): la regenero."
        Remove-Item build -Recurse -Force
    }
}

Write-Host "== 1/3 Plugin $version (CPU portable: AVX2, runtime estático)"
& $cmake -S . -B build -A x64 -DBARRAS_NATIVE=OFF | Out-Null
if ($LASTEXITCODE -ne 0) { throw "Falló la configuración de CMake" }
& $cmake --build build --config Release --target Barras_VST3 -- /m /v:minimal
if ($LASTEXITCODE -ne 0) { throw "Falló la compilación del plugin" }

Write-Host "== 2/3 Archivos"
$stage = "build\installer\stage"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force $stage | Out-Null
Copy-Item build\Barras_artefacts\Release\VST3\Barras.vst3 $stage -Recurse

Write-Host "== 3/3 Instalador"
& $iscc /Q "/DAppVersion=$version" installer\Barras.iss
if ($LASTEXITCODE -ne 0) { throw "Falló Inno Setup" }
Get-ChildItem "dist\BARRAS-Setup-$version.exe" | Select-Object Name, @{n='MB';e={[math]::Round($_.Length/1MB,1)}}
