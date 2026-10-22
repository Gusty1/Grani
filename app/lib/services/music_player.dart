import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:just_audio/just_audio.dart';
import 'package:photo_manager/photo_manager.dart';

enum MusicLibraryState { loading, ready, denied }

/// 掃描手機裡的音樂並播放；聲音走手機目前的輸出（連著車上藍芽時就從車子出聲）
class MusicPlayer extends ChangeNotifier {
  MusicPlayer() {
    _stateSubscription = _player.playerStateStream.listen((state) {
      if (state.processingState == ProcessingState.completed) {
        unawaited(next());
      }
      notifyListeners();
    });
  }

  static const _permissionOption = PermissionRequestOption(
    androidPermission: AndroidPermission(
      type: RequestType.audio,
      mediaLocation: false,
    ),
  );

  final AudioPlayer _player = AudioPlayer();
  late final StreamSubscription<PlayerState> _stateSubscription;

  MusicLibraryState libraryState = MusicLibraryState.loading;
  List<AssetEntity> songs = const [];
  int? currentIndex;

  bool get isPlaying => _player.playing;
  Stream<Duration> get positionStream => _player.positionStream;
  Stream<Duration?> get durationStream => _player.durationStream;

  String? get currentTitle {
    final index = currentIndex;
    return index == null ? null : titleOf(songs[index]);
  }

  /// 檔名去掉副檔名當歌名
  static String titleOf(AssetEntity song) {
    final name = song.title ?? '未命名';
    final dot = name.lastIndexOf('.');
    return dot > 0 ? name.substring(0, dot) : name;
  }

  Future<void> scan() async {
    libraryState = MusicLibraryState.loading;
    notifyListeners();
    final permission = await PhotoManager.requestPermissionExtend(
      requestOption: _permissionOption,
    );
    if (!permission.hasAccess) {
      libraryState = MusicLibraryState.denied;
      notifyListeners();
      return;
    }
    final paths = await PhotoManager.getAssetPathList(
      type: RequestType.audio,
      onlyAll: true,
    );
    if (paths.isEmpty) {
      songs = const [];
    } else {
      final all = paths.first;
      final count = await all.assetCountAsync;
      songs = List.unmodifiable(
        await all.getAssetListRange(start: 0, end: count),
      );
    }
    libraryState = MusicLibraryState.ready;
    notifyListeners();
  }

  Future<void> openPermissionSettings() => PhotoManager.openSetting();

  Future<void> playAt(int index) async {
    if (index < 0 || index >= songs.length) {
      return;
    }
    final file = await songs[index].file;
    if (file == null) {
      return;
    }
    currentIndex = index;
    notifyListeners();
    try {
      await _player.setFilePath(file.path);
    } on PlayerException {
      return; // 檔案壞掉或格式不支援就跳過
    }
    unawaited(_player.play()); // play() 要到停止播放才會結束，不等它
  }

  Future<void> togglePlay() async {
    if (currentIndex == null) {
      await playAt(0);
    } else if (_player.playing) {
      await _player.pause();
    } else {
      unawaited(_player.play());
    }
  }

  Future<void> next() async {
    if (songs.isEmpty) {
      return;
    }
    await playAt(((currentIndex ?? -1) + 1) % songs.length);
  }

  Future<void> previous() async {
    if (songs.isEmpty) {
      return;
    }
    final index = currentIndex ?? 0;
    await playAt((index - 1 + songs.length) % songs.length);
  }

  Future<void> pause() => _player.pause();

  Future<void> seek(Duration position) => _player.seek(position);

  @override
  void dispose() {
    unawaited(_stateSubscription.cancel());
    unawaited(_player.dispose());
    super.dispose();
  }
}
