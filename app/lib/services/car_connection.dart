import 'dart:async';
import 'dart:convert';
import 'dart:io';

import 'package:flutter/foundation.dart';
import 'package:web_socket_channel/web_socket_channel.dart';

import 'package:grani/models/car_protocol.dart';

enum CarLink { connecting, connected, offline }

/// 跟車子的 WebSocket 連線：自動重連、閒置時送心跳、解析 status
class CarConnection extends ChangeNotifier {
  CarConnection(this._host);

  static const port = 81;
  static const reconnectDelay = Duration(seconds: 2);
  static const connectTimeout = Duration(seconds: 3);
  static const pingInterval = Duration(milliseconds: 500);

  // 燈光滑桿拖動時最多每 100ms 送一次，最後一個值一定會送出
  static const lightInterval = Duration(milliseconds: 100);

  String _host;
  WebSocketChannel? _channel;
  StreamSubscription<dynamic>? _subscription;
  Timer? _reconnectTimer;
  Timer? _pingTimer;
  Timer? _lightTimer;
  DateTime _lastSentAt = DateTime.fromMillisecondsSinceEpoch(0);
  DateTime _lastLightAt = DateTime.fromMillisecondsSinceEpoch(0);
  LightSettings? _pendingLight;
  bool _disposed = false;

  CarLink link = CarLink.offline;
  CarStatus? status;

  /// 連上車子時呼叫（用來把記住的檔位、燈光送過去）
  VoidCallback? onConnected;

  String get host => _host;

  void start() {
    _pingTimer ??= Timer.periodic(pingInterval, (_) => _pingIfIdle());
    unawaited(_connect());
  }

  /// 換 IP：斷掉目前的連線，用新 IP 重連
  void changeHost(String host) {
    _host = host;
    _closeChannel();
    _reconnectTimer?.cancel();
    unawaited(_connect());
  }

  void sendMove(double vy, double w) => _send(moveMessage(vy, w));

  void sendStop() => _send(stopMessage());

  void sendGear(int gear) => _send(gearMessage(gear));

  void sendLight(LightSettings light) {
    _pendingLight = light;
    final wait = lightInterval - DateTime.now().difference(_lastLightAt);
    if (wait <= Duration.zero) {
      _flushLight();
    } else {
      _lightTimer ??= Timer(wait, _flushLight);
    }
  }

  void _flushLight() {
    _lightTimer = null;
    final light = _pendingLight;
    if (light == null) {
      return;
    }
    _pendingLight = null;
    _lastLightAt = DateTime.now();
    _send(underglowMessage(light));
  }

  Future<void> _connect() async {
    if (_disposed || link == CarLink.connecting) {
      return;
    }
    _setLink(CarLink.connecting);
    final channel = WebSocketChannel.connect(Uri.parse('ws://$_host:$port'));
    try {
      await channel.ready.timeout(connectTimeout);
    } on Exception {
      unawaited(channel.sink.close());
      _onClosed();
      return;
    }
    if (_disposed) {
      unawaited(channel.sink.close());
      return;
    }
    _channel = channel;
    _subscription = channel.stream.listen(
      _onMessage,
      onDone: _onClosed,
      onError: (Object _) => _onClosed(),
      cancelOnError: true,
    );
    _setLink(CarLink.connected);
    onConnected?.call();
  }

  void _onMessage(dynamic data) {
    if (data is! String) {
      return;
    }
    final Object? json;
    try {
      json = jsonDecode(data);
    } on FormatException {
      return;
    }
    final parsed = CarStatus.tryParse(json);
    if (parsed != null) {
      status = parsed;
      notifyListeners();
    }
  }

  void _onClosed() {
    _closeChannel();
    _setLink(CarLink.offline);
    if (_disposed || (_reconnectTimer?.isActive ?? false)) {
      return;
    }
    _reconnectTimer = Timer(reconnectDelay, () => unawaited(_connect()));
  }

  void _closeChannel() {
    unawaited(_subscription?.cancel());
    _subscription = null;
    final channel = _channel;
    _channel = null;
    if (channel != null) {
      unawaited(channel.sink.close());
    }
  }

  void _pingIfIdle() {
    if (DateTime.now().difference(_lastSentAt) >= pingInterval) {
      _send(pingMessage());
    }
  }

  void _send(String message) {
    final channel = _channel;
    if (channel == null || link != CarLink.connected) {
      return;
    }
    try {
      channel.sink.add(message);
      _lastSentAt = DateTime.now();
    } on SocketException {
      _onClosed();
    } on StateError {
      _onClosed(); // sink 已經關了
    }
  }

  void _setLink(CarLink next) {
    if (link == next) {
      return;
    }
    link = next;
    if (next != CarLink.connected) {
      status = null;
    }
    if (!_disposed) {
      notifyListeners();
    }
  }

  @override
  void dispose() {
    _disposed = true;
    _reconnectTimer?.cancel();
    _pingTimer?.cancel();
    _lightTimer?.cancel();
    _closeChannel();
    super.dispose();
  }
}
