# 在独立构建目录生成静态程序
param([switch]$Check)
$ErrorActionPreference='Stop'
$q=$PSScriptRoot
Set-Location $q
$vs='C:\Program Files\Microsoft Visual Studio\2022\Community'
$vars=& "$env:SystemRoot\System32\cmd.exe" /d /c "call `"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set"
foreach($line in $vars){if($line -match '^([^=]+)=(.+)$'){[Environment]::SetEnvironmentVariable($Matches[1],$Matches[2],'Process')}}
$env:PATH="$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;"+$env:PATH;
cmake -G Ninja "-DQt6_DIR:PATH=$q/toolchain/static/lib/cmake/Qt6" -S . -B build-static "-DCMAKE_PREFIX_PATH:PATH=$q/toolchain/static" -DCMAKE_BUILD_TYPE=Release "-DPINE_CHECK:BOOL=$($Check.IsPresent)"
if($LASTEXITCODE){throw "配置失败"}
cmake --build build-static --parallel 6
if($LASTEXITCODE){throw "编译失败"}
$target=if($Check){"$q/build-static/Testing/PineNoteChecks.exe"}else{"$q/build-static/PineNote.exe"}
dumpbin /dependents $target

if($Check){
    $env:QT_PLUGIN_PATH=''
    $env:QT_QPA_PLATFORM_PLUGIN_PATH=''
    $proc=Start-Process -FilePath $target -WindowStyle Hidden -PassThru -Wait
    if($proc.ExitCode -ne 0){throw "验收失败 $($proc.ExitCode)"}
    Write-Output 'EDITOR CHECK PASS'
}
