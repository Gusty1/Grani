import 'package:material_ui/material_ui.dart';

import 'package:grani/models/car_protocol.dart';
import 'package:grani/services/car_connection.dart';

/// 最上面一列：連線狀態、電量、檔位；低電量 / 停車時多一條警告
class StatusBar extends StatelessWidget {
  const StatusBar({super.key, required this.connection});

  final CarConnection connection;

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: connection,
      builder: (context, _) {
        final status = connection.status;
        return Column(
          children: [
            Padding(
              padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 8),
              child: Row(
                children: [
                  _LinkLabel(link: connection.link),
                  const Spacer(),
                  if (status != null) ...[
                    _batteryIcon(status.battery),
                    const SizedBox(width: 4),
                    Text(
                      '${status.battery}%（${status.voltage.toStringAsFixed(2)}V）',
                    ),
                    const SizedBox(width: 12),
                    Text('${status.gear} 檔'),
                  ],
                ],
              ),
            ),
            _Banner(link: connection.link, alert: status?.alert),
          ],
        );
      },
    );
  }

  static Icon _batteryIcon(int percent) {
    final icon = switch (percent) {
      >= 80 => Icons.battery_full,
      >= 50 => Icons.battery_5_bar,
      >= 20 => Icons.battery_3_bar,
      _ => Icons.battery_alert,
    };
    return Icon(icon, size: 20);
  }
}

class _LinkLabel extends StatelessWidget {
  const _LinkLabel({required this.link});

  final CarLink link;

  @override
  Widget build(BuildContext context) {
    final (icon, text, color) = switch (link) {
      CarLink.connected => (Icons.wifi, '已連線', Colors.green),
      CarLink.connecting => (Icons.wifi_find, '連線中…', Colors.orange),
      CarLink.offline => (Icons.wifi_off, '未連線', Colors.grey),
    };
    return Row(
      children: [
        Icon(icon, color: color, size: 20),
        const SizedBox(width: 6),
        Text(text),
      ],
    );
  }
}

class _Banner extends StatelessWidget {
  const _Banner({required this.link, required this.alert});

  final CarLink link;
  final BatteryAlert? alert;

  @override
  Widget build(BuildContext context) {
    final (text, color) = switch ((link, alert)) {
      (CarLink.connected, BatteryAlert.cutoff) => (
        '電量過低，馬達已停止：充電後重新開機',
        Colors.red.shade700,
      ),
      (CarLink.connected, BatteryAlert.low) => (
        '電量低，準備回來充電',
        Colors.orange.shade800,
      ),
      (CarLink.connected, _) => (null, null),
      _ => ('先連上車子的 Wi-Fi「Grani」，連上後會自動連線', Colors.blueGrey),
    };
    if (text == null || color == null) {
      return const SizedBox.shrink();
    }
    return Container(
      width: double.infinity,
      color: color,
      padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 6),
      child: Text(text, style: const TextStyle(color: Colors.white)),
    );
  }
}
