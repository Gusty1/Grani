#include <Arduino.h>
#include <ArduinoJson.h>
#include <FastLED.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <WiFi.h>
#include <esp_system.h>

#include "control_page.h"

// Grani 正式韌體：Wi-Fi 熱點 + WebSocket 控制，協定見 docs/websocket-protocol.md
// 燒錄：KCD1 關 → 插 USB 燒錄 → 拔 USB → 開 KCD1
// 只插 USB 時讀到的電壓很低，會判定「電量過低」不讓馬達動，這是正常的

// ---------- 連線 ----------

// ponytail: 開放熱點，範圍內任何人都連得上；要防別人亂連時改成 WiFi.softAP(AP_SSID, 密碼)
constexpr char AP_SSID[] = "Grani";
constexpr uint16_t HTTP_PORT = 80;  // 簡易遙控頁（control_page.h）
constexpr uint16_t WS_PORT = 81;
constexpr uint32_t HEARTBEAT_TIMEOUT_MS = 1000;
constexpr uint32_t STATUS_INTERVAL_MS = 2000;

// ---------- 馬達 ----------

struct Motor {
    uint8_t in1;
    uint8_t in2;
    bool invert;  // 左右鏡像安裝，右側兩顆實測轉反（2026-10-20）
    bool isLeft;
};

const Motor MOTORS[] = {
    {25, 26, false, true},  // FL：DRV8833 #1 IN1/IN2，第 9 / 10 腳
    {27, 13, true, false},  // FR：DRV8833 #1 IN3/IN4，第 11 / 15 腳
    {32, 33, false, true},  // RL：DRV8833 #2 IN1/IN2，第 7 / 8 腳
    {16, 17, true, false},  // RR：DRV8833 #2 IN3/IN4，第 27 / 28 腳
};
constexpr int MOTOR_COUNT = sizeof(MOTORS) / sizeof(MOTORS[0]);

constexpr uint32_t PWM_FREQ_HZ = 20000;  // 20kHz，聽不到 PWM 叫聲
constexpr uint8_t PWM_BITS = 8;
constexpr int PWM_MAX = 255;

constexpr int percentToDuty(int percent) { return PWM_MAX * percent / 100; }

constexpr int MIN_DUTY = percentToDuty(35);  // 搖桿一推就從這裡起跳（實測 35% 會轉）
constexpr int GEAR_COUNT = 3;
// 各檔推到底的 PWM（使用者 2026-10-21 指定）；一檔 = 最低速，所以一檔固定 35%
// 70% × 8.4V ≈ 5.9V，TT 馬達額定 3–6V
constexpr int GEAR_MAX_DUTY[GEAR_COUNT] = {percentToDuty(35), percentToDuty(50), percentToDuty(70)};
constexpr int DEFAULT_GEAR = 1;
constexpr float TURN_SCALE = 0.4f;  // 原地轉時輪胎拖地、電流大；0.6 實車太猛，2026-10-21 調成 0.4
constexpr float DEADZONE = 0.05f;
constexpr uint32_t RAMP_TICK_MS = 10;
constexpr float RAMP_STEP = 1.0f / 30;  // 每 10ms 最多變 1/30：0 → 全速約 0.3 秒（soft start）

struct SideSpeeds {
    float left;
    float right;
};

constexpr float clampUnit(float v) { return v > 1.0f ? 1.0f : (v < -1.0f ? -1.0f : v); }
constexpr float absf(float v) { return v < 0 ? -v : v; }

// 坦克式轉向：vy 前進為正、w 右轉為正，各 −1..1 → 左右兩側速度 −1..1
constexpr SideSpeeds mixSkidSteer(float vy, float w) {
    const float forward = clampUnit(vy);
    const float turn = clampUnit(w) * TURN_SCALE;
    const float left = forward + turn;
    const float right = forward - turn;
    const float peak = absf(left) > absf(right) ? absf(left) : absf(right);
    return peak > 1.0f ? SideSpeeds{left / peak, right / peak} : SideSpeeds{left, right};
}

// 內側輪算出來的 duty 低於最低速的 90% 才停：差一點點（幾乎直推）還是當直走
constexpr float INNER_STOP_RATIO = 0.9f;

