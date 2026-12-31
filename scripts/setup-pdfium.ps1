$ErrorActionPreference = 'Stop'
. ([IO.Path]::Combine($PSScriptRoot, 'dependency-tools.ps1'))
$pdfium = Get-Dependency 'pdfium'
$archive = Get-VerifiedDownload $pdfium "pdfium-win-x64-$($pdfium.version).tgz"
$destination = [IO.Path]::Combine($dependencyRoot, 'pdfium')
# Reemplazar la carpeta completa: mezclar dos versiones dejaría licencias o cabeceras viejas.
if ([IO.Directory]::Exists($destination)) { Remove-Item -LiteralPath $destination -Recurse -Force }
[IO.Directory]::CreateDirectory($destination) | Out-Null
& ([IO.Path]::Combine($env:SystemRoot, 'System32', 'tar.exe')) -xzf $archive -C $destination
if ($LASTEXITCODE -ne 0) { throw 'No se pudo extraer PDFium.' }
$version = [IO.File]::ReadAllText([IO.Path]::Combine($destination, 'VERSION'))
if (![IO.File]::Exists([IO.Path]::Combine($destination, 'include', 'fpdfview.h')) -or $version -notmatch "(?m)^BUILD=$($pdfium.version)\s*$") {
    throw 'El archivo de PDFium no tiene la estructura o la versión esperada.'
}
Write-Host "PDFium chromium/$($pdfium.version) x64 (sin V8) descargado y verificado."
