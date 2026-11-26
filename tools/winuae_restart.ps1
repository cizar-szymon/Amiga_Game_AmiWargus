# Restarts the AmiWargus WinUAE instance (after a hang of the emulated Amiga) and waits for AmiAgent.
# Only the instance started with AmiWargus_A1200_OS32_net.uae is closed.
$cfg = 'C:\amiga-dev\winuae\AmiWargus_A1200_OS32_net.uae'
Get-Process winuae64 -ErrorAction SilentlyContinue |
    Where-Object { $_.MainWindowTitle -like '*AmiWargus_A1200_OS32_net.uae*' } |
    ForEach-Object { Stop-Process -Id $_.Id -Force }
Start-Sleep -Seconds 2
Start-Process -FilePath 'C:\Program Files\WinUAE\winuae64.exe' -ArgumentList '-f', $cfg, '-s', 'use_gui=no' -WorkingDirectory 'C:\amiga-dev\winuae'
$remote = 'C:\Workprojects\AmigaGAMES\Settlers\tools\amiga_remote.py'
for ($i = 1; $i -le 40; $i++) {
    Start-Sleep -Seconds 3
    $out = & python $remote --config C:/amiga-dev/amiagent-winuae.cfg ping 2>$null
    if ($out -match 'OK') { "AmiAgent up after $($i * 3) s"; exit 0 }
}
'AmiAgent did not answer'
exit 1
