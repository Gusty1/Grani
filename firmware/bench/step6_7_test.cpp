#include <Arduino.h>
#include <FastLED.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_system.h>

// 裝車步驟 6–7 測試（電池供電），接線見 plan/實作步驟.md
// 這個檔案不會被編譯；要逐顆診斷馬達時，暫時把它複製成 src/main.cpp 再燒錄，測完換回正式程式
// 用法：KCD1 關 → 插 USB 燒錄 → 拔 USB → 開 KCD1 → 手機連 Grani-Test → 瀏覽器開 192.168.4.1
// 每個按鈕只跑幾秒就自動停；要緊急停車直接關 KCD1

constexpr char AP_SSID[] = "Grani-Test";

// 馬達：順序固定 FL、FR、RL、RR；invert 測完哪顆轉反就改成 true 再燒一次
struct Motor {
    const char* name;
    uint8_t in1;
    uint8_t in2;
    bool invert;
};

const Motor MOTORS[] = {
    {"FL 左前", 25, 26, false},  // DRV8833 #1 IN1/IN2，第 9 / 10 腳
    {"FR 右前", 27, 13, true},   // DRV8833 #1 IN3/IN4，第 11 / 15 腳（2026-10-20 實測轉反）
    {"RL 左後", 32, 33, false},  // DRV8833 #2 IN1/IN2，第 7 / 8 腳
    {"RR 右後", 16, 17, true},   // DRV8833 #2 IN3/IN4，第 27 / 28 腳（2026-10-20 實測轉反）
};
constexpr int MOTOR_COUNT = sizeof(MOTORS) / sizeof(MOTORS[0]);

constexpr uint32_t PWM_FREQ_HZ = 20000;  // 20kHz，馬達不會發出高頻叫聲
constexpr uint8_t PWM_BITS = 8;          // duty 0–255
constexpr int PWM_MAX = 255;
constexpr int DEFAULT_PERCENT = 50;      // 網頁可選 35 / 50 / 70%
constexpr int MIN_PERCENT = 20;
constexpr int MAX_PERCENT = 70;          // 8.4V × 70% ≈ 5.9V，TT 馬達額定 3–6V
constexpr int RAMP_STEPS = 20;
constexpr uint32_t RAMP_MS = 400;        // 慢慢加速 / 減速，避免起步電流太大
constexpr uint32_t RUN_MS = 1500;
constexpr uint32_t PAUSE_MS = 500;

// 每顆馬達 1 = 前進、−1 = 後退、0 = 不動（順序同 MOTORS）
struct Pattern {
    const char* cmd;
    const char* label;
    int8_t dirs[MOTOR_COUNT];
};

const Pattern PATTERNS[] = {
    {"fwd", "四顆前進", {1, 1, 1, 1}},
    {"back", "四顆後退", {-1, -1, -1, -1}},
    {"left", "原地左轉（左輪後退、右輪前進）", {-1, 1, -1, 1}},
    {"right", "原地右轉（左輪前進、右輪後退）", {1, -1, 1, -1}},
};

// 電池電壓：30k / 10k 分壓 → 第 5 腳
constexpr uint8_t BATTERY_PIN = 34;
constexpr float DIVIDER_RATIO = 4.0f;
constexpr float BATTERY_CALIBRATION = 0.91f;  // 電表讀數 ÷ 網頁讀數（2026-10-19 USB 下估計）
constexpr int ADC_SAMPLES = 32;
constexpr float MOTOR_MIN_VOLTS = 6.4f;      // 低於這個電壓不跑馬達

// 燈條：整條測，但限電流、低亮度
constexpr uint8_t STRIP_PIN = 19;  // 第 31 腳
constexpr int STRIP_LENGTH = 60;
constexpr uint32_t LED_MAX_MILLIAMPS = 500;
constexpr uint8_t LED_BRIGHTNESS = 60;

struct StripColor {
    const char* cmd;
    const char* label;
    CRGB color;
};

const StripColor STRIP_COLORS[] = {
    {"red", "燈條紅色", CRGB::Red},
    {"green", "燈條綠色", CRGB::Green},
    {"blue", "燈條藍色", CRGB::Blue},
    {"off", "燈條關", CRGB::Black},
};

CRGB strip[STRIP_LENGTH];
WebServer server(80);

