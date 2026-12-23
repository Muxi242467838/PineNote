$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
& ./scripts/build.ps1
$files=@('artifacts/PineNote.exe','src/Server/Accounts.cjs','LICENSE','docs/Guide.md','NOTICE.md')
Compress-Archive -Path $files -DestinationPath artifacts/PineNote-Windows-x64.zip -Force
Compress-Archive -Path src/Server/*,LICENSE,docs/Network.md,NOTICE.md -DestinationPath artifacts/PineNote-Server.zip -Force
foreach($zip in Get-ChildItem artifacts/PineNote-*.zip){
    $archive=[IO.Compression.ZipFile]::OpenRead($zip.FullName)
    try{
        $reader=[IO.StreamReader]::new($archive.GetEntry('Accounts.cjs').Open())
        try{if($reader.ReadLine() -ne "'use strict'"){throw "Invalid server source in $zip"}}finally{$reader.Dispose()}
    }finally{$archive.Dispose()}
}
$names='PineNote.exe','PineNote-Windows-x64.zip','PineNote-Server.zip'
$names | ForEach-Object { (Get-FileHash "artifacts/$_").Hash.ToLowerInvariant()+"  $_" } | Set-Content artifacts/SHA256SUMS.txt -Encoding ascii
