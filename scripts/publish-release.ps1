# Publica en GitHub los archivos de dist/ ya probados. Lo ejecuta el workflow
# «Release» al subir una etiqueta. Los archivos se suben a un borrador y recién
# después se publica: el actualizador nunca ve una release incompleta.
# Con -Preview solo valida los archivos y muestra el texto, sin conectarse.
param([Parameter(Mandatory = $true)][string]$Tag, [switch]$Preview)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath([IO.Path]::Combine($PSScriptRoot, '..'))
if ($Tag -notmatch '^v(\d+\.\d+\.\d+)$') { throw "Etiqueta inválida: $Tag" }
$version = $Matches[1]
$dist = [IO.Path]::Combine($root, 'dist')
$names = @("Chucao-$version-setup.exe", "Chucao-$version-win-x64.zip", "Chucao-$version-symbols.zip")
$sums = [IO.File]::ReadAllText([IO.Path]::Combine($dist, 'SHA256SUMS.txt'))
$list = foreach ($name in $names) {
    $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath ([IO.Path]::Combine($dist, $name))).Hash.ToLowerInvariant()
    if (!$sums.Contains("$hash  $name`n")) { throw "SHA256SUMS.txt no coincide con $name." }
    "- ${name}: $hash"
}
$info = [IO.File]::ReadAllText([IO.Path]::Combine($root, 'src', 'app-info.h'))
if ($info -notmatch '#define\s+CHUCAO_RELEASE_DATE\s+"([^"]+)"') { throw 'No se pudo leer la fecha de release.' }
$date = $Matches[1]
$notes = [IO.File]::ReadAllText([IO.Path]::Combine($root, 'docs', 'releases', "$version.md")).Trim()
$body = "Fecha de release: $date (America/Buenos_Aires)`n`n$notes`n`nSHA-256:`n$($list -join "`n")`n"
if ($Preview) { Write-Host $body; exit 0 }
$bodyFile = [IO.Path]::Combine($dist, 'release-notes.md')
[IO.File]::WriteAllText($bodyFile, $body, (New-Object Text.UTF8Encoding($false)))
$files = @($names + 'SHA256SUMS.txt' | ForEach-Object { [IO.Path]::Combine($dist, $_) })
$existing = & gh release list --limit 100 --json tagName,isDraft | ConvertFrom-Json
if ($LASTEXITCODE -ne 0) { throw 'No se pudo consultar las releases.' }
$existing = @($existing | Where-Object { $_.tagName -eq $Tag })
if ($existing.Count -and !$existing[0].isDraft) { throw "$Tag ya está publicada; no se reemplaza." }
if ($existing.Count) {
    # Borrador de un intento anterior que no llegó a publicarse.
    & gh release upload $Tag @files --clobber
    if ($LASTEXITCODE -eq 0) { & gh release edit $Tag --notes-file $bodyFile }
} else {
    & gh release create $Tag @files --verify-tag --draft --title "Chucao PDF Reader $Tag" --notes-file $bodyFile
}
if ($LASTEXITCODE -ne 0) { throw 'No se pudieron subir los archivos; la release quedó sin publicar.' }
$uploaded = @((& gh release view $Tag --json assets | ConvertFrom-Json).assets)
foreach ($file in $files) {
    $asset = $uploaded | Where-Object { $_.name -eq [IO.Path]::GetFileName($file) }
    if (!$asset -or $asset.size -ne (Get-Item -LiteralPath $file).Length) { throw "No se subió completo $file; la release quedó como borrador." }
}
& gh release edit $Tag --draft=false --latest
if ($LASTEXITCODE -ne 0) { throw 'No se pudo publicar el borrador.' }
Write-Host "Publicada $Tag."