// 側邊速度 −1..1 → PWM duty；peak = 左右兩側較大的那個（外側輪）
// - 外側輪：非零時從 MIN_DUTY 起跳，推到底 = 該檔上限
// - 內側輪：按比例減速；低於 MIN_DUTY 馬達本來就推不動，直接停住讓車子轉彎
//   （1 檔上限 = 最低速、沒有中間值，斜推時內側輪一定停）
constexpr int sideDuty(float side, float peak, int gearMaxDuty) {
    if (peak < DEADZONE || absf(side) < DEADZONE) {
        return 0;
    }
    const float outerDuty = MIN_DUTY + (gearMaxDuty - MIN_DUTY) * peak;
    const float duty = outerDuty * absf(side) / peak;
    if (duty < MIN_DUTY * INNER_STOP_RATIO) {
        return 0;
    }
    const int rounded = static_cast<int>(duty + 0.5f) < MIN_DUTY ? MIN_DUTY : static_cast<int>(duty + 0.5f);
    return side > 0 ? rounded : -rounded;
}

constexpr SideSpeeds DIAGONAL_PUSH = mixSkidSteer(0.7f, 0.7f);  // 斜推右前方
constexpr SideSpeeds GENTLE_CURVE = mixSkidSteer(1.0f, 0.3f);   // 往前、稍微右轉

// 編譯時自我檢查：轉向和速度換算寫錯會直接編譯失敗
static_assert(mixSkidSteer(1, 0).left == 1 && mixSkidSteer(1, 0).right == 1, "前進：左右全速");
static_assert(mixSkidSteer(0, 1).left > 0 && mixSkidSteer(0, 1).right < 0, "右轉：左輪前進、右輪後退");
static_assert(mixSkidSteer(0, -1).left < 0 && mixSkidSteer(0, -1).right > 0, "左轉：左輪後退、右輪前進");
static_assert(mixSkidSteer(1, 1).left == 1 && mixSkidSteer(1, 1).right > 0, "邊走邊轉：不超過全速");
static_assert(sideDuty(0.0f, 0.0f, GEAR_MAX_DUTY[2]) == 0, "放開搖桿 = 停");
static_assert(sideDuty(0.1f, 0.1f, GEAR_MAX_DUTY[2]) >= MIN_DUTY, "輕推就從最低速起跳");
static_assert(sideDuty(1.0f, 1.0f, GEAR_MAX_DUTY[0]) == GEAR_MAX_DUTY[0], "推到底 = 檔位上限");
static_assert(sideDuty(-1.0f, 1.0f, GEAR_MAX_DUTY[2]) == -GEAR_MAX_DUTY[2], "後退推到底");
static_assert(sideDuty(DIAGONAL_PUSH.left, DIAGONAL_PUSH.left, GEAR_MAX_DUTY[0]) == MIN_DUTY, "1 檔斜推：外側輪照常跑");
static_assert(sideDuty(DIAGONAL_PUSH.right, DIAGONAL_PUSH.left, GEAR_MAX_DUTY[0]) == 0, "1 檔斜推：內側輪停住才轉得了彎");
static_assert(sideDuty(GENTLE_CURVE.right, GENTLE_CURVE.left, GEAR_MAX_DUTY[2]) > MIN_DUTY &&
                  sideDuty(GENTLE_CURVE.right, GENTLE_CURVE.left, GEAR_MAX_DUTY[2]) < GEAR_MAX_DUTY[2],
              "3 檔小彎：內側輪減速但還在轉");

// ---------- 電池 ----------

constexpr uint8_t BATTERY_PIN = 34;           // 第 5 腳，30k / 10k 分壓
constexpr float DIVIDER_RATIO = 4.0f;
constexpr float BATTERY_CALIBRATION = 0.995f;  // 電表 ÷ 讀數：2026-10-21 電池下實測（舊值 0.91 時電表 8.06V、讀數 7.37V）
constexpr int ADC_SAMPLES = 16;
constexpr uint32_t BATTERY_SAMPLE_MS = 200;
constexpr float BATTERY_SMOOTHING = 0.07f;    // 指數移動平均約 3 秒，馬達起步壓降不會誤判
constexpr float EMPTY_VOLTS = 6.4f;           // 0%，也是停馬達的電壓（每串 3.2V）
constexpr float FULL_VOLTS = 8.4f;
constexpr float LOW_VOLTS = 6.8f;
constexpr float LOW_CLEAR_VOLTS = 6.9f;       // 回升超過才解除低電量，避免警告一直跳

