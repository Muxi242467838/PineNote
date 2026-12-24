$ErrorActionPreference='Stop'
Set-Location (Join-Path $PSScriptRoot '..')
& ./scripts/build.ps1
# 用服务端自己的运行时校验并读取入口，按原始字节装入两个压缩包。
node --check src/Server/Accounts.cjs
if($LASTEXITCODE){throw 'Invalid Accounts.cjs'}
$node=[Diagnostics.ProcessStartInfo]::new((Get-Command node.exe).Source)
$node.UseShellExecute=$false
$node.RedirectStandardOutput=$true
$node.WorkingDirectory=$PWD.Path
$node.CreateNoWindow=$true
$node.ArgumentList.Add('-e')
$node.ArgumentList.Add("process.stdout.write(require('node:fs').readFileSync('src/Server/Accounts.cjs'))")
$reader=[Diagnostics.Process]::Start($node)
$source=[IO.MemoryStream]::new()
try{
    $reader.StandardOutput.BaseStream.CopyTo($source)
    $reader.WaitForExit()
    if($reader.ExitCode -or !$source.Length){throw 'Could not read Accounts.cjs'}
    $bytes=$source.ToArray()
}finally{$reader.Dispose();$source.Dispose()}

# 明确列出发布内容，避免把运行中产生的数据库、密钥和日志打包。
$packages=@{
    'PineNote-Windows-x64.zip'=@('artifacts/PineNote.exe','LICENSE','docs/Guide.md','NOTICE.md')
    'PineNote-Server.zip'=@('src/Server/Lan.ps1','src/Server/Start-LAN.cmd','LICENSE','docs/Network.md','NOTICE.md')
}
foreach($name in $packages.Keys){
    $zip=Join-Path $PWD "artifacts/$name"
    Compress-Archive -LiteralPath $packages[$name] -DestinationPath $zip -Force
    $archive=[IO.Compression.ZipFile]::Open($zip,[IO.Compression.ZipArchiveMode]::Update)
    try{
        $entry=$archive.CreateEntry('Accounts.cjs').Open()
        try{$entry.Write($bytes,0,$bytes.Length)}finally{$entry.Dispose()}
    }finally{$archive.Dispose()}
    $archive=[IO.Compression.ZipFile]::OpenRead($zip)
    try{
        if($archive.Entries.Count -ne ($packages[$name].Count+1)){throw "Unexpected entries in $zip"}
        $entry=$archive.GetEntry('Accounts.cjs').Open()
        try{
            $expected=[Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes))
            if((Get-FileHash -InputStream $entry).Hash -ne $expected){throw "Invalid server source in $zip"}
        }finally{$entry.Dispose()}
    }finally{$archive.Dispose()}
}
$names='PineNote.exe','PineNote-Windows-x64.zip','PineNote-Server.zip'
$names | ForEach-Object { (Get-FileHash "artifacts/$_").Hash.ToLowerInvariant()+"  $_" } | Set-Content artifacts/SHA256SUMS.txt -Encoding ascii
