# Grani

手機遙控 RC 車專案。ESP32 主控，Flutter Android APP 透過 Wi-Fi WebSocket 操控，並支援藍芽 A2DP 音樂播放。

## 技術棧

| 元件 | 技術 |
|------|------|
| 主控晶片 | ESP32（PlatformIO） |
| 手機 APP | Flutter（僅 Android） |
| 控制通訊 | Wi-Fi WebSocket |
| 音樂播放 | 藍芽 A2DP |
| 底盤 | 現成 4WD 越野底盤套件 |

## 目錄結構

```
Grani/
├── firmware/                        ← ESP32 韌體（PlatformIO 專案）
│   ├── src/
│   │   └── main.cpp                 ← 韌體主程式入口
│   ├── platformio.ini               ← PlatformIO 專案設定（板型、函式庫依賴）
│   └── .gitignore                   ← 排除 .pio/ build/ 等 PlatformIO 暫存目錄
│
├── app/                             ← Flutter 手機 APP（僅支援 Android）
│   └── .gitignore                   ← 排除 build/ .dart_tool/ 等 Flutter 暫存檔
│
├── plan/                            ← 專案計劃文件
│   ├── README.md                    ← 計劃文件索引
│   ├── esp32_plan.md                ← ESP32 韌體 & 硬體計劃（零件清單、電源設計、執行階段）
│   └── app_plan.md                  ← Flutter Android APP 計劃（畫面規劃、操作邏輯）
│
├── docs/
│   └── websocket-protocol.md        ← WebSocket 通訊協定規格（APP 與 ESP32 共同參照）
│
├── .gitignore                       ← 根目錄 gitignore（OS、編輯器暫存檔）
└── README.md                        ← 本文件
```

## 文件導航

- [計劃索引](./plan/README.md)
  - [ESP32 硬體 & 韌體計劃](./plan/esp32_plan.md)
  - [Flutter APP 計劃](./plan/app_plan.md)
- [WebSocket 通訊協定](./docs/websocket-protocol.md)