enum class Alert { None, Low, Cutoff };

constexpr int batteryPercent(float volts) {
    return volts <= EMPTY_VOLTS  ? 0
           : volts >= FULL_VOLTS ? 100
                                 : static_cast<int>((volts - EMPTY_VOLTS) / (FULL_VOLTS - EMPTY_VOLTS) * 100 + 0.5f);
}

// cutoff 鎖住到重開機：停車後電壓會回升，不能因此又能開
constexpr Alert nextAlert(Alert current, float volts) {
    return (current == Alert::Cutoff || volts <= EMPTY_VOLTS)  ? Alert::Cutoff
           : volts <= LOW_VOLTS                                 ? Alert::Low
           : (current == Alert::Low && volts < LOW_CLEAR_VOLTS) ? Alert::Low
                                                                : Alert::None;
}

static_assert(batteryPercent(8.4f) == 100 && batteryPercent(7.4f) == 50 && batteryPercent(6.0f) == 0, "電量換算");
static_assert(nextAlert(Alert::None, 6.8f) == Alert::Low, "6.8V 低電量");
static_assert(nextAlert(Alert::Low, 6.85f) == Alert::Low, "回升不到 6.9V 維持低電量");
static_assert(nextAlert(Alert::Cutoff, 8.0f) == Alert::Cutoff, "cutoff 鎖住");

// ---------- 燈條 ----------

constexpr uint8_t STRIP_PIN = 19;  // 第 31 腳
constexpr int STRIP_LENGTH = 60;
constexpr uint32_t LED_MAX_MILLIAMPS = 1500;  // 降壓 A 約 2A，留餘裕
constexpr uint32_t LED_FRAME_MS = 20;
constexpr uint8_t SPEED_TO_RATE = 6;      // 效果速度 1–10 → 每分鐘呼吸次數 / 每秒跑馬顆數
constexpr uint32_t BLINK_BASE_MS = 1000;  // 閃爍：速度 1 = 亮 1 秒、暗 1 秒
constexpr uint32_t RAINBOW_HUE_MS = 40;   // 彩色：色相每 40ms 前進「速度」格（速度 5 約 2 秒轉一圈）
constexpr uint8_t RAINBOW_SPREAD = 256 / STRIP_LENGTH;  // 彩色流動：整條剛好一圈彩虹
constexpr uint8_t BLINK_HUE_STEP = 48;    // 彩色閃爍：每閃一次換一個顏色
constexpr uint32_t FLOW_STEP_MS = 20;     // 流動：光帶每 20ms 前進「速度」格
constexpr uint8_t FLOW_WAVE_SPACING = 16; // 流動：每顆燈相差 16 格 → 一道光帶約 16 顆，整條約 4 道
constexpr uint8_t FLOW_MIN_LEVEL = 10;    // 流動：光帶之間最暗的亮度（0–255）

enum class Effect { Solid, Breathe, Chase, Blink, Flow };

// ---------- 狀態 ----------

struct DriveState {
    float targetLeft = 0;
    float targetRight = 0;
    float left = 0;
    float right = 0;
    int gear = DEFAULT_GEAR;
};

struct GlowState {
    CRGB color = CRGB::Black;
    uint8_t brightness = 128;
    Effect effect = Effect::Solid;
    uint8_t speed = 5;
    bool rainbow = false;  // true = 不用 color，顏色自動輪流變換
};

DriveState drive;
GlowState glow;
float batteryVolts = 0;
bool hasBatteryReading = false;
Alert alert = Alert::None;
uint32_t lastMessageMs = 0;
CRGB strip[STRIP_LENGTH];
WebServer httpServer(HTTP_PORT);
WebSocketsServer webSocket(WS_PORT);

// ---------- 馬達輸出 ----------

