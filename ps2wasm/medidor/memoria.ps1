param([int]$Segundos, [string]$Saida)
$perfil = "*$(Split-Path $PSScriptRoot)\chrome-*"
$fim = (Get-Date).AddSeconds($Segundos)
while ((Get-Date) -lt $fim) {
  $linha = Get-CimInstance Win32_Process -Filter "Name='chrome.exe'" | Where-Object { $_.CommandLine -like $perfil } | ForEach-Object {
    $tipo = if ($_.CommandLine -match '--type=([a-z-]+)') { $Matches[1] } else { 'browser' }
    if ($tipo -in 'renderer', 'gpu-process') { "$tipo=$([math]::Round($_.PrivatePageCount / 1MB))" }
  }
  "$(Get-Date -Format HH:mm:ss) $($linha -join ' ')" | Out-File -Append -Encoding ascii $Saida
  Start-Sleep -Seconds 15
}
