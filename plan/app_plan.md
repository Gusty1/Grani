# Grani APP 計劃（Flutter Android）

**版本：** 0.1
**最後更新：** 2026-04-07
**對應主計劃：** [esp32_plan.md](./esp32_plan.md)
**平台：** 僅支援 Android

---

## 一、Flutter APP 功能規劃

### 主要畫面

- **連線畫面**：輸入/掃描 ESP32 的 IP 位址，建立 WebSocket 連線
- **主控制畫面**：方向搖桿（虛擬搖桿）、油門滑桿、1–3 檔位選擇、緊急停止按鈕
- **燈光控制畫面**：
  - 頭燈 / 尾燈：顏色選擇器（Color Picker）+ 亮度滑桿
  - 底部燈條：顏色選擇器 + 效果選單（常亮/呼吸/跑馬/閃爍）+ 速度/亮度滑桿
- **設定畫面**：Wi-Fi 連線設定、藍芽音頻裝置配對入口（跳轉系統藍芽設定）
- **狀態列**（常駐於主畫面頂部）：
  - 連線狀態（Wi-Fi 圖示）
  - 電池電量百分比
  - 目前檔位顯示
  - 累積里程

### 操作邏輯

- 搖桿輸出 x/y 向量，轉換為左右馬達獨立 PWM 指令（差速控制）
- 檔位 1：最高速度限制 40% PWM
- 檔位 2：最高速度限制 70% PWM
- 檔位 3：最高速度限制 100% PWM（全速）
- 檔位調整後立即發送新的速度上限至 ESP32
- 燈光控制每次調整立即發送，不需儲存按鈕
- 斷線時 APP 顯示警告，ESP32 偵測到連線中斷後自動停車

---

## 二、APP 目錄結構

```
app/                         ← Flutter 手機 APP（僅支援 Android）
├── android/                 ← Android 原生專案（flutter create 自動產生）
├── lib/
│   ├── main.dart            ← APP 進入點
│   ├── screens/             ← 各畫面（連線、主控制、燈光、設定）
│   ├── widgets/             ← 共用元件（搖桿、滑桿、狀態列等）
│   └── services/            ← 服務層（WebSocket 連線、心跳管理）
├── test/                    ← 單元測試
├── pubspec.yaml             ← Flutter 套件依賴
└── .gitignore               ← 排除 build/ .dart_tool/ .flutter-plugins 等暫存檔
                                （與根目錄的 .gitignore 不同，這層專門處理 Flutter 產生的檔案）
```

**建立方式：** 在 `app/` 目錄內執行 `flutter create . --platforms=android`，明確指定只建立 Android 平台，不產生 `ios/` 和 `macos/` 等多餘目錄。

---

## 三、執行階段：Flutter APP 開發

> 對應主計劃 [esp32_plan.md](./esp32_plan.md) 整體執行階段六。

- 建立 Flutter 專案，**僅配置 Android 環境**（不支援 iOS）
- 實作 WebSocket 連線管理（含心跳、斷線重連、斷線警告）
- 開發主控制畫面（搖桿、油門滑桿、1–3 檔位切換）
- 開發燈光控制畫面（頭尾燈、底部燈條）
- 開發狀態列（連線狀態、電量百分比、檔位、累積里程）
- 開發連線與設定畫面
