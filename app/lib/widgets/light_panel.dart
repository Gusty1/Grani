import 'package:material_ui/material_ui.dart';

import 'package:grani/models/car_protocol.dart';

/// 小畫家預設調色盤的 20 色（0xRRGGBB）；黑色 = 燈條關掉
const paintPalette = <int>[
  0x000000, 0x7F7F7F, 0x880015, 0xED1C24, 0xFF7F27, //
  0xFFF200, 0x22B14C, 0x00A2E8, 0x3F48CC, 0xA349A4, //
  0xFFFFFF, 0xC3C3C3, 0xB97A57, 0xFFAEC9, 0xFFC90E, //
  0xEFE4B0, 0xB5E61D, 0x99D9EA, 0x7092BE, 0xC8BFE7, //
];

/// 燈光區：預設收合（不常調、很佔空間）；標題旁顯示目前的顏色和效果
/// 展開後：調色盤 + 彩色、5 種效果、亮度、速度
class LightPanel extends StatelessWidget {
  const LightPanel({super.key, required this.light, required this.onChanged});

  final LightSettings light;
  final ValueChanged<LightSettings> onChanged;

  @override
  Widget build(BuildContext context) {
    return ExpansionTile(
      tilePadding: EdgeInsets.zero,
      childrenPadding: const EdgeInsets.only(bottom: 8),
      shape: const Border(),
      title: Text('燈光', style: Theme.of(context).textTheme.titleMedium),
      subtitle: Row(
        children: [
          _CurrentColorDot(light: light),
          const SizedBox(width: 6),
          Text(light.rainbow ? '彩色・${light.effect.label}' : light.effect.label),
        ],
      ),
      children: [
        _Palette(light: light, onChanged: onChanged),
        const SizedBox(height: 12),
        Wrap(
          spacing: 8,
          runSpacing: 4,
          children: [
            for (final effect in LightEffect.values)
              ChoiceChip(
                label: Text(effect.label),
                selected: light.effect == effect,
                onSelected: (_) => onChanged(light.copyWith(effect: effect)),
              ),
          ],
        ),
        _SliderRow(
          label: '亮度',
          value: light.brightness,
          min: 0,
          max: 255,
          onChanged: (v) => onChanged(light.copyWith(brightness: v)),
        ),
        _SliderRow(
          label: '速度',
          value: light.speed,
          min: 1,
          max: 10,
          divisions: 9,
          onChanged: (v) => onChanged(light.copyWith(speed: v)),
        ),
      ],
    );
  }
}

class _CurrentColorDot extends StatelessWidget {
  const _CurrentColorDot({required this.light});

  final LightSettings light;

  @override
  Widget build(BuildContext context) {
    return Container(
      width: 14,
      height: 14,
      decoration: BoxDecoration(
        shape: BoxShape.circle,
        border: Border.all(color: Colors.black26),
        color: light.rainbow ? null : Color(0xFF000000 | light.color),
        gradient: light.rainbow ? _rainbowGradient : null,
      ),
    );
  }
}

const _rainbowGradient = SweepGradient(
  colors: [
    Colors.red,
    Colors.yellow,
    Colors.green,
    Colors.cyan,
    Colors.blue,
    Colors.purple,
    Colors.red,
  ],
);

class _Palette extends StatelessWidget {
  const _Palette({required this.light, required this.onChanged});

  static const _columns = 7;

  final LightSettings light;
  final ValueChanged<LightSettings> onChanged;

  @override
  Widget build(BuildContext context) {
    final highlight = Theme.of(context).colorScheme.primary;
    return GridView.count(
      crossAxisCount: _columns,
      shrinkWrap: true,
      physics: const NeverScrollableScrollPhysics(),
      mainAxisSpacing: 6,
      crossAxisSpacing: 6,
      children: [
        for (final rgb in paintPalette)
          _Swatch(
            selected: !light.rainbow && light.color == rgb,
            highlight: highlight,
            decoration: BoxDecoration(color: Color(0xFF000000 | rgb)),
            label: rgb == 0x000000 ? '關' : null,
            onTap: () => onChanged(light.copyWith(color: rgb, rainbow: false)),
          ),
        _Swatch(
          selected: light.rainbow,
          highlight: highlight,
          decoration: const BoxDecoration(gradient: _rainbowGradient),
          label: '彩色',
          onTap: () => onChanged(light.copyWith(rainbow: true)),
        ),
      ],
    );
  }
}

class _Swatch extends StatelessWidget {
  const _Swatch({
    required this.selected,
    required this.highlight,
    required this.decoration,
    required this.onTap,
    this.label,
  });

  final bool selected;
  final Color highlight;
  final BoxDecoration decoration;
  final VoidCallback onTap;
  final String? label;

  @override
  Widget build(BuildContext context) {
    return GestureDetector(
      onTap: onTap,
      child: DecoratedBox(
        decoration: decoration.copyWith(
          borderRadius: BorderRadius.circular(6),
          border: Border.all(
            color: selected ? highlight : Colors.black26,
            width: selected ? 3 : 1,
          ),
        ),
        child: Center(
          child: label == null
              ? null
              : Text(
                  label!,
                  style: const TextStyle(
                    color: Colors.white,
                    fontSize: 12,
                    shadows: [Shadow(blurRadius: 2)],
                  ),
                ),
        ),
      ),
    );
  }
}

class _SliderRow extends StatelessWidget {
  const _SliderRow({
    required this.label,
    required this.value,
    required this.min,
    required this.max,
    required this.onChanged,
    this.divisions,
  });

  final String label;
  final int value;
  final int min;
  final int max;
  final int? divisions;
  final ValueChanged<int> onChanged;

  @override
  Widget build(BuildContext context) {
    return Row(
      children: [
        SizedBox(width: 40, child: Text(label)),
        Expanded(
          child: Slider(
            value: value.toDouble(),
            min: min.toDouble(),
            max: max.toDouble(),
            divisions: divisions,
            label: '$value',
            onChanged: (v) => onChanged(v.round()),
          ),
        ),
        SizedBox(width: 32, child: Text('$value', textAlign: TextAlign.end)),
      ],
    );
  }
}
