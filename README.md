# Grani

手機遙控 RC 車：ESP32 主控，手機透過 Wi-Fi WebSocket 操控，車上喇叭用藍芽播放音樂，車底有可控的 RGB 燈條。

## 目前進度

| 部分 | 狀態 |
|------|------|
| 硬體（電源、馬達、燈條、音頻） | ✅ 組裝完成，驗收通過（2026-10-21） |
| ESP32 韌體 | ✅ 完成，可用手機瀏覽器遙控 |
| Flutter APP | ✅ 完成（2026-10-25 定為最終版）；戶外實測等天氣好再做 |

## 技術棧

| 元件 | 技術 |
|------|------|
| 主控晶片 | ESP32 38-pin（ESP-WROOM-32），PlatformIO + Arduino |
| 手機 APP | Flutter（僅 Android） |
| 控制通訊 | Wi-Fi 熱點 + WebSocket（JSON） |
| 音樂播放 | 藍芽 A2DP（XY-BT-Mini + PAM8403，獨立於 ESP32） |
| 燈光 | WS2812B 燈條（FastLED） |
| 底盤 | 4WD 壓克力雙層底盤（TT 馬達 + 65mm 橡膠輪，坦克式轉向） |
| 電源 | 18650 × 4（2S2P）+ 2S 均衡保護板 + USB-C 充電板 |

## 快速開始

1. **燒錄**：KCD1 開關關掉 → USB 接 ESP32 → PlatformIO 上傳 `firmware/`（失敗就按住 BOOT）→ 拔掉 USB
2. **開車**：KCD1 打開 → 手機連 Wi-Fi `Grani` → 瀏覽器開 `192.168.4.1`
3. 按住方向鍵前進 / 後退 / 轉彎，放開就停；可切 1–3 檔、換燈條顏色和效果
4. **聽音樂**：手機藍芽配對車上的藍芽模組
5. **充電**：KCD1 關掉，USB-C 插車子側邊的充電板（紅燈充電、綠燈充飽）

> 燒錄時不要讓電池和 USB 同時供電：一定先關 KCD1 再插 USB。

## 目錄結構

```
Grani/
├── firmware/                        ← ESP32 韌體（PlatformIO 專案）
│   ├── src/
│   │   ├── main.cpp                 ← 正式韌體：熱點、WebSocket 控制、馬達、電量、燈條
│   │   └── control_page.h           ← 備用手機遙控頁（瀏覽器開，不用裝 APP）
│   ├── bench/
│   │   └── step6_7_test.cpp         ← 逐顆馬達測試程式（不會被編譯，診斷時暫時換上）
│   └── platformio.ini               ← 板型、函式庫（FastLED 固定 3.7.8）
│
├── app/                             ← Flutter 手機 APP（僅 Android、直式）
│   ├── lib/
│   │   ├── models/                  ← 協定格式（搖桿換算、指令、狀態解析）
│   │   ├── services/                ← 連線與心跳、音樂播放、設定儲存、綁定 Wi-Fi
│   │   ├── screens/                 ← 主畫面（單頁）
│   │   └── widgets/                 ← 狀態列、駕駛區、燈光區、音樂區
│   └── test/                        ← 單元測試
│
├── plan/
│   ├── esp32_plan.md                ← 設計規格：零件、電源、底盤與控制邏輯、腳位、韌體設定、進度
│   ├── app_plan.md                  ← Flutter APP 規劃：畫面、操作邏輯
│   ├── 實作步驟.md                  ← 裝車步驟、驗收測試、常見問題
│   └── images/                      ← 接線圖、配置圖、ESP32 腳位圖
│
├── docs/
│   └── websocket-protocol.md        ← WebSocket 通訊協定（韌體與 APP 共同規格）
│
├── AGENTS.md                        ← AI agent 專案說明（硬體重點、腳位、已知問題）
└── README.md                        ← 本文件
```

## 文件導航

| 想知道… | 看這份 |
|--------|-------|
| 零件、電源怎麼設計、腳位、韌體設定、為什麼這樣做 | [esp32_plan.md](./plan/esp32_plan.md) |
| 怎麼組裝、怎麼量測、驗收、出問題怎麼辦 | [實作步驟.md](./plan/實作步驟.md) |
| APP 要做哪些畫面、怎麼操作 | [app_plan.md](./plan/app_plan.md) |
| APP 和 ESP32 之間傳什麼訊息 | [websocket-protocol.md](./docs/websocket-protocol.md) |
