import 'package:shared_preferences/shared_preferences.dart';

import 'package:grani/models/car_protocol.dart';

/// 記住上次的 IP、燈光、檔位，下次打開沿用
class SettingsStore {
  SettingsStore._(this._prefs);

  static const defaultHost = '192.168.4.1';

  static const _hostKey = 'host';
  static const _gearKey = 'gear';
  static const _colorKey = 'light_color';
  static const _rainbowKey = 'light_rainbow';
  static const _effectKey = 'light_effect';
  static const _brightnessKey = 'light_brightness';
  static const _speedKey = 'light_speed';

  final SharedPreferences _prefs;

  static Future<SettingsStore> load() async =>
      SettingsStore._(await SharedPreferences.getInstance());

  String get host => _prefs.getString(_hostKey) ?? defaultHost;

  Future<void> saveHost(String host) => _prefs.setString(_hostKey, host);

  int get gear => (_prefs.getInt(_gearKey) ?? 1).clamp(1, 3);

  Future<void> saveGear(int gear) => _prefs.setInt(_gearKey, gear);

  LightSettings get light {
    const d = LightSettings.defaults;
    return LightSettings(
      color: _prefs.getInt(_colorKey) ?? d.color,
      rainbow: _prefs.getBool(_rainbowKey) ?? d.rainbow,
      effect: LightEffect.fromWireName(_prefs.getString(_effectKey)),
      brightness: (_prefs.getInt(_brightnessKey) ?? d.brightness).clamp(0, 255),
      speed: (_prefs.getInt(_speedKey) ?? d.speed).clamp(1, 10),
    );
  }

  Future<void> saveLight(LightSettings light) async {
    await Future.wait([
      _prefs.setInt(_colorKey, light.color),
      _prefs.setBool(_rainbowKey, light.rainbow),
      _prefs.setString(_effectKey, light.effect.wireName),
      _prefs.setInt(_brightnessKey, light.brightness),
      _prefs.setInt(_speedKey, light.speed),
    ]);
  }
}