// duty：−255（後退）到 255（前進）。DRV8833 慢衰減：一腳全開、另一腳反向 PWM
// （快衰減在 20kHz 下馬達只會嗡嗡叫，見 AGENTS.md Known Issues）
void writeMotor(int index, int duty) {
    if (MOTORS[index].invert) {
        duty = -duty;
    }
    const int in1Channel = index * 2;
    const int in2Channel = index * 2 + 1;
    const int magnitude = min(abs(duty), PWM_MAX);
    if (magnitude == 0) {
        ledcWrite(in1Channel, 0);  // 兩腳都低 = 滑行
        ledcWrite(in2Channel, 0);
    } else if (duty > 0) {
        ledcWrite(in1Channel, PWM_MAX);
        ledcWrite(in2Channel, PWM_MAX - magnitude);
    } else {
        ledcWrite(in1Channel, PWM_MAX - magnitude);
        ledcWrite(in2Channel, PWM_MAX);
    }
}

void applyDrive() {
    const int gearMax = GEAR_MAX_DUTY[drive.gear - 1];
    const float peak = absf(drive.left) > absf(drive.right) ? absf(drive.left) : absf(drive.right);
    const int leftDuty = sideDuty(drive.left, peak, gearMax);
    const int rightDuty = sideDuty(drive.right, peak, gearMax);
    for (int i = 0; i < MOTOR_COUNT; i++) {
        writeMotor(i, MOTORS[i].isLeft ? leftDuty : rightDuty);
    }
}

// 立即停車，不經過減速
void stopNow() {
    drive.targetLeft = drive.targetRight = drive.left = drive.right = 0;
    applyDrive();
}

void setupMotors() {
    for (int i = 0; i < MOTOR_COUNT; i++) {
        ledcSetup(i * 2, PWM_FREQ_HZ, PWM_BITS);
        ledcSetup(i * 2 + 1, PWM_FREQ_HZ, PWM_BITS);
        ledcAttachPin(MOTORS[i].in1, i * 2);
        ledcAttachPin(MOTORS[i].in2, i * 2 + 1);
    }
    stopNow();
}

bool isMoving() {
    return drive.left != 0 || drive.right != 0 || drive.targetLeft != 0 || drive.targetRight != 0;
}

float rampToward(float current, float target) {
    const float diff = target - current;
    if (diff > RAMP_STEP) {
        return current + RAMP_STEP;
    }
    if (diff < -RAMP_STEP) {
        return current - RAMP_STEP;
    }
    return target;
}

void updateDrive() {
    static uint32_t lastTickMs = 0;
    const uint32_t now = millis();
    if (now - lastTickMs < RAMP_TICK_MS) {
        return;
    }
    lastTickMs = now;
    if (isMoving() && now - lastMessageMs > HEARTBEAT_TIMEOUT_MS) {
        Serial.println("超過 1 秒沒收到訊息，停車");
        stopNow();
        return;
    }
    drive.left = rampToward(drive.left, drive.targetLeft);
    drive.right = rampToward(drive.right, drive.targetRight);
    applyDrive();
}

// ---------- 狀態回傳 ----------

const char* alertName(Alert value) {
    switch (value) {
        case Alert::Low:
            return "low";
        case Alert::Cutoff:
            return "cutoff";
        default:
            return "none";
    }
}

String statusJson() {
    JsonDocument doc;
    doc["cmd"] = "status";
    doc["battery"] = batteryPercent(batteryVolts);
    doc["voltage"] = round(batteryVolts * 100.0) / 100.0;
    doc["alert"] = alertName(alert);
    doc["gear"] = drive.gear;
    String json;
    serializeJson(doc, json);
    return json;
}

void sendStatus(uint8_t client) {
    String json = statusJson();
    webSocket.sendTXT(client, json);
}

void broadcastStatus() {
    String json = statusJson();
    webSocket.broadcastTXT(json);
}

void updateStatusBroadcast() {
    static uint32_t lastSentMs = 0;
    if (millis() - lastSentMs < STATUS_INTERVAL_MS) {
        return;
    }
    lastSentMs = millis();
    broadcastStatus();
}

// ---------- 電池監測 ----------

float readBatteryVolts() {
    uint32_t sumMv = 0;
    for (int i = 0; i < ADC_SAMPLES; i++) {
        sumMv += analogReadMilliVolts(BATTERY_PIN);
    }
    return sumMv / static_cast<float>(ADC_SAMPLES) / 1000.0f * DIVIDER_RATIO * BATTERY_CALIBRATION;
}

