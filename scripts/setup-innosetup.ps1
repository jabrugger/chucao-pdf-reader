# Deja el compilador de Inno Setup en .tools/innosetup, en modo portable: sin
# accesos directos, asociaciones ni desinstalador. Lo usa GitHub Actions; en una PC
# con Inno Setup instalado no hace falta.
$ErrorActionPreference = 'Stop'
. ([IO.Path]::Combine($PSScriptRoot, 'dependency-tools.ps1'))
$inno = Get-Dependency 'innosetup'
$setup = Get-VerifiedDownload $inno "innosetup-$($inno.version)-x64.exe"
$destination = [IO.Path]::GetFullPath([IO.Path]::Combine($PSScriptRoot, '..', '.tools', 'innosetup'))
$process = Start-Process -FilePath $setup -PassThru -ArgumentList @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART',
    '/CURRENTUSER', '/PORTABLE=1', "/DIR=`"$destination`"")
if (!$process.WaitForExit(180000)) { $process.Kill(); throw 'La instalación de Inno Setup excedió 3 minutos.' }
if ($process.ExitCode -ne 0 -or ![IO.File]::Exists([IO.Path]::Combine($destination, 'ISCC.exe'))) {
    throw "No se pudo preparar Inno Setup (código $($process.ExitCode))."
}
Write-Host "Inno Setup $($inno.version) verificado en $destination."
