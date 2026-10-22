import 'dart:convert';

// 跟 ESP32 溝通的資料格式，規格見 docs/websocket-protocol.md（v2.3）。
// 這裡只放純邏輯（沒有 UI、沒有網路），方便單元測試。

/// 燈條效果；wireName 是協定裡的 effect 字串，順序就是畫面上按鈕的順序
enum LightEffect {
  solid('solid', '恆亮'),
  breathe('breathe', '呼吸'),
  blink('blink', '閃爍'),
  chase('chase', '跑馬燈'),
  flow('flow', '流動');

  const LightEffect(this.wireName, this.label);

  final String wireName;
  final String label;

  static LightEffect fromWireName(String? name) =>
      values.firstWhere((e) => e.wireName == name, orElse: () => solid);
}

enum BatteryAlert { none, low, cutoff }

/// ESP32 每 2 秒推送的狀態
class CarStatus {
  const CarStatus({
    required this.battery,
    required this.voltage,
    required this.alert,
    required this.gear,
  });

  final int battery;
  final double voltage;
  final BatteryAlert alert;
  final int gear;

  /// 不是 status 訊息或格式不對就回傳 null
  static CarStatus? tryParse(Object? json) {
    if (json is! Map || json['cmd'] != 'status') {
      return null;
    }
    final battery = json['battery'];
    final voltage = json['voltage'];
    final gear = json['gear'];
    if (battery is! num || voltage is! num || gear is! num) {
      return null;
    }
    return CarStatus(
      battery: battery.toInt(),
      voltage: voltage.toDouble(),
      alert: switch (json['alert']) {
        'low' => BatteryAlert.low,
        'cutoff' => BatteryAlert.cutoff,
        _ => BatteryAlert.none,
      },
      gear: gear.toInt(),
    );
  }
}

/// 燈條設定（不可變；改設定用 copyWith 產生新的）
class LightSettings {
  const LightSettings({
    required this.color,
    required this.rainbow,
    required this.effect,
    required this.brightness,
    required this.speed,
  });

  static const defaults = LightSettings(
    color: 0xFF0000,
    rainbow: false,
    effect: LightEffect.solid,
    brightness: 128,
    speed: 5,
  );

  /// 0xRRGGBB
  final int color;
  final bool rainbow;
  final LightEffect effect;

  /// 0–255
  final int brightness;

  /// 1–10
  final int speed;

  LightSettings copyWith({
    int? color,
    bool? rainbow,
    LightEffect? effect,
    int? brightness,
    int? speed,
  }) {
    return LightSettings(
      color: color ?? this.color,
      rainbow: rainbow ?? this.rainbow,
      effect: effect ?? this.effect,
      brightness: brightness ?? this.brightness,
      speed: speed ?? this.speed,
    );
  }
}

/// 搖桿 x / y（往上推 y 是負的）→ 協定的 vy（前進為正）/ w（右轉為正）
({double vy, double w}) joystickToMove(double x, double y) {
  return (vy: _clampUnit(-y), w: _clampUnit(x));
}

String moveMessage(double vy, double w) =>
    jsonEncode({'cmd': 'move', 'vy': _round2(vy), 'w': _round2(w)});

String stopMessage() => jsonEncode({'cmd': 'stop'});

String pingMessage() => jsonEncode({'cmd': 'ping'});

String gearMessage(int gear) =>
    jsonEncode({'cmd': 'gear', 'value': gear.clamp(1, 3)});

String underglowMessage(LightSettings light) {
  return jsonEncode({
    'cmd': 'underglow',
    'r': (light.color >> 16) & 0xFF,
    'g': (light.color >> 8) & 0xFF,
    'b': light.color & 0xFF,
    'brightness': light.brightness.clamp(0, 255),
    'effect': light.effect.wireName,
    'speed': light.speed.clamp(1, 10),
    'rainbow': light.rainbow,
  });
}

double _clampUnit(double v) => v.clamp(-1.0, 1.0);

// 小數兩位就夠，訊息比較短
double _round2(double v) => (v * 100).roundToDouble() / 100;
