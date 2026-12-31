$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
. ([IO.Path]::Combine($PSScriptRoot, 'dependency-tools.ps1'))
$qpdf = Get-Dependency 'qpdf'
$archive = Get-VerifiedDownload $qpdf "qpdf-$($qpdf.version)-msvc64.zip"
Expand-Archive -LiteralPath $archive -DestinationPath ([IO.Path]::Combine($dependencyRoot, 'qpdf')) -Force
if (![IO.File]::Exists([IO.Path]::Combine((Get-QpdfFolder), 'qpdf30.dll'))) { throw 'El archivo de QPDF no tiene la estructura esperada.' }
Write-Host "QPDF $($qpdf.version) verificado; se carga solo al resolver coordenadas ambiguas."
