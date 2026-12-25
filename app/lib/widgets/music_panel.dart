import 'dart:async';

import 'package:material_ui/material_ui.dart';

import 'package:grani/services/music_player.dart';

/// 音樂區：只放播放器（歌名、可拖的進度條、上一首/播放/下一首）
/// 歌曲清單收在「清單」按鈕，點了從下面滑出來，選完歌自動關掉
class MusicControls extends StatelessWidget {
  const MusicControls({super.key, required this.music});

  final MusicPlayer music;

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: music,
      builder: (context, _) {
        final hasSongs =
            music.libraryState == MusicLibraryState.ready &&
            music.songs.isNotEmpty;
        return Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                Text('音樂', style: Theme.of(context).textTheme.titleMedium),
                const Spacer(),
                if (hasSongs)
                  TextButton.icon(
                    icon: const Icon(Icons.queue_music),
                    label: const Text('清單'),
                    onPressed: () => _showSongList(context),
                  ),
                IconButton(
                  tooltip: '重新掃描',
                  icon: const Icon(Icons.refresh),
                  onPressed: music.scan,
                ),
              ],
            ),
            ..._body(),
          ],
        );
      },
    );
  }

  List<Widget> _body() {
    switch (music.libraryState) {
      case MusicLibraryState.loading:
        return const [LinearProgressIndicator()];
      case MusicLibraryState.denied:
        return [
          const Text('需要「音樂和音訊」權限才能列出手機裡的歌'),
          TextButton(
            onPressed: music.openPermissionSettings,
            child: const Text('開啟權限設定'),
          ),
        ];
      case MusicLibraryState.ready:
        if (music.songs.isEmpty) {
          return const [Text('手機裡沒有找到音樂')];
        }
        return [_NowPlaying(music: music)];
    }
  }

  void _showSongList(BuildContext context) {
    unawaited(
      showModalBottomSheet<void>(
        context: context,
        showDragHandle: true,
        builder: (sheetContext) => SafeArea(
          child: ListView.builder(
            itemCount: music.songs.length,
            itemBuilder: (_, index) {
              final isCurrent = index == music.currentIndex;
              return ListTile(
                dense: true,
                selected: isCurrent,
                leading: Icon(isCurrent ? Icons.equalizer : Icons.music_note),
                title: Text(
                  MusicPlayer.titleOf(music.songs[index]),
                  maxLines: 1,
                  overflow: TextOverflow.ellipsis,
                ),
                onTap: () {
                  unawaited(music.playAt(index));
                  Navigator.pop(sheetContext);
                },
              );
            },
          ),
        ),
      ),
    );
  }
}

class _NowPlaying extends StatelessWidget {
  const _NowPlaying({required this.music});

  final MusicPlayer music;

  @override
  Widget build(BuildContext context) {
    return Column(
      children: [
        Text(
          music.currentTitle ?? '按播放開始，或從「清單」選歌',
          maxLines: 1,
          overflow: TextOverflow.ellipsis,
        ),
        _SeekBar(music: music),
        Row(
          mainAxisAlignment: MainAxisAlignment.center,
          children: [
            IconButton(
              iconSize: 36,
              icon: const Icon(Icons.skip_previous),
              onPressed: music.previous,
            ),
            IconButton(
              iconSize: 48,
              icon: Icon(
                music.isPlaying ? Icons.pause_circle : Icons.play_circle,
              ),
              onPressed: music.togglePlay,
            ),
            IconButton(
              iconSize: 36,
              icon: const Icon(Icons.skip_next),
              onPressed: music.next,
            ),
          ],
        ),
      ],
    );
  }
}

/// 進度條：拖動時先跟著手指走，放開才跳到那個位置
class _SeekBar extends StatefulWidget {
  const _SeekBar({required this.music});

  final MusicPlayer music;

  @override
  State<_SeekBar> createState() => _SeekBarState();
}

class _SeekBarState extends State<_SeekBar> {
  /// 拖動中的位置（毫秒）；沒在拖就是 null，顯示實際播放位置
  double? _dragMs;

  Future<void> _seekTo(double ms) async {
    await widget.music.seek(Duration(milliseconds: ms.round()));
    if (mounted) {
      setState(() => _dragMs = null);
    }
  }

  @override
  Widget build(BuildContext context) {
    return StreamBuilder<Duration?>(
      stream: widget.music.durationStream,
      builder: (context, durationSnapshot) {
        final total = durationSnapshot.data ?? Duration.zero;
        return StreamBuilder<Duration>(
          stream: widget.music.positionStream,
          builder: (context, positionSnapshot) {
            final totalMs = total.inMilliseconds.toDouble();
            final playedMs = (positionSnapshot.data ?? Duration.zero)
                .inMilliseconds
                .toDouble();
            final shownMs = (_dragMs ?? playedMs).clamp(0.0, totalMs);
            final canSeek = totalMs > 0;
            return Row(
              children: [
                Text(_format(shownMs)),
                Expanded(
                  child: Slider(
                    value: canSeek ? shownMs : 0,
                    max: canSeek ? totalMs : 1,
                    onChanged: canSeek
                        ? (v) => setState(() => _dragMs = v)
                        : null,
                    onChangeEnd: canSeek ? _seekTo : null,
                  ),
                ),
                Text(_format(totalMs)),
              ],
            );
          },
        );
      },
    );
  }

  static String _format(double ms) {
    final duration = Duration(milliseconds: ms.round());
    final seconds = (duration.inSeconds % 60).toString().padLeft(2, '0');
    return '${duration.inMinutes}:$seconds';
  }
}
