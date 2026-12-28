import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';

import 'ffi/gamehub_bindings.g.dart';
import 'ffi/native_player.dart';

class PlayerController extends ChangeNotifier {
  PlayerController(NativePlayer Function() open) {
    try {
      _player = open();
      _timer = Timer.periodic(const Duration(milliseconds: 16), (_) => _poll());
    } on StateError catch (error) {
      _error = error.message.toString();
    }
  }

  static const _channel = MethodChannel('dev.gamehub/video');
  NativePlayer? _player;
  Timer? _timer;
  Future<void>? _videoUpdate;
  Future<void>? _closing;
  int? _pending;
  final Stopwatch _waiting = Stopwatch();
  (int, int)? _presented;
  int? _textureId;
  var _state = gh_player_state.GH_PLAYER_IDLE;
  int _fpsMilli = 0;
  int _lastResult = 0;
  String? _error;
  String? _romPath;
  String? _romName;
  bool _textureFailed = false;
  bool _disposed = false;

  bool get available => _player != null;
  bool get busy => _pending != null;
  gh_player_state get state => _state;
  double get fps => _fpsMilli / 1000;
  int? get textureId => _textureId;
  String? get error => _error;
  String? get romName => _romName;
  bool get hasRom => _romPath != null;
  bool get playing => _state == gh_player_state.GH_PLAYER_RUNNING;
  bool get paused => _state == gh_player_state.GH_PLAYER_PAUSED;
  bool get idle => _state == gh_player_state.GH_PLAYER_IDLE;

  void select(String path, String name) {
    if (!idle || busy) return;
    _romPath = path;
    _romName = name;
    _error = null;
    notifyListeners();
  }

  void showSelectionError() {
    if (_disposed) return;
    _error = 'Não foi possível abrir o seletor de arquivos.';
    notifyListeners();
  }

  void start() => _submit(gh_player_action.GH_PLAYER_START, path: _romPath);
  void pause() => _submit(gh_player_action.GH_PLAYER_PAUSE);
  void resume() => _submit(gh_player_action.GH_PLAYER_RESUME);
  void reset() => _submit(gh_player_action.GH_PLAYER_RESET);
  void end() => _submit(gh_player_action.GH_PLAYER_END);

  void _submit(gh_player_action action, {String? path}) {
    final player = _player;
    if (player == null || busy || _disposed) return;
    try {
      _error = null;
      _pending = player.submit(action, path: path);
      _waiting
        ..reset()
        ..start();
      if (action == gh_player_action.GH_PLAYER_START) _textureFailed = false;
    } on StateError catch (error) {
      _error = error.message.toString();
    }
    notifyListeners();
  }

  void _poll() {
    final player = _player;
    if (player == null || _disposed) return;
    final snapshot = player.status;
    final pending = _pending;
    final completed = pending != null && snapshot.completed >= pending;
    final notice =
        pending != null &&
        !completed &&
        _waiting.elapsed.inSeconds >= 10 &&
        _error == null;
    final refresh =
        _state != snapshot.state ||
        _fpsMilli != snapshot.fpsMilli ||
        completed ||
        notice;
    if (completed) {
      _pending = null;
      _waiting.stop();
      _error = snapshot.result == 0 ? null : nativeError(snapshot.result);
    } else if (_lastResult != snapshot.result && snapshot.result != 0) {
      _error = nativeError(snapshot.result);
    } else if (notice) {
      _error = 'O núcleo ainda está processando o comando.';
    }
    final changed = _lastResult != snapshot.result;
    _state = snapshot.state;
    _fpsMilli = snapshot.fpsMilli;
    _lastResult = snapshot.result;
    if (refresh || changed) notifyListeners();

    final frame = (snapshot.generation, snapshot.frame);
    if (_videoUpdate == null &&
        (snapshot.frame == 0
            ? _textureId != null
            : !_textureFailed && _presented != frame)) {
      final update = _syncVideo(player, frame);
      _videoUpdate = update;
      unawaited(update.whenComplete(() => _videoUpdate = null));
    }
  }

  Future<void> _syncVideo(NativePlayer player, (int, int) frame) async {
    try {
      if (frame.$2 == 0) {
        _textureId = null;
        _presented = null;
        if (!_disposed) notifyListeners();
        await _channel.invokeMethod<void>('detach');
        return;
      }
      final existing = _textureId;
      final id =
          existing ??
          await _channel.invokeMethod<int>('attach', player.address);
      if (id == null || id < 0) {
        throw StateError('O adaptador de vídeo não retornou uma textura.');
      }
      _textureId = id;
      if (_disposed) return;
      if (existing == null) notifyListeners();
      if (await _channel.invokeMethod<bool>('mark', id) != true) {
        throw StateError('O Flutter não aceitou o quadro de vídeo.');
      }
      _presented = frame;
    } catch (_) {
      _textureFailed = true;
      if (!_disposed) {
        _error = 'Não foi possível apresentar as telas do Nintendo DS.';
        notifyListeners();
      }
    }
  }

  Future<void> close() => _closing ??= _close();

  Future<void> _close() async {
    _disposed = true;
    _timer?.cancel();
    final player = _player;
    _player = null;
    await _videoUpdate;
    try {
      if (_textureId != null) await _channel.invokeMethod<void>('detach');
    } on PlatformException {
      // The registrar releases its own reference during engine shutdown.
    } finally {
      await player?.dispose();
    }
  }

  @override
  void dispose() {
    unawaited(close());
    super.dispose();
  }
}