void updateBattery() {
    static uint32_t lastSampleMs = 0;
    const uint32_t now = millis();
    if (hasBatteryReading && now - lastSampleMs < BATTERY_SAMPLE_MS) {
        return;
    }
    lastSampleMs = now;
    const float sample = readBatteryVolts();
    batteryVolts = hasBatteryReading ? batteryVolts + (sample - batteryVolts) * BATTERY_SMOOTHING : sample;
    hasBatteryReading = true;

    const Alert next = nextAlert(alert, batteryVolts);
    if (next == alert) {
        return;
    }
    alert = next;
    Serial.printf("電量狀態：%s（%.2fV）\n", alertName(alert), batteryVolts);
    if (alert == Alert::Cutoff) {
        stopNow();
    }
    broadcastStatus();
}

// ---------- 指令（回傳 true = 有效訊息，算心跳） ----------

bool handleMove(const JsonDocument& doc) {
    if (alert == Alert::Cutoff) {
        return true;  // 電量過低：收下但不動
    }
    const SideSpeeds speeds = mixSkidSteer(doc["vy"] | 0.0f, doc["w"] | 0.0f);
    drive.targetLeft = speeds.left;
    drive.targetRight = speeds.right;
    return true;
}

bool handleGear(const JsonDocument& doc) {
    if (!doc["value"].is<int>()) {
        return false;
    }
    drive.gear = constrain(doc["value"].as<int>(), 1, GEAR_COUNT);
    broadcastStatus();
    return true;
}

bool parseEffect(const char* name, Effect& effect) {
    if (strcmp(name, "solid") == 0) {
        effect = Effect::Solid;
    } else if (strcmp(name, "breathe") == 0) {
        effect = Effect::Breathe;
    } else if (strcmp(name, "chase") == 0) {
        effect = Effect::Chase;
    } else if (strcmp(name, "blink") == 0) {
        effect = Effect::Blink;
    } else if (strcmp(name, "flow") == 0) {
        effect = Effect::Flow;
    } else {
        return false;
    }
    return true;
}

bool handleUnderglow(const JsonDocument& doc) {
    Effect effect = Effect::Solid;
    if (!parseEffect(doc["effect"] | "solid", effect)) {
        return false;
    }
    glow.color = CRGB(constrain(doc["r"] | 0, 0, 255), constrain(doc["g"] | 0, 0, 255), constrain(doc["b"] | 0, 0, 255));
    glow.brightness = constrain(doc["brightness"] | 128, 0, 255);
    glow.effect = effect;
    glow.speed = constrain(doc["speed"] | 5, 1, 10);
    glow.rainbow = doc["rainbow"] | false;
    return true;
}

bool handleCommand(uint8_t client, const JsonDocument& doc) {
    const char* cmd = doc["cmd"] | "";
    if (strcmp(cmd, "move") == 0) {
        return handleMove(doc);
    }
    if (strcmp(cmd, "stop") == 0) {
        stopNow();
        return true;
    }
    if (strcmp(cmd, "gear") == 0) {
        return handleGear(doc);
    }
    if (strcmp(cmd, "underglow") == 0) {
        return handleUnderglow(doc);
    }
    if (strcmp(cmd, "ping") == 0) {
        webSocket.sendTXT(client, "{\"cmd\":\"pong\"}");
        return true;
    }
    return false;  // 未知指令：忽略，不算心跳
}

void onWebSocketEvent(uint8_t client, WStype_t type, uint8_t* payload, size_t length) {
    switch (type) {
        case WStype_CONNECTED:
            Serial.printf("手機 %u 連線\n", client);
            sendStatus(client);
            break;
        case WStype_DISCONNECTED:
            Serial.printf("手機 %u 斷線，停車\n", client);
            stopNow();
            break;
        case WStype_TEXT: {
            JsonDocument doc;
            if (deserializeJson(doc, payload, length)) {
                return;  // JSON 壞掉：忽略，不算心跳
            }
            if (handleCommand(client, doc)) {
                lastMessageMs = millis();
            }
            break;
        }
        default:
            break;
    }
}

