[keelungit.com/onekeybackup-tw](https://keelungit.com/onekeybackup-tw/)

# OneKeyBackup TW

在 Windows 開機前離線備份 C 槽。可保存多個時間點，並選擇要還原的時間點。

## 下載

從 [GitHub Release v0.2.0](https://github.com/365freegotw-tech/onekeybackup-tw/releases/tag/v0.2.0) 下載 `OneKeyBackup-TW-v0.2.0.zip`。解壓縮整個資料夾，執行 `OneKeyBackup.exe` 開啟視窗版，或執行 `OneKeyBackup.cmd` 使用簡易版。

## 系統需求

| 系統 | 視窗版 | 磁碟與啟動方式 |
| --- | --- | --- |
| Windows 10／11 64 位元 | 完整功能 | UEFI／GPT |
| Windows 10 32 位元、Windows 7 32 位元 | 需要 .NET Framework 4 | BIOS／MBR |
| Windows XP SP3 32 位元 | 需要 .NET Framework 4。視窗版只能查看時間點，備份和還原請使用 `OneKeyBackup.cmd`。 | BIOS／MBR，C 槽標籤為 `OKB_SYSTEM`，D 槽標籤為 `OKB_DATA` |

C 槽與 D 槽須為 NTFS。D 槽可與 C 槽位於同一顆硬碟，也可位於另一顆硬碟。請準備至少為預估備份檔 1.1 倍的可用空間與總容量。只有 C 槽時，可用 [PartitionTW](https://keelungit.com/partition-tw/) 建立 D 槽。

## 視窗版

1. 下載並解壓縮整個 ZIP，執行 `OneKeyBackup.exe`。
2. 首次使用先按「安裝離線環境」，依畫面提示完成安裝。
3. 按「備份（建立新時間點）」，輸入名稱，再按「確定備份」。
4. 還原時，先在清單選取時間點，再按「還原到選取的時間點」。核對名稱後勾選「我了解」，再按「確定還原」。

確認備份或還原後，電腦會重新開機執行離線作業。還原會覆蓋 C 槽現有內容。作業期間請保持電腦開機。

## 簡易版

雙擊 `OneKeyBackup.cmd`，首次執行會安裝離線環境與開機項。依選單選擇備份、還原、查看時間點或結束。還原時請核對時間點及編號，並輸入畫面要求的確認字串。

在 XP，請從開機選單選擇 `OneKeyBackup TW XP32`，再於離線選單選擇作業。查看時間點後可選 4 回到 Windows。選單依系統字碼顯示中文或英文。

## 使用條件

- 備份與還原在離線環境執行。
- 64 位元系統須啟用 WinRE，且 C 槽未啟用 BitLocker。C 槽須容納 WinRE 開機檔及 256 MB 緩衝空間。
- Windows 7／10／11 的離線開機檔位於 `C:\OneKeyBackup\boot\`。備份映像、作業結果及開機檔複本位於 D 槽，請保留 `D:\OneKeyBackup\boot\`。

## 授權

作者為 keelungIT。原創程式採 [MIT 授權](LICENSE)。第三方元件授權與對應原始碼見 [THIRD-PARTY-NOTICES](THIRD-PARTY-NOTICES)，隨附字型採 [SIL Open Font License 1.1](gui/FONT-LICENSE.txt)。
