param([string]$ToolDirectory)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath([IO.Path]::Combine($PSScriptRoot, '..'))
if (!$ToolDirectory) { $ToolDirectory = [IO.Path]::Combine($root, 'build') }
& "$PSScriptRoot/smoke-test.ps1" -ToolDirectory $ToolDirectory
if ($LASTEXITCODE -ne 0) { throw 'Falló smoke-test.' }
$results = [IO.Path]::Combine($root, 'test-results')
$isolated = [IO.Path]::Combine($results, 'console-' + [Guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($isolated) | Out-Null
$cases = @(
    @('update-test'), @('layout-test'), @('messages-test'), @('association-test'),
    @('reading-state-test', "$isolated/state"), @('recent-test', "$isolated/recent"),
    @('preferences-test', "$isolated/preferences"), @('robustness-test', "$isolated/robust"),
    @('outline-test', $results), @('links-test', $results),
    @('password-test', "$root/tests/fixtures/passwords")
)
foreach ($case in $cases) {
    $arguments = @($case | Select-Object -Skip 1)
    & ([IO.Path]::Combine($ToolDirectory, $case[0] + '.exe')) @arguments
    if ($LASTEXITCODE -ne 0) { throw "Falló $($case[0])." }
}
