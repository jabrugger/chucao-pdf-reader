$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath([IO.Path]::Combine($PSScriptRoot, '..'))
$archive = Join-Path $projectRoot 'deps/qpdf-12.4.3-msvc64.zip'
$destination = Join-Path $projectRoot 'deps/qpdf'
$expected = 'ca71e0cf021ba87613d791ac4c5ce735c10b6e21aee3ed1dae40a87f48cb7e30'
[IO.Directory]::CreateDirectory((Split-Path $archive)) | Out-Null
if (!(Test-Path -LiteralPath $archive)) {
    Invoke-WebRequest -Uri 'https://github.com/qpdf/qpdf/releases/download/v12.4.3/qpdf-12.4.3-msvc64.zip' -OutFile $archive
}
if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected) {
    throw 'SHA-256 de QPDF incorrecto; no se extrae.'
}
Expand-Archive -LiteralPath $archive -DestinationPath $destination -Force
Write-Host 'QPDF 12.4.3 verificado; se carga solo al resolver coordenadas ambiguas.'
