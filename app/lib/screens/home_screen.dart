import 'dart:async';

import 'package:material_ui/material_ui.dart';

import 'package:grani/models/car_protocol.dart';
import 'package:grani/services/car_connection.dart';
import 'package:grani/services/music_player.dart';
import 'package:grani/services/settings_store.dart';
import 'package:grani/widgets/drive_panel.dart';
import 'package:grani/widgets/light_panel.dart';
import 'package:grani/widgets/music_panel.dart';
import 'package:grani/widgets/status_bar.dart';

/// 單頁主畫面：上面狀態列、中間燈光和音樂可以捲動、最下面駕駛區固定不動
/// （搖桿放在捲動區外面，往上下推才不會變成捲動畫面）
class HomeScreen extends StatefulWidget {
  const HomeScreen({super.key, required this.settings});

  final SettingsStore settings;

  @override
  State<HomeScreen> createState() => _HomeScreenState();
}

class _HomeScreenState extends State<HomeScreen> with WidgetsBindingObserver {
  late final CarConnection _connection = CarConnection(widget.settings.host);
  final MusicPlayer _music = MusicPlayer();
  late LightSettings _light = widget.settings.light;
  late int _gear = widget.settings.gear;

  @override
  void initState() {
    super.initState();
    WidgetsBinding.instance.addObserver(this);
    _connection.onConnected = _pushSavedState;
    _connection.start();
    unawaited(_music.scan());
  }

  @override
  void dispose() {
    WidgetsBinding.instance.removeObserver(this);
    _connection.dispose();
    _music.dispose();
    super.dispose();
  }

  // 只在前景播放：切到別的 APP 或關螢幕就暫停
  @override
  void didChangeAppLifecycleState(AppLifecycleState state) {
    if (state == AppLifecycleState.paused ||
        state == AppLifecycleState.hidden) {
      unawaited(_music.pause());
    }
  }

  // 車子每次開機都是 1 檔、燈條全暗：連上後把上次的設定送過去
  void _pushSavedState() {
    _connection.sendGear(_gear);
    _connection.sendLight(_light);
  }

  void _changeGear(int gear) {
    setState(() => _gear = gear);
    unawaited(widget.settings.saveGear(gear));
    _connection.sendGear(gear);
  }

  void _changeLight(LightSettings light) {
    setState(() => _light = light);
    unawaited(widget.settings.saveLight(light));
    _connection.sendLight(light);
  }

  Future<void> _editHost() async {
    final controller = TextEditingController(text: _connection.host);
    final host = await showDialog<String>(
      context: context,
      builder: (context) => AlertDialog(
        title: const Text('ESP32 位址'),
        content: TextField(
          controller: controller,
          keyboardType: TextInputType.url,
          decoration: const InputDecoration(
            hintText: SettingsStore.defaultHost,
          ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.pop(context),
            child: const Text('取消'),
          ),
          FilledButton(
            onPressed: () => Navigator.pop(context, controller.text.trim()),
            child: const Text('儲存'),
          ),
        ],
      ),
    );
    controller.dispose();
    if (host == null ||
        host.isEmpty ||
        Uri.tryParse('ws://$host')?.host != host) {
      return;
    }
    await widget.settings.saveHost(host);
    _connection.changeHost(host);
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text('Grani'),
        actions: [
          IconButton(
            tooltip: 'ESP32 位址',
            icon: const Icon(Icons.settings),
            onPressed: _editHost,
          ),
        ],
      ),
      body: SafeArea(
        child: Column(
          children: [
            StatusBar(connection: _connection),
            Expanded(
              child: ListView(
                padding: const EdgeInsets.symmetric(horizontal: 16),
                children: [
                  LightPanel(light: _light, onChanged: _changeLight),
                  const SizedBox(height: 8),
                  MusicControls(music: _music),
                ],
              ),
            ),
            const Divider(height: 1),
            ListenableBuilder(
              listenable: _connection,
              builder: (context, _) {
                final status = _connection.status;
                return DrivePanel(
                  connection: _connection,
                  gear: status?.gear ?? _gear,
                  enabled:
                      _connection.link == CarLink.connected &&
                      status?.alert != BatteryAlert.cutoff,
                  onGearChanged: _changeGear,
                );
              },
            ),
          ],
        ),
      ),
    );
  }
}
