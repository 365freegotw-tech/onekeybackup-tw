[keelungit.com/onekeybackup-tw](https://keelungit.com/onekeybackup-tw/)

# OneKeyBackup TW 視窗版

使用方式與系統需求見 [OneKeyBackup TW 說明](../README.md)。入口為根目錄的 `OneKeyBackup.exe`，載入同資料夾下的 `gui/OneKeyBackup.GUI.exe`。

視窗會顯示磁碟空間、備份時間點及作業結果。使用者輸入的時間點名稱存於 D 槽的 `OneKeyBackup/manifests`，建立時間顯示為台北時間。XP 的視窗可查看既有時間點。備份和還原由 `OneKeyBackup.cmd` 進入離線選單。

前端採 .NET Framework 4。以 `build.ps1 -ReferencePath <參考組件目錄>` 搭配 Microsoft .NET Framework 4.0 參考組件編譯。以 `build-launcher.sh` 和 MinGW 建置原生啟動器，目標為 PE subsystem 5.1。

前端載入隨附的繁體中文字型 OKBTW UI。字型源自 Noto Sans TC 400，授權見 [FONT-LICENSE.txt](FONT-LICENSE.txt)，來源與建置步驟見 `build-font.py`。
