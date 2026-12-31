# Comprueba que la versión esté lista para publicarse. Con -Tag (GitHub Actions)
# exige además que la etiqueta apunte a un commit de main y que la fecha coincida
# con la de la etiqueta; sin él, sirve para revisar antes de etiquetar.
param([string]$Tag)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath([IO.Path]::Combine($PSScriptRoot, '..'))
$info = [IO.File]::ReadAllText([IO.Path]::Combine($root, 'src', 'app-info.h'))
if ($info -notmatch '#define\s+CHUCAO_VERSION_STRING\s+"(\d+\.\d+\.\d+)"') { throw 'No se pudo leer CHUCAO_VERSION_STRING.' }
$version = $Matches[1]
if ($info -notmatch '#define\s+CHUCAO_RELEASE_DATE\s+"(\d{2}/\d{2}/\d{4})"') { throw 'No se pudo leer CHUCAO_RELEASE_DATE.' }
$date = $Matches[1]
$problems = New-Object System.Collections.Generic.List[string]
if ($info -notmatch ('#define\s+CHUCAO_VERSION_NUMBERS\s+' + $version.Replace('.', ',') + ',0\b')) { $problems.Add('CHUCAO_VERSION_NUMBERS no coincide con la versión.') }
if (![IO.File]::ReadAllText([IO.Path]::Combine($root, 'CMakeLists.txt')).Contains("project(Chucao VERSION $version ")) { $problems.Add('CMakeLists.txt tiene otra versión.') }
$notes = [IO.Path]::Combine($root, 'docs', 'releases', "$version.md")
if (![IO.File]::Exists($notes)) { $problems.Add("Falta docs/releases/$version.md.") }
elseif ([IO.File]::ReadAllText($notes) -match 'COMPLETAR|^\s*$') { $problems.Add("Faltan escribir las novedades en docs/releases/$version.md.") }
$moment = [DateTime]::UtcNow
if ($Tag) {
    if ($Tag -cne "v$version") { $problems.Add("La etiqueta $Tag no coincide con la versión $version.") }
    $created = [string](& git -C $root for-each-ref '--format=%(creatordate:unix)' "refs/tags/$Tag")
    if ($created -notmatch '^\d+$') { throw "No existe la etiqueta $Tag." }
    $moment = [DateTimeOffset]::FromUnixTimeSeconds([long]$created).UtcDateTime
    if ((& git -C $root rev-parse "refs/tags/$Tag^{commit}") -ne (& git -C $root rev-parse HEAD)) { $problems.Add("El código no es el de la etiqueta $Tag.") }
    & git -C $root merge-base --is-ancestor HEAD refs/remotes/origin/main
    if ($LASTEXITCODE -ne 0) { $problems.Add('El commit etiquetado no está en main.') }
}
$day = [TimeZoneInfo]::ConvertTimeFromUtc($moment, [TimeZoneInfo]::FindSystemTimeZoneById('Argentina Standard Time')).ToString('dd/MM/yyyy', [Globalization.CultureInfo]::InvariantCulture)
if ($date -ne $day) { $problems.Add("CHUCAO_RELEASE_DATE es $date y debería ser $day. Ejecutar scripts/prepare-release.ps1 -Version $version.") }
if ($problems.Count) { throw "La versión $version no está lista:`n- " + ($problems -join "`n- ") }
Write-Host "Versión $version lista para publicar (fecha $date, America/Buenos_Aires)."
exit 0
