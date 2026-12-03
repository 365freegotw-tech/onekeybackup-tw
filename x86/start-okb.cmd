@echo off
chcp 65001 >nul
title OneKeyBackup TW - Offline PoC
rem Initialize PnP only. No wpeinit / network initialization.
wpeutil UpdateBootInfo
X:\OKB\okb-offline.exe
