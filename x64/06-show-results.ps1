# OneKeyBackup TW PoC — keelungIT — MIT
$root='D:\OneKeyBackup'
$latest=Get-ChildItem "$root\results\*.json" -ErrorAction SilentlyContinue|Sort-Object LastWriteTime -Descending|Select-Object -First 1
if(-not $latest){exit}
$r=Get-Content $latest.FullName -Raw|ConvertFrom-Json
$Host.UI.RawUI.WindowTitle='OneKeyBackup TW - PoC result'
Write-Host 'OneKeyBackup TW — 離線作業結果' -ForegroundColor Cyan
Write-Host "台北時間：$($r.time_taipei)"
Write-Host "任務：$($r.task_id)"
Write-Host "狀態：$($r.status)" -ForegroundColor $(if($r.status -eq 'PASS'){'Green'}else{'Red'})
Write-Host "原因：$($r.message)"
Write-Host "紀錄：$root\logs\$($r.task_id).log"
if($r.status -eq 'FAIL'){Get-Content "$root\logs\$($r.task_id).log" -Tail 8 -ErrorAction SilentlyContinue}
Start-Sleep -Seconds 60
