import 'package:material_ui/material_ui.dart';
import 'package:flutter/services.dart';
import 'package:wakelock_plus/wakelock_plus.dart';

import 'package:grani/screens/home_screen.dart';
import 'package:grani/services/settings_store.dart';
import 'package:grani/services/wifi_binding.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  await SystemChrome.setPreferredOrientations([DeviceOrientation.portraitUp]);
  // 螢幕一暗 APP 就停止送心跳，車子會自己停：開車時保持螢幕常亮
  await WakelockPlus.enable();
  await bindProcessToWifi();
  final settings = await SettingsStore.load();
  runApp(GraniApp(settings: settings));
}

class GraniApp extends StatelessWidget {
  const GraniApp({super.key, required this.settings});

  final SettingsStore settings;

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Grani',
      debugShowCheckedModeBanner: false,
      theme: ThemeData(colorSchemeSeed: Colors.indigo),
      home: HomeScreen(settings: settings),
    );
  }
}
