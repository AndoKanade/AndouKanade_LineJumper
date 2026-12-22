# Node.js の実行ファイル(node.exe)を公式サイトからダウンロードするスクリプト
# 使い方: powershell -ExecutionPolicy Bypass -File tools/setup_nodejs.ps1  (Projectフォルダで実行する)
# 出力先: externals/nodejs/node.exe
# 約 90MB あり、リポジトリに入れると GitHub の容量制限(1ファイル 100MB)に近く、クローンも遅くなるため、使う人だけがここで用意する。
# ゲームのビルド・実行には使わない。

$ErrorActionPreference = "Stop"

# 版を上げるときは、版とハッシュを一緒に変える
# (ハッシュは https://nodejs.org/dist/<版>/SHASUMS256.txt の win-x64/node.exe の行にある)
$version = "v24.18.0"
$expectedHash = "9a4eb5f1c29c6a2e93852ead46b999e284a6a5ca8bab4d4e241d587d025a52de"
$url = "https://nodejs.org/dist/$version/win-x64/node.exe"
$outputPath = "externals/nodejs/node.exe"
# 途中で失敗したときに壊れたファイルが残らないよう、別の名前で保存してから置き換える
$tempPath = "$outputPath.tmp"

# 同じ版がもうあれば何もしない
if((Test-Path $outputPath) -and (Get-FileHash $outputPath -Algorithm SHA256).Hash -eq $expectedHash){
	Write-Host "Node.js $version はもうあります: $outputPath"
	exit 0
}

New-Item -ItemType Directory -Force (Split-Path $outputPath) | Out-Null

# 進み具合を表示すると、Windows PowerShell ではダウンロードがとても遅くなるため消す
$ProgressPreference = "SilentlyContinue"
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

try{
	Write-Host "Node.js $version をダウンロードしています: $url"
	Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile $tempPath

	# 公式のハッシュと違うファイルは使わない
	$actualHash = (Get-FileHash $tempPath -Algorithm SHA256).Hash
	if($actualHash -ne $expectedHash){
		throw "ダウンロードしたファイルのハッシュが公式のものと違います: $actualHash"
	}
	Move-Item -Force $tempPath $outputPath
	Write-Host "保存しました: $outputPath"
} finally{
	if(Test-Path $tempPath){
		Remove-Item -Force $tempPath
	}
}
