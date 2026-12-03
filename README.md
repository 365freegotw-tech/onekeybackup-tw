# OneKeyBackup TW 簡易版

官方網站：[keelungit.com/onekeybackup-tw](https://keelungit.com/onekeybackup-tw/)（使用說明、下載、常見問題）

Windows 開機前離線備份 C 槽、可保存多個時間點、隨時還原。

**D 槽可在 C 槽的同一顆硬碟，也可在另一顆硬碟。** Windows 7／10／11 的離線開機檔放在 `C:\OneKeyBackup\boot\`；備份映像、任務、結果與修復複本放在 D 槽。

作者：keelungIT。原創程式以 MIT 授權；隨附第三方元件依各自授權，詳見 `THIRD-PARTY-NOTICES`。

## 下載

從 [GitHub Releases](https://github.com/365freegotw-tech/onekeybackup-tw/releases) 下載主程式 zip（`OneKeyBackup-TW-simple-v0.1.0.zip`），解壓縮後執行 `OneKeyBackup.cmd`。完整使用說明、SHA256 校驗資訊與常見問題請見[官方網站](https://keelungit.com/onekeybackup-tw/)。

## 支援與實測

| 系統 | 磁碟與啟動方式 | 實測範圍 |
| --- | --- | --- |
| Windows 10／11 64 位元 | UEFI、GPT、C 與 D 為 NTFS | Win10 22H2 x64：第二顆硬碟 D 完成兩次備份、還原第一點、檔案 SHA256、還原後再備份；三個時間點皆通過。Win11 企業版 x64：同碟 D 與第二顆硬碟 D 皆完成安裝、三次一般開機、離線備份一點並回到 Windows。 |
| Windows 10 32 位元 | BIOS、MBR、C 與 D 為 NTFS | 本版在第二顆硬碟 D 完成安裝、中文選單、備份一點並回到 Windows；先前引擎完整備份與還原已通過。 |
| Windows 7 32 位元 | BIOS、MBR、C 與 D 為 NTFS | 本版新入口在 Win7 SP1／PowerShell 2 完成安裝、中文選單、備份一點並回到 Windows；先前引擎完整備份與還原已通過。 |
| Windows XP 32 位元 | BIOS、MBR、C 與 D 為 NTFS；C 槽標籤 `OKB_SYSTEM`、D 槽標籤 `OKB_DATA` | 先前引擎於 XP SP3 x86 完成兩輪備份、追加與還原；本版入口與英文版 XP 選單、備份提示及回到 Windows 通過。 |

實測均在虛擬機；未驗證所有實體硬體、磁碟控制器或韌體。

## 用法：三步

1. 先準備 NTFS 的 D 槽，確認可用空間與總容量至少為預估備份檔的 1.1 倍。只有 C 槽時，可先用 [PartitionTW](https://keelungit.com/partition-tw/) 建立 D 槽。XP 另需上述兩個磁碟標籤。
2. 解壓縮後雙擊 `OneKeyBackup.cmd`。首次執行會安裝離線環境與開機項，之後顯示 1 備份、2 還原、3 看時間點、4 結束。XP 會偵測 CP950：可用時顯示中文，英文版 XP 顯示英文。
3. 選擇動作並依畫面輸入確認，電腦會重新開機進行離線作業。XP 需在開機選單選 `OneKeyBackup TW XP32`，再依離線選單選擇動作；看完時間點選 4 回到 Windows。

**還原會覆蓋 C 槽現有內容。** 請確認顯示的時間點與編號，再輸入確認字串。備份與還原期間不要關機。

## 限制

- 64 位元只支援 UEFI／GPT；32 位元 Windows 7／10 與 XP 使用 BIOS／MBR 路徑。
- 只做開機前離線備份，不做 Windows 執行中的熱備份，也不製作 USB 開機碟。
- 必須有 D 槽；容量不足會擋下作業。預估值受資料可壓縮程度影響，無法保證所有資料型態都符合估算。
- x64 安裝要求原本的 WinRE 為 Enabled，且 C 槽未啟用 BitLocker。C 槽另須容納本機 WinRE 開機檔及 256 MB 緩衝空間；安裝時會檢查。
- 修改 BCD 前會 export 備份；完成後比對原本 Windows 預設項，異常時自動還原並停止。
- WinRE 版會排除 `C:\OneKeyBackup\boot\`，還原格式化 C 槽後，自動從 D 槽複本補回開機檔並重建 BCD ramdisk 路徑。不要刪除 `D:\OneKeyBackup\boot\`。
- XP 使用 BIOS／grub4dos：C 槽保存 `grldr` 與選單，D 槽保存 Linux 開機環境；本輪未重測 XP 跨硬碟。
- XP 的時間點查詢與還原索引選擇在重開機後的離線選單進行。
