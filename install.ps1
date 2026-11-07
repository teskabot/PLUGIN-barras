# Instala BARRAS (VST3) en esta máquina (Windows).
#   powershell -ExecutionPolicy Bypass -File install.ps1   (desde esta carpeta)
#
# Copia build\Barras_artefacts\Release\VST3\Barras.vst3 a C:\Program Files\Common Files\VST3
# (pide permiso de administrador). El modelo de voz se descarga desde el plugin la primera vez.

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot

$source = Join-Path $root "build\Barras_artefacts\Release\VST3\Barras.vst3"
if (-not (Test-Path $source)) { throw "No está compilado. Corré: cmake --build build --config Release --target Barras_VST3" }

$vst3Dir = "C:\Program Files\Common Files\VST3"
$target = Join-Path $vst3Dir "Barras.vst3"
$copy = "if (Test-Path '$target') { Remove-Item '$target' -Recurse -Force }; Copy-Item '$source' '$vst3Dir' -Recurse -Force"

$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole(
    [Security.Principal.WindowsBuiltInRole]::Administrator)
if ($isAdmin) {
    Invoke-Expression $copy
} else {
    Start-Process powershell -Verb RunAs -Wait -WindowStyle Hidden -ArgumentList "-NoProfile", "-Command", $copy
}
$installed = Join-Path $target "Contents\x86_64-win\Barras.vst3"
$built = Join-Path $source "Contents\x86_64-win\Barras.vst3"
if (-not (Test-Path $installed) -or (Get-FileHash $installed).Hash -ne (Get-FileHash $built).Hash) {
    throw "No se pudo copiar el VST3 (¿Ableton está abierto? Cerralo y probá de nuevo)."
}

Write-Host "[ok] VST3 -> $target"
Write-Host ""
Write-Host "En Ableton: Preferencias > Plug-Ins > Rescan. Después poné BARRAS en el canal de la voz."
