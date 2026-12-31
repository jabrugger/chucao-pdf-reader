# Compara las versiones fijadas con las publicadas. Solo informa: actualizar exige
# editar scripts/dependencies.json y repetir las pruebas (docs/pdfium-update.md).
$ErrorActionPreference = 'Stop'
. ([IO.Path]::Combine($PSScriptRoot, 'dependency-tools.ps1'))
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
foreach ($item in @(
    @('pdfium', 'bblanchon/pdfium-binaries', '^chromium/', 'pdfium-win-x64\.tgz'),
    @('qpdf', 'qpdf/qpdf', '^v', 'qpdf-[0-9.]+-msvc64\.zip'),
    @('innosetup', 'jrsoftware/issrc', '^is-', 'innosetup-[0-9.]+-x64\.exe'))) {
    $pinned = (Get-Dependency $item[0]).version
    # Asignar antes de filtrar: en PowerShell 5.1 el JSON llega como una sola lista.
    $published = Invoke-RestMethod -Uri "https://api.github.com/repos/$($item[1])/releases?per_page=10" -Headers @{ 'User-Agent' = 'dependency-check' }
    Write-Host "$($item[0]): fijada $pinned"
    foreach ($release in @($published | Where-Object { !$_.prerelease -and !$_.draft } | Select-Object -First 4)) {
        $version = ($release.tag_name -replace $item[2], '').Replace('_', '.')
        $asset = $release.assets | Where-Object { $_.name -match "^$($item[3])$" } | Select-Object -First 1
        $mark = if ($version -eq $pinned) { '*' } else { ' ' }
        Write-Host ("  {0} {1,-8} {2:yyyy-MM-dd}  {3}" -f $mark, $version, [DateTime]$release.published_at, $asset.digest)
    }
}
