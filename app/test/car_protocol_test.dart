import 'dart:convert';

import 'package:flutter_test/flutter_test.dart';
import 'package:grani/models/car_protocol.dart';

void main() {
  group('joystickToMove', () {
    test('往上推到底 = 全速前進', () {
      final move = joystickToMove(0, -1);
      expect(move.vy, 1);
      expect(move.w, 0);
    });

    test('往右推 = 右轉（w 為正）', () {
      expect(joystickToMove(1, 0).w, 1);
    });

    test('超出範圍會被限制在 -1 ~ 1', () {
      final move = joystickToMove(1.5, 2);
      expect(move.vy, -1);
      expect(move.w, 1);
    });
  });

  group('訊息格式', () {
    test('move 取到小數兩位', () {
      final json = jsonDecode(moveMessage(0.12345, -0.5)) as Map;
      expect(json, {'cmd': 'move', 'vy': 0.12, 'w': -0.5});
    });

    test('gear 限制在 1–3', () {
      expect(jsonDecode(gearMessage(5)), {'cmd': 'gear', 'value': 3});
    });

    test('underglow 拆出 RGB、帶效果和彩色', () {
      final light = LightSettings.defaults.copyWith(
        color: 0x3F48CC,
        effect: LightEffect.flow,
        rainbow: true,
      );
      expect(jsonDecode(underglowMessage(light)), {
        'cmd': 'underglow',
        'r': 0x3F,
        'g': 0x48,
        'b': 0xCC,
        'brightness': 128,
        'effect': 'flow',
        'speed': 5,
        'rainbow': true,
      });
    });
  });

  group('CarStatus.tryParse', () {
    test('解析 status', () {
      final status = CarStatus.tryParse(
        jsonDecode(
          '{"cmd":"status","battery":75,"voltage":7.9,"alert":"low","gear":2}',
        ),
      );
      expect(status?.battery, 75);
      expect(status?.voltage, 7.9);
      expect(status?.alert, BatteryAlert.low);
      expect(status?.gear, 2);
    });

    test('不是 status 或欄位缺少就回傳 null', () {
      expect(CarStatus.tryParse({'cmd': 'pong'}), isNull);
      expect(CarStatus.tryParse({'cmd': 'status', 'battery': 50}), isNull);
      expect(CarStatus.tryParse('not a map'), isNull);
    });
  });

  test('LightEffect.fromWireName 不認得的名稱回到恆亮', () {
    expect(LightEffect.fromWireName('flow'), LightEffect.flow);
    expect(LightEffect.fromWireName('???'), LightEffect.solid);
  });
}
