param(
    [Parameter(Mandatory = $true)]
    [string]$Version,
    [string]$Date
)
$ErrorActionPreference = 'Stop'
if ($Version -notmatch '^([0-9]+)\.([0-9]+)\.([0-9]+)$') {
    throw "Versión inválida: '$Version'. Usar formato X.Y.Z (por ejemplo 0.2.28)."
}
$major = $Matches[1]; $minor = $Matches[2]; $patch = $Matches[3]

if (!$Date) {
    try {
        $tz = [TimeZoneInfo]::FindSystemTimeZoneById('Argentina Standard Time')
        $nowBa = [TimeZoneInfo]::ConvertTimeFromUtc([DateTime]::UtcNow, $tz)
    } catch {
        $nowBa = [DateTime]::UtcNow.AddHours(-3)
    }
    $Date = $nowBa.ToString('dd/MM/yyyy', [Globalization.CultureInfo]::InvariantCulture)
}
if ($Date -notmatch '^(0[1-9]|[12][0-9]|3[01])/(0[1-9]|1[0-2])/[0-9]{4}$') {
    throw "Fecha inválida: '$Date'. Usar formato dd/MM/yyyy."
}

$root = [IO.Path]::GetFullPath([IO.Path]::Combine($PSScriptRoot, '..'))
$utf8NoBom = New-Object Text.UTF8Encoding($false)

$appInfoPath = Join-Path $root 'src/app-info.h'
$appInfo = [IO.File]::ReadAllText($appInfoPath)
$appInfo = [Text.RegularExpressions.Regex]::Replace($appInfo, '#define\s+CHUCAO_VERSION_STRING\s+"[^"]+"', "#define CHUCAO_VERSION_STRING `"$Version`"")
$appInfo = [Text.RegularExpressions.Regex]::Replace($appInfo, '#define\s+CHUCAO_VERSION_NUMBERS\s+[0-9,]+', "#define CHUCAO_VERSION_NUMBERS $major,$minor,$patch,0")
$appInfo = [Text.RegularExpressions.Regex]::Replace($appInfo, '#define\s+CHUCAO_RELEASE_DATE\s+"[^"]+"', "#define CHUCAO_RELEASE_DATE `"$Date`"")
[IO.File]::WriteAllText($appInfoPath, $appInfo, $utf8NoBom)

$cmakePath = Join-Path $root 'CMakeLists.txt'
$cmake = [IO.File]::ReadAllText($cmakePath)
$cmake = [Text.RegularExpressions.Regex]::Replace($cmake, 'project\(Chucao VERSION [0-9]+\.[0-9]+\.[0-9]+ LANGUAGES CXX RC\)', "project(Chucao VERSION $Version LANGUAGES CXX RC)")
[IO.File]::WriteAllText($cmakePath, $cmake, $utf8NoBom)

$readmePath = Join-Path $root 'README.md'
$readme = [IO.File]::ReadAllText($readmePath)
$readme = [Text.RegularExpressions.Regex]::Replace($readme, 'dist/Chucao-[0-9]+\.[0-9]+\.[0-9]+-win-x64\.zip', "dist/Chucao-$Version-win-x64.zip")
$readme = [Text.RegularExpressions.Regex]::Replace($readme, 'dist/Chucao-[0-9]+\.[0-9]+\.[0-9]+-setup\.exe', "dist/Chucao-$Version-setup.exe")
[IO.File]::WriteAllText($readmePath, $readme, $utf8NoBom)

$distDocPath = Join-Path $root 'docs/distribution.md'
$distDoc = [IO.File]::ReadAllText($distDocPath)
$distDoc = [Text.RegularExpressions.Regex]::Replace($distDoc, 'Chucao-[0-9]+\.[0-9]+\.[0-9]+-win-x64', "Chucao-$Version-win-x64")
[IO.File]::WriteAllText($distDocPath, $distDoc, $utf8NoBom)

$uiDocPath = Join-Path $root 'docs/reader-interface.md'
$uiDoc = [IO.File]::ReadAllText($uiDocPath)
$uiDoc = [Text.RegularExpressions.Regex]::Replace($uiDoc, '\*\*[0-9]+\.[0-9]+\.[0-9]+\*\* \(release [0-9]{2}/[0-9]{2}/[0-9]{4}\)', "**$Version** (release $Date)")
[IO.File]::WriteAllText($uiDocPath, $uiDoc, $utf8NoBom)

$notesPath = Join-Path $root "docs/releases/$Version.md"
if (![IO.File]::Exists($notesPath)) {
    [IO.Directory]::CreateDirectory((Split-Path $notesPath)) | Out-Null
    [IO.File]::WriteAllText($notesPath, "Novedades de v${Version}:`n`n- COMPLETAR`n", $utf8NoBom)
    Write-Host "Escribir las novedades en docs/releases/$Version.md"
}

Write-Host "Release preparada: Chucao $Version (fecha $Date, America/Buenos_Aires)"
