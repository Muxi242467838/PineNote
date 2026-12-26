param([switch]$Benchmark)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
& ./scripts/build.ps1 -TestBuild
$env:PINE_DATA=Join-Path $PWD ("artifacts/test-"+[guid]::NewGuid())
$env:PINE_SERVER=''
$env:PINE_PIN=''
New-Item -ItemType Directory -Force work | Out-Null
if($Benchmark){& ./artifacts/check.exe --benchmark}
else{& ./artifacts/check.exe}
if($LASTEXITCODE){throw 'Windows smoke test failed'}