const char PAGE[] PROGMEM = R"html(<!doctype html>
<meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>Grani 測試</title>
<style>body{font-family:sans-serif;margin:16px}button{width:47%;padding:14px;margin:4px 1%;font-size:16px}</style>
<h3>電池：<span id="v">--</span></h3>
<p id="s">輪子先架空；每個按鈕跑幾秒就自動停，緊急停車直接關 KCD1</p>
<h4>速度：<span id="d">50</span>%</h4>
<button onclick="setDuty(35)">35%</button><button onclick="setDuty(50)">50%</button><button onclick="setDuty(70)">70%</button>
<h4>單顆馬達（先前進、再後退）</h4>
<button onclick="go('m0')">FL 左前</button><button onclick="go('m1')">FR 右前</button>
<button onclick="go('m2')">RL 左後</button><button onclick="go('m3')">RR 右後</button>
<h4>四顆一起</h4>
<button onclick="go('fwd')">前進</button><button onclick="go('back')">後退</button>
<button onclick="go('left')">原地左轉</button><button onclick="go('right')">原地右轉</button>
<h4>燈條（整條、低亮度）</h4>
<button onclick="go('red')">紅</button><button onclick="go('green')">綠</button>
<button onclick="go('blue')">藍</button><button onclick="go('off')">關</button>
<script>
const s=document.getElementById('s'),v=document.getElementById('v');
let duty=50;
function setDuty(p){duty=p;document.getElementById('d').textContent=p}
function go(c){s.textContent='執行中…';fetch('/run?c='+c+'&d='+duty).then(r=>r.text()).then(t=>s.textContent=t).catch(()=>s.textContent='連線失敗')}
function poll(){fetch('/volt').then(r=>r.text()).then(t=>v.textContent=t).catch(()=>{})}
setInterval(poll,2000);poll();
</script>)html";

// ---------- 馬達 ----------

// speed：−255（後退）到 255（前進）
// 慢衰減：一支腳全開、另一支腳反向 PWM，關閉期間馬達兩端短路，電流不會掉光。
// 快衰減（另一支腳接地）在 20kHz 下電流每個週期都掉到接近 0，TT 馬達只會嗡嗡叫不會轉
void setMotor(int index, int speed) {
    if (MOTORS[index].invert) {
        speed = -speed;
    }
    const int in1Channel = index * 2;
    const int in2Channel = index * 2 + 1;
    const int duty = min(abs(speed), PWM_MAX);
    if (duty == 0) {
        ledcWrite(in1Channel, 0);  // 兩腳都低 = 滑行
        ledcWrite(in2Channel, 0);
    } else if (speed > 0) {
        ledcWrite(in1Channel, PWM_MAX);
        ledcWrite(in2Channel, PWM_MAX - duty);
    } else {
        ledcWrite(in1Channel, PWM_MAX - duty);
        ledcWrite(in2Channel, PWM_MAX);
    }
}

void applyDirs(const int8_t dirs[], int duty) {
    for (int i = 0; i < MOTOR_COUNT; i++) {
        setMotor(i, dirs[i] * duty);
    }
}

void stopAll() {
    for (int i = 0; i < MOTOR_COUNT; i++) {
        setMotor(i, 0);
    }
}

void setupMotors() {
    for (int i = 0; i < MOTOR_COUNT; i++) {
        ledcSetup(i * 2, PWM_FREQ_HZ, PWM_BITS);
        ledcSetup(i * 2 + 1, PWM_FREQ_HZ, PWM_BITS);
        ledcAttachPin(MOTORS[i].in1, i * 2);
        ledcAttachPin(MOTORS[i].in2, i * 2 + 1);
    }
    stopAll();
}

// 加速 → 維持 → 減速 → 停
void runDirs(const int8_t dirs[], int duty) {
    for (int step = 1; step <= RAMP_STEPS; step++) {
        applyDirs(dirs, duty * step / RAMP_STEPS);
        delay(RAMP_MS / RAMP_STEPS);
    }
    delay(RUN_MS);
    for (int step = RAMP_STEPS - 1; step >= 0; step--) {
        applyDirs(dirs, duty * step / RAMP_STEPS);
        delay(RAMP_MS / RAMP_STEPS);
    }
    stopAll();
}

