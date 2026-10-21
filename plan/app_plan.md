# Grani APP 計劃（Flutter Android）

**版本：** 0.7
**最後更新：** 2026-10-21
**對應文件：** [esp32_plan.md](./esp32_plan.md)、通訊協定 [websocket-protocol.md](../docs/websocket-protocol.md) v2.2
**平台：** 僅支援 Android

> **v0.7**：對齊通訊協定 v2.2（熱點 `Grani`、檔位 35 / 50 / 70%、燈條彩色模式）；加入 Android 強制走 Wi-Fi；韌體已完成並驗收，APP 行為可以對照韌體內建的遙控頁（`192.168.4.1`）。
> v0.3–v0.6：改為單一搖桿（vy / w）、移除里程、對齊協定 v2.0 / v2.1（`stop`、`status.alert`、取消車頭車尾燈）。

---

## 一、畫面

| 畫面 | 內容 |
|------|------|
| 連線 | 引導手機連上車子熱點 `Grani`（開放、無密碼），再連 `ws://192.168.4.1:81`（IP 可手動修改）；連上後 ESP32 會立刻推送一次 `status` |
| 主控制 | 單一搖桿（上下 = 前進 / 後退 `vy`，左右 = 轉向 `w`，推的幅度就是速度）、1–3 檔位、緊急停止（送 `stop`） |
| 燈光 | 顏色選擇器、「彩色」開關（`rainbow`）、效果（常亮 / 呼吸 / 跑馬 / 閃爍）、速度 1–10、亮度 0–255 |
| 設定 | ESP32 IP、藍芽音頻配對入口（跳轉系統藍芽設定） |
| 狀態列（常駐主畫面頂部） | 連線狀態、電量百分比與電壓、低電量警告、目前檔位 |

---

## 二、操作邏輯

**移動**
- 搖桿輸出 `vy`（上推為正）、`w`（右推為正），範圍皆為 −1.0 ~ 1.0；**左右兩側換算全部由 ESP32 處理**（見 esp32_plan.md 第五節）
- 操控中每 50–100ms 送一次 `move`（同時當作心跳）；放開搖桿立即送一次 `vy: 0, w: 0`
- 閒置時每 500ms 送一次 `ping`；ESP32 超過 1 秒沒收到任何有效訊息、或 WebSocket 斷線，都會立即停車

**檔位**
- APP 只送檔位 1–3，實際速度由 ESP32 換算：推到底 35% / 50% / 70%，輕推從 35% 起跳（1 檔固定 35%）
- 換檔後 ESP32 會立刻推送 `status`；畫面上的檔位一律以 `status.gear` 為準（開機預設 1 檔）

**燈光**
- 每次調整立即發送 `underglow`，不需儲存按鈕；滑桿拖動時限制發送頻率（例如最多每 100ms 一次），避免塞爆連線
- 選「彩色」時送 `rainbow: true`（忽略 r / g / b）：常亮 = 彩虹循環、呼吸 = 邊呼吸邊換色、閃爍 = 每閃一次換色、跑馬 = 邊跑邊變色

**電量與警告**（依 `status.alert`）
- `low`（≤ 6.8V）：顯示低電量警告
- `cutoff`（≤ 6.4V）：顯示「電量過低，已停車」，搖桿停用；ESP32 要重新開機才會再接受移動（提醒使用者充電）

**連線**
- 斷線時顯示警告 banner，每 2 秒自動重連；重連成功後 ESP32 會立刻推送 `status`
- **Android 強制走 Wi-Fi**：車子熱點沒有網際網路，Android 可能自動切回別的 Wi-Fi，或把連線走行動數據而連不到 `192.168.4.1`。APP 要把網路綁到 Wi-Fi（例如 `wifi_iot` 的 `forceWifiUsage(true)`，或原生 `ConnectivityManager.bindProcessToNetwork`），並提示使用者在「此網路無法連上網際網路」時選「保持連線」

移動指令範例：

```json
{"cmd": "move", "vy": 0.8, "w": 0.0}
```

> 完整格式見 [websocket-protocol.md](../docs/websocket-protocol.md)。

---

## 三、建議套件

> 實作時再確認最新版本與相容性。

| 用途 | 套件 |
|------|------|
| WebSocket | `web_socket_channel` |
| 搖桿 | `flutter_joystick`（或自己用 `GestureDetector` 畫） |
| 顏色選擇 | `flutter_colorpicker` |
| 強制走 Wi-Fi | `wifi_iot` |

---

## 四、APP 目錄結構

```
app/                         ← Flutter 手機 APP（僅支援 Android）
├── android/                 ← Android 原生專案（flutter create 自動產生）
├── lib/
│   ├── main.dart            ← APP 進入點
│   ├── screens/             ← 各畫面（連線、主控制、燈光、設定）
│   ├── widgets/             ← 共用元件（搖桿、滑桿、狀態列等）
│   └── services/            ← 服務層（WebSocket 連線、心跳、status 解析）
├── test/                    ← 單元測試
├── pubspec.yaml             ← Flutter 套件依賴
└── .gitignore               ← 排除 build/ .dart_tool/ 等 Flutter 暫存檔
```

**建立方式：** 在 `app/` 目錄內執行 `flutter create . --platforms=android`，只建立 Android 平台，不產生 `ios/`、`macos/` 等多餘目錄。

---

## 五、開發步驟

> 對應 [esp32_plan.md](./esp32_plan.md) 第九節進度表的階段六。

1. 建立 Flutter 專案，**僅配置 Android**
2. WebSocket 服務：連線、心跳（move / ping）、斷線重連、`status` 解析、強制走 Wi-Fi
3. 主控制畫面：搖桿、1–3 檔、緊急停止
4. 狀態列：連線狀態、電量、低電量 / 停車警告、檔位
5. 燈光控制畫面
6. 連線與設定畫面
7. 實車測試：對照 [實作步驟.md](./實作步驟.md) 步驟 8 的驗收表（斷線停車、放開停車、停車鍵、檔位、燈條），行為要跟韌體遙控頁一致
