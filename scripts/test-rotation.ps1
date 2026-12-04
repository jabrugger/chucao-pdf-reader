param([string]$Executable = 'Chucao.exe')
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath([IO.Path]::Combine($PSScriptRoot, '..'))
$exe = [IO.Path]::Combine($root, 'build', $Executable)
$results = [IO.Path]::Combine($root, 'test-results')
foreach ($turn in 1..3) {
    foreach ($case in @(
        @{ mode = 'text'; file = 'sample.pdf' },
        @{ mode = 'links'; file = 'links.pdf' },
        @{ mode = 'links'; file = 'rotated-links.pdf' },
        @{ mode = 'outline'; file = 'outline.pdf' },
        @{ mode = 'outline'; file = 'rotated-outline.pdf' }
    )) {
        $pdf = [IO.Path]::Combine($results, $case.file)
        $before = (Get-FileHash -LiteralPath $pdf -Algorithm SHA256).Hash
        $report = [IO.Path]::Combine($results, "rotation-$turn-$($case.file).json")
        $arguments = @("--benchmark-$($case.mode)", ('"' + $pdf + '"'), ('"' + $report + '"'), "--test-rotation=$turn")
        $process = Start-Process -FilePath $exe -ArgumentList $arguments -WorkingDirectory $root -WindowStyle Hidden -PassThru
        if (!$process.WaitForExit(30000)) { $process.Kill(); throw 'La prueba de giro excedió 30 segundos.' }
        $result = [IO.File]::ReadAllText($report) | ConvertFrom-Json
        if ($process.ExitCode -ne 0 -or !$result.success -or $result.rotation -ne $turn -or
            ($case.mode -eq 'text' -and $result.text_checks -lt 10) -or
            ($case.mode -eq 'links' -and $result.link_checks -lt 5) -or
            ($case.mode -eq 'outline' -and $result.outline_checks -lt 3)) {
            throw "Falló el giro $turn de $($case.file)."
        }
        if ((Get-FileHash -LiteralPath $pdf -Algorithm SHA256).Hash -ne $before) { throw 'El giro modificó el PDF original.' }
        Write-Host "Giro $($turn * 90)°: $($case.mode), $($case.file): OK"
    }
}