void testSingleMotor(int index, int duty) {
    int8_t dirs[MOTOR_COUNT] = {0};
    dirs[index] = 1;
    runDirs(dirs, duty);
    delay(PAUSE_MS);
    dirs[index] = -1;
    runDirs(dirs, duty);
}

// ---------- 電池電壓 ----------

float readAdcVolts() {
    uint32_t sumMv = 0;
    for (int i = 0; i < ADC_SAMPLES; i++) {
        sumMv += analogReadMilliVolts(BATTERY_PIN);
    }
    return sumMv / static_cast<float>(ADC_SAMPLES) / 1000.0f;
}

float toBatteryVolts(float adcVolts) {
    return adcVolts * DIVIDER_RATIO * BATTERY_CALIBRATION;
}

String voltageText() {
    const float adcVolts = readAdcVolts();
    return String(toBatteryVolts(adcVolts), 2) + "V（第 5 腳 " + String(adcVolts, 2) + "V）";
}

// ---------- 指令 ----------

// 回傳空字串 = 不是馬達指令
String runMotorCommand(const String& cmd, int percent) {
    const bool isSingle = cmd.length() == 2 && cmd[0] == 'm' && cmd[1] >= '0' && cmd[1] < '0' + MOTOR_COUNT;
    const Pattern* pattern = nullptr;
    for (const Pattern& p : PATTERNS) {
        if (cmd == p.cmd) {
            pattern = &p;
        }
    }
    if (!isSingle && pattern == nullptr) {
        return "";
    }

    const float batteryVolts = toBatteryVolts(readAdcVolts());
    if (batteryVolts < MOTOR_MIN_VOLTS) {
        return "電池 " + String(batteryVolts, 2) + "V 太低（或分壓線沒接），馬達先不跑";
    }

    const int duty = PWM_MAX * percent / 100;
    const String speedText = "（" + String(percent) + "%）";
    if (isSingle) {
        const int index = cmd[1] - '0';
        testSingleMotor(index, duty);
        return String(MOTORS[index].name) + "：先前進、再後退，完成" + speedText;
    }
    runDirs(pattern->dirs, duty);
    return String(pattern->label) + "，完成" + speedText;
}

String runStripCommand(const String& cmd) {
    for (const StripColor& c : STRIP_COLORS) {
        if (cmd == c.cmd) {
            fill_solid(strip, STRIP_LENGTH, c.color);
            FastLED.show();
            return c.label;
        }
    }
    return "";
}

void handleRun() {
    const String cmd = server.arg("c");
    const int requested = server.hasArg("d") ? server.arg("d").toInt() : DEFAULT_PERCENT;
    const int percent = constrain(requested, MIN_PERCENT, MAX_PERCENT);
    String result = runMotorCommand(cmd, percent);
    if (result.isEmpty()) {
        result = runStripCommand(cmd);
    }
    if (result.isEmpty()) {
        result = "未知指令：" + cmd;
    }
    Serial.println(result);
    server.send(200, "text/plain; charset=utf-8", result);
}

// ---------- 開機 ----------

void startAccessPoint() {
    // 開放熱點（無密碼），只在測試時使用
    if (!WiFi.softAP(AP_SSID)) {
        Serial.println("Wi-Fi 熱點開啟失敗");
        return;
    }
    Serial.printf("Wi-Fi 熱點：%s，網頁：http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
}

void setup() {
    setupMotors();  // 先讓馬達腳位確定輸出 0
    Serial.begin(115200);
    delay(500);
    Serial.println();
    Serial.println("=== Grani 裝車步驟 6–7 測試 ===");
    if (esp_reset_reason() == ESP_RST_BROWNOUT) {
        Serial.println("上次是電壓不足重開機：檢查降壓 B 的 5V 和電池電壓");
    }

    FastLED.addLeds<WS2812B, STRIP_PIN, GRB>(strip, STRIP_LENGTH);
    FastLED.setMaxPowerInVoltsAndMilliamps(5, LED_MAX_MILLIAMPS);
    FastLED.setBrightness(LED_BRIGHTNESS);
    FastLED.clear(true);

    startAccessPoint();
    server.on("/", [] { server.send_P(200, "text/html; charset=utf-8", PAGE); });
    server.on("/volt", [] { server.send(200, "text/plain; charset=utf-8", voltageText()); });
    server.on("/run", handleRun);
    server.begin();
    Serial.println("電池：" + voltageText());
}

void loop() {
    server.handleClient();
}
