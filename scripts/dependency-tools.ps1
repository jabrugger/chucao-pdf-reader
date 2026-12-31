# Funciones compartidas por los scripts de dependencias. Las versiones, URL y
# SHA-256 están solo en scripts/dependencies.json.
$script:dependencyRoot = [IO.Path]::GetFullPath([IO.Path]::Combine($PSScriptRoot, '..', 'deps'))

function Get-Dependency([string]$Name) {
    $all = [IO.File]::ReadAllText([IO.Path]::Combine($PSScriptRoot, 'dependencies.json')) | ConvertFrom-Json
    $dependency = $all.$Name
    if (!$dependency -or $dependency.sha256 -notmatch '^[0-9a-f]{64}$' -or $dependency.url -notmatch '^https://github\.com/') {
        throw "La entrada $Name de scripts/dependencies.json no es válida."
    }
    return $dependency
}

function Get-QpdfFolder {
    return [IO.Path]::Combine($script:dependencyRoot, 'qpdf', "qpdf-$((Get-Dependency 'qpdf').version)-msvc64", 'bin')
}

# Devuelve la ruta del archivo solo si su SHA-256 coincide con el fijado.
function Get-VerifiedDownload($Dependency, [string]$FileName) {
    [IO.Directory]::CreateDirectory($script:dependencyRoot) | Out-Null
    $archive = [IO.Path]::Combine($script:dependencyRoot, $FileName)
    if (![IO.File]::Exists($archive)) {
        Write-Host "Descargando $($Dependency.url)"
        [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
        $partial = "$archive.partial"
        for ($attempt = 1; ; $attempt++) {
            $client = New-Object Net.WebClient
            try { $client.DownloadFile($Dependency.url, $partial); break }
            catch { if ($attempt -ge 3) { throw }; Start-Sleep -Seconds (5 * $attempt) }
            finally { $client.Dispose() }
        }
        Move-Item -LiteralPath $partial -Destination $archive -Force
    }
    if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant() -ne $Dependency.sha256) {
        throw "SHA-256 incorrecto: $archive. No se extrae ni se ejecuta."
    }
    return $archive
}
