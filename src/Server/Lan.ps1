param([string]$BindAddress,[switch]$PrepareOnly)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
if(!$env:PINE_DATA){$env:PINE_DATA=Join-Path $env:LOCALAPPDATA 'PineNote\accounts'}
New-Item -ItemType Directory -Path $env:PINE_DATA -Force|Out-Null
$key=Join-Path $env:PINE_DATA 'host.key'
$crt=Join-Path $env:PINE_DATA 'host.crt'
if(!(Test-Path $key) -and !(Test-Path $crt)){
 $rsa=[Security.Cryptography.RSA]::Create(3072)
 $req=[Security.Cryptography.X509Certificates.CertificateRequest]::new('CN=PineNote',$rsa,[Security.Cryptography.HashAlgorithmName]::SHA256,[Security.Cryptography.RSASignaturePadding]::Pkcs1)
 $cert=$req.CreateSelfSigned([DateTimeOffset]::Now.AddMinutes(-10),[DateTimeOffset]::Now.AddYears(3))
 [IO.File]::WriteAllText($key,$rsa.ExportPkcs8PrivateKeyPem())
 [IO.File]::WriteAllText($crt,$cert.ExportCertificatePem())
 $rsa.Dispose()
}
$public=[Security.Cryptography.X509Certificates.X509Certificate2]::CreateFromPem([IO.File]::ReadAllText($crt))
$pin=$public.GetCertHashString([Security.Cryptography.HashAlgorithmName]::SHA256)
if($PrepareOnly){return $pin}
if(!$BindAddress){
 $addresses=[Net.Dns]::GetHostAddresses([Net.Dns]::GetHostName())|Where-Object {$_.AddressFamily -eq 'InterNetwork' -and $_.IPAddressToString -match '^(10\.|192\.168\.|172\.(1[6-9]|2[0-9]|3[01])\.)'}
 if(!$addresses){throw '未找到局域网 IPv4 地址'}
 $addresses|ForEach-Object {Write-Host $_.IPAddressToString}
 $BindAddress=Read-Host '输入本机用于共享的局域网 IPv4 地址'
}
if($BindAddress -notmatch '^(10\.|192\.168\.|172\.(1[6-9]|2[0-9]|3[01])\.)' -or ![Net.IPAddress]::TryParse($BindAddress,[ref]$null)){throw '请输入私有 IPv4 地址'}
$env:PINE_BIND=$BindAddress
Write-Host "共享地址 https://${BindAddress}:18765/pine"
Write-Host "证书指纹 $pin"
Write-Host '仅供可信局域网使用。请保持窗口开启，Ctrl+C 停止服务。'
& 'C:\Program Files\nodejs\node.exe' .\Accounts.cjs --lan
