# OneKeyBackup TW 視窗版候選版

本版僅供總指揮驗收，尚未公開發布。原創作者 keelungIT，MIT 授權；前端沿用相同授權。

解壓縮完整資料夾後，開啟根目錄 `OneKeyBackup.exe`。原生啟動器可在 XP SP3 執行，先檢查 .NET Framework 4，再啟動 `gui/OneKeyBackup.GUI.exe`。同一組檔案用於 32／64 位元系統；WinForms 為 AnyCPU，嚴格使用 Microsoft .NET Framework 4.0 參考組件編譯。保留原有 `OneKeyBackup.cmd`。

首次使用可按「安裝離線環境」。備份可輸入中文名稱，前端將名稱存於 `D:\OneKeyBackup\manifests\gui-<任務編號>.json`，WIM 本身仍用引擎的 ASCII 任務編號；不重新命名或修改 WIM。時間點編號及原始資料大小來自既有 WIM XML；顯示建立時間一律轉為台北時間。

還原只需勾選「我了解」並按「確定還原」。預設焦點為「取消」，沒有 Enter 的預設還原按鈕。操作前會重新讀取時間點並核對編號及引擎名稱，再交由既有入口排入任務；備份、還原、格式化、離線環境及 BCD 邏輯全部沿用原版。

前端另存於 `D:\OneKeyBackup\gui-app`，並建立獨立的登入工作 `OneKeyBackupTW-GUI`。登入後讀取引擎的 `results`；若存在前端的排入時間，可顯示包含重開機的總耗時。舊結果沒有開始時間時，會明確顯示「舊紀錄未記載」。不捏造耗時，也不把引擎英文錯誤直接當成使用者訊息。

**XP 的現有入口只會重新開機，再由使用者操作離線選單，沒有可傳入名稱／還原索引的排程介面。** 為遵守不得修改引擎，本版 XP 視窗僅供磁碟與既有時間點檢視，備份／還原請改用 `OneKeyBackup.cmd`。XP 的 WIM 位於 `D:\OneKeyBackup\images\system.wim`；前端唯讀解析其未壓縮 XML，避免呼叫需要 Vista API 的 Windows 版 wimlib。這項產品範圍需總指揮決定是否接受。

缺少 .NET 4 時，原生啟動器以 12pt 中文提示「請改用 OneKeyBackup.cmd」，不下載或安裝 .NET。程式私下載入隨附的靜態 TrueType 繁體中文字型，解決英文 XP 缺中文字型；不安裝系統字型。字型為 Noto Sans TC 400 的更名靜態版本（OKBTW UI），授權及建置來源見 `FONT-LICENSE.txt`、`build-font.py`。

建置啟動器使用 `build-launcher.sh`（MinGW，PE subsystem 5.1）；視窗使用 `build.ps1 -ReferencePath <Microsoft .NET Framework 4.0 reference assemblies>`。不要用較新 Framework 的預設組件取代 4.0 參考組件。GUI 核心也曾在 XP 原有 .NET 4 編譯器實際編譯；最終修正版嚴格引用 4.0 組件建置，再以同一份 exe 做各平台驗收，沒有另裝 XP 的 .NET。
