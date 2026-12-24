param([switch]$TestBuild)
$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
New-Item -ItemType Directory -Force artifacts | Out-Null
$csc=Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
$flags=if($TestBuild){'/define:TEST','/out:artifacts/check.exe'}else{'/optimize+','/target:winexe','/out:artifacts/PineNote.exe'}
$files=(Get-ChildItem src/Client/*.cs).FullName
& $csc /nologo /platform:x64 /codepage:65001 /win32icon:assets/PineNote.ico /win32manifest:src/Client/PineNote.manifest /r:System.IO.Compression.dll /r:System.Web.Extensions.dll /r:System.Net.Http.dll /r:System.Security.dll @flags @files
if($LASTEXITCODE){throw 'Compilation failed'}
Copy-Item src/Server/Accounts.cjs artifacts -Force