// ---------- 燈條效果 ----------

// 彩色模式用色相輪流變換，否則用 APP 選的顏色
CRGB effectColor(uint8_t hue) {
    return glow.rainbow ? CRGB(CHSV(hue, 255, 255)) : glow.color;
}

// 流動：亮暗光帶沿車身移動；彩色時整條彩虹跟著流動
void renderFlow(uint32_t now, uint8_t hue) {
    if (glow.rainbow) {
        fill_rainbow(strip, STRIP_LENGTH, hue, RAINBOW_SPREAD);
        return;
    }
    const uint8_t phase = static_cast<uint8_t>(now / FLOW_STEP_MS * glow.speed);
    for (int i = 0; i < STRIP_LENGTH; i++) {
        const uint8_t wave = sin8(static_cast<uint8_t>(i * FLOW_WAVE_SPACING - phase));
        CRGB pixel = glow.color;
        pixel.nscale8_video(qadd8(scale8(wave, 255 - FLOW_MIN_LEVEL), FLOW_MIN_LEVEL));
        strip[i] = pixel;
    }
}

void renderUnderglow() {
    static uint32_t lastFrameMs = 0;
    const uint32_t now = millis();
    if (now - lastFrameMs < LED_FRAME_MS) {
        return;
    }
    lastFrameMs = now;

    const uint8_t rate = glow.speed * SPEED_TO_RATE;
    const uint8_t hue = static_cast<uint8_t>(now / RAINBOW_HUE_MS * glow.speed);
    switch (glow.effect) {
        case Effect::Solid:
            fill_solid(strip, STRIP_LENGTH, effectColor(hue));  // 彩色：整條同一色、慢慢換色
            break;
        case Effect::Breathe: {
            CRGB dimmed = effectColor(hue);
            dimmed.nscale8_video(beatsin8(rate, 16, 255));
            fill_solid(strip, STRIP_LENGTH, dimmed);
            break;
        }
        case Effect::Chase:
            fadeToBlackBy(strip, STRIP_LENGTH, 40);
            strip[now / (1000 / rate) % STRIP_LENGTH] = effectColor(hue);
            break;
        case Effect::Blink: {
            const uint32_t phase = now / (BLINK_BASE_MS / glow.speed);
            const CRGB onColor = effectColor(static_cast<uint8_t>(phase / 2 * BLINK_HUE_STEP));
            fill_solid(strip, STRIP_LENGTH, phase % 2 == 0 ? onColor : CRGB(CRGB::Black));
            break;
        }
        case Effect::Flow:
            renderFlow(now, hue);
            break;
    }
    FastLED.setBrightness(glow.brightness);
    FastLED.show();
}

// ---------- 開機 ----------

void startAccessPoint() {
    if (!WiFi.softAP(AP_SSID)) {
        Serial.println("Wi-Fi 熱點開啟失敗");
        return;
    }
    Serial.printf("Wi-Fi 熱點：%s，遙控頁：http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
}

void setup() {
    setupMotors();  // 先讓馬達腳位確定輸出 0
    Serial.begin(115200);
    delay(500);
    Serial.println();
    Serial.println("=== Grani ===");
    if (esp_reset_reason() == ESP_RST_BROWNOUT) {
        Serial.println("上次是電壓不足重開機：檢查降壓 B 的 5V 和電池電壓");
    }

    FastLED.addLeds<WS2812B, STRIP_PIN, GRB>(strip, STRIP_LENGTH);
    FastLED.setMaxPowerInVoltsAndMilliamps(5, LED_MAX_MILLIAMPS);
    FastLED.clear(true);

    startAccessPoint();
    webSocket.begin();
    webSocket.onEvent(onWebSocketEvent);
    httpServer.on("/", [] { httpServer.send_P(200, "text/html; charset=utf-8", CONTROL_PAGE); });
    httpServer.begin();

    updateBattery();
    Serial.printf("電池 %.2fV（%d%%）\n", batteryVolts, batteryPercent(batteryVolts));
}

void loop() {
    webSocket.loop();
    httpServer.handleClient();
    updateBattery();
    updateDrive();
    renderUnderglow();
    updateStatusBroadcast();
}
