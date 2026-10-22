import 'package:flutter/services.dart';

// 車子熱點沒有網際網路，Android 可能把連線改走行動數據而連不到 ESP32。
// 呼叫 Android 端（MainActivity.kt）把整個 APP 的網路綁在 Wi-Fi 上。
const _channel = MethodChannel('grani/network');

Future<void> bindProcessToWifi() async {
  try {
    await _channel.invokeMethod<void>('bindToWifi');
  } on PlatformException {
    // 綁不到也沒關係：使用者在「無法連上網際網路」時選保持連線一樣能用
  } on MissingPluginException {
    // 單元測試或非 Android 平台沒有這個 channel
  }
}
