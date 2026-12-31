param([string]$ToolDirectory)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath([IO.Path]::Combine($PSScriptRoot, '..'))
if (!$ToolDirectory) { $ToolDirectory = [IO.Path]::Combine($root, 'build') }
. "$PSScriptRoot/dependency-tools.ps1"
& "$PSScriptRoot/smoke-test.ps1" -ToolDirectory $ToolDirectory
if ($LASTEXITCODE -ne 0) { throw 'Falló smoke-test.' }
$results = [IO.Path]::Combine($root, 'test-results')
$isolated = [IO.Path]::Combine($results, 'console-' + [Guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($isolated) | Out-Null
$cases = @(
    @('update-test'), @('layout-test'), @('messages-test'), @('association-test'),
    @('reading-state-test', "$isolated/state"), @('recent-test', "$isolated/recent"),
    @('preferences-test', "$isolated/preferences"), @('search-worker-test', "$isolated/search"),
    @('worker-test', "$isolated/worker"),
    @('source-test', "$isolated/source", (Join-Path (Get-QpdfFolder) 'qpdf.exe')), @('robustness-test', "$isolated/robust"),
    @('outline-test', $results), @('links-test', $results),
    @('password-test', "$root/tests/fixtures/passwords")
)
foreach ($case in $cases) {
    $arguments = @($case | Select-Object -Skip 1)
    & ([IO.Path]::Combine($ToolDirectory, $case[0] + '.exe')) @arguments
    if ($LASTEXITCODE -ne 0) { throw "Falló $($case[0])." }
}

$stressPdf = [IO.Path]::Combine($isolated, 'search', ('search-caf' + [char]0xe9 + '.pdf'))
$stressReport = [IO.Path]::Combine($isolated, 'thumbnail-stress.json')
$stressArguments = @('--benchmark-thumbnail-stress', ('"' + $stressPdf + '"'), ('"' + $stressReport + '"'))
$stress = Start-Process -FilePath ([IO.Path]::Combine($ToolDirectory, 'Chucao.exe')) -ArgumentList $stressArguments -WorkingDirectory $root -WindowStyle Hidden -PassThru
if (!$stress.WaitForExit(30000)) { $stress.Kill(); throw 'La prueba de miniaturas excedió 30 segundos.' }
if ($stress.ExitCode -ne 0 -or !([IO.File]::ReadAllText($stressReport) | ConvertFrom-Json).success) {
    throw 'Falló la cancelación de miniaturas al cambiar rápidamente de páginas.'
}
Write-Host 'Miniaturas: 200 cambios de vista, resultados obsoletos, render del documento y cierre del panel: OK.'
$largeReport = [IO.Path]::Combine($isolated, 'large-page.json')
$largeArguments = @('--benchmark-large-page', ('"' + [IO.Path]::Combine($isolated, 'worker', 'large-page.pdf') + '"'), ('"' + $largeReport + '"'))
$large = Start-Process -FilePath ([IO.Path]::Combine($ToolDirectory, 'Chucao.exe')) -ArgumentList $largeArguments -WorkingDirectory $root -WindowStyle Hidden -PassThru
if (!$large.WaitForExit(30000)) { $large.Kill(); throw 'La prueba de páginas grandes excedió 30 segundos.' }
if ($large.ExitCode -ne 0 -or !([IO.File]::ReadAllText($largeReport) | ConvertFrom-Json).success) {
    throw 'Una página grande no se amplió al 400 % con detalle en la zona visible.'
}
Write-Host 'Página A0: 400 % real, detalle visible, desplazamiento horizontal y vuelta al 50 %: OK.'
