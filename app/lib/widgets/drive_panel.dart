import 'package:material_ui/material_ui.dart';
import 'package:flutter_joystick/flutter_joystick.dart';

import 'package:grani/models/car_protocol.dart';
import 'package:grani/services/car_connection.dart';

/// 駕駛區（畫面最下面）：左邊檔位、中間搖桿、右邊停車鈕
class DrivePanel extends StatelessWidget {
  const DrivePanel({
    super.key,
    required this.connection,
    required this.gear,
    required this.enabled,
    required this.onGearChanged,
  });

  static const _joystickSize = 180.0;

  // 推到接近正前方 / 正側邊 / 45° 斜角時自動對正（±9°），比較好開直線；實車再調
  static const _snappingThreshold = 0.2;

  final CarConnection connection;
  final int gear;

  /// 沒連線或電量過低時，搖桿和檔位變灰、不能操作（停車鈕永遠可以按）
  final bool enabled;
  final ValueChanged<int> onGearChanged;

  @override
  Widget build(BuildContext context) {
    return Padding(
      padding: const EdgeInsets.fromLTRB(12, 8, 12, 12),
      child: Row(
        children: [
          _disabledWhen(
            !enabled,
            _GearSelector(gear: gear, onChanged: onGearChanged),
          ),
          Expanded(
            child: Center(
              child: _disabledWhen(
                !enabled,
                Joystick(
                  mode: JoystickMode.all,
                  base: const JoystickBase(size: _joystickSize),
                  stickOffsetCalculator: const CircleStickOffsetCalculator(
                    snappingThreshold: _snappingThreshold,
                  ),
                  listener: (details) {
                    final move = joystickToMove(details.x, details.y);
                    connection.sendMove(move.vy, move.w);
                  },
                  onStickDragEnd: () => connection.sendMove(0, 0),
                ),
              ),
            ),
          ),
          SizedBox(
            width: 80,
            height: 80,
            child: FilledButton(
              style: FilledButton.styleFrom(
                backgroundColor: Colors.red.shade700,
                shape: const CircleBorder(),
                padding: EdgeInsets.zero,
              ),
              onPressed: connection.sendStop,
              child: const Text(
                '停車',
                style: TextStyle(fontSize: 18, fontWeight: FontWeight.bold),
              ),
            ),
          ),
        ],
      ),
    );
  }

  static Widget _disabledWhen(bool disabled, Widget child) {
    return IgnorePointer(
      ignoring: disabled,
      child: Opacity(opacity: disabled ? 0.4 : 1, child: child),
    );
  }
}

class _GearSelector extends StatelessWidget {
  const _GearSelector({required this.gear, required this.onChanged});

  final int gear;
  final ValueChanged<int> onChanged;

  @override
  Widget build(BuildContext context) {
    return Column(
      mainAxisSize: MainAxisSize.min,
      children: [
        const Text('檔位'),
        const SizedBox(height: 4),
        ToggleButtons(
          direction: Axis.vertical,
          borderRadius: BorderRadius.circular(8),
          constraints: const BoxConstraints(minWidth: 52, minHeight: 44),
          isSelected: [
            for (final g in [1, 2, 3]) g == gear,
          ],
          onPressed: (index) => onChanged(index + 1),
          children: const [Text('1'), Text('2'), Text('3')],
        ),
      ],
    );
  }
}
