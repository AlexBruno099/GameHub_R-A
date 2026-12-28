import 'dart:ffi';
import 'dart:io';
import 'dart:isolate';
import 'dart:typed_data';

import 'package:ffi/ffi.dart';

import 'gamehub_bindings.g.dart';

typedef PlayerStatus = ({
  gh_player_state state,
  int result,
  int completed,
  int generation,
  int frame,
  int fpsMilli,
});

typedef FramePair = ({int generation, int frame, Uint8List pixels});

String nativeError(int code) => switch (gh_nds_result.fromValue(code)) {
  gh_nds_result.GH_NDS_IO_ERROR => 'Não foi possível abrir o arquivo .nds.',
  gh_nds_result.GH_NDS_INVALID_ROM =>
    'O arquivo está incompleto ou não é uma ROM Nintendo DS válida.',
  gh_nds_result.GH_NDS_UNSUPPORTED =>
    'Este modo de console não está disponível. Selecione uma ROM Nintendo DS.',
  gh_nds_result.GH_NDS_INVALID_STATE =>
    'A sessão não está pronta para esse comando.',
  gh_nds_result.GH_NDS_ABI_MISMATCH =>
    'A versão da biblioteca do emulador é incompatível com o aplicativo.',
  gh_nds_result.GH_NDS_CORE_ERROR => 'O núcleo interrompeu a emulação. Encerre a sessão e tente abrir a ROM novamente.',
  _ => 'O núcleo não conseguiu concluir a operação (código $code).',
};

class NativePlayer {
  NativePlayer._(this._library, this._bindings, this._handle)
    : _status = calloc<gh_player_status>();

  factory NativePlayer.open({String? bundleDirectory}) {
    final root =
        bundleDirectory ?? File(Platform.resolvedExecutable).parent.path;
    final String library;
    final String core;
    if (Platform.isLinux) {
      library = '$root/lib/libgamehub_player.so';
      core = '$root/lib/libgamehub_nds.so';
    } else if (Platform.isWindows) {
      library = '$root/gamehub_player.dll';
      core = '$root/gamehub_nds.dll';
    } else {
      throw StateError('O GameHub R-A requer Linux ou Windows.');
    }
    final GameHubBindings native;
    final GameHubBindings player;
    try {
      native = GameHubBindings(DynamicLibrary.open(core));
      player = GameHubBindings(DynamicLibrary.open(library));
    } on ArgumentError {
      throw StateError(
        'Bibliotecas do emulador ausentes ou ilegíveis no bundle.',
      );
    }
    try {
      if (native.gh_nds_abi_version() != GH_NDS_ABI_VERSION ||
          player.gh_player_abi_version() != GH_PLAYER_ABI_VERSION ||
          sizeOf<gh_nds_status>() != 32 ||
          sizeOf<gh_nds_video_info>() != 40 ||
          sizeOf<gh_player_status>() != 40) {
        throw StateError(nativeError(gh_nds_result.GH_NDS_ABI_MISMATCH.value));
      }
    } on ArgumentError {
      throw StateError('O bundle não contém as funções nativas esperadas.');
    }
    final out = calloc<Pointer<gh_player>>();
    try {
      _check(player.gh_player_create(GH_PLAYER_ABI_VERSION, out));
      return NativePlayer._(library, player, out.value);
    } finally {
      calloc.free(out);
    }
  }

  final String _library;
  final GameHubBindings _bindings;
  final Pointer<gh_player_status> _status;
  Pointer<gh_player> _handle;
  Future<void>? _disposing;

  Pointer<gh_player> get _liveHandle {
    if (_handle == nullptr) throw StateError('A sessão foi liberada.');
    return _handle;
  }

  int get address => _liveHandle.address;

  PlayerStatus get status {
    final handle = _liveHandle; // Throws before touching the freed buffer.
    _status.ref.struct_size = sizeOf<gh_player_status>();
    _check(_bindings.gh_player_read_status(handle, _status));
    final value = _status.ref;
    return (
      state: gh_player_state.fromValue(value.state),
      result: value.result,
      completed: value.completed,
      generation: value.generation,
      frame: value.frame,
      fpsMilli: value.fps_milli,
    );
  }

  int submit(gh_player_action action, {String? path}) {
    final input = path?.toNativeUtf8(allocator: calloc);
    final ticket = calloc<Uint64>();
    try {
      _check(
        _bindings.gh_player_submit(
          _liveHandle,
          action.value,
          input?.cast<Char>() ?? nullptr,
          ticket,
        ),
      );
      return ticket.value;
    } finally {
      if (input != null) calloc.free(input);
      calloc.free(ticket);
    }
  }

  FramePair copyVideo() {
    final info = calloc<gh_nds_video_info>();
    final rgba = calloc<Uint8>(GH_PLAYER_FRAME_BYTES);
    try {
      info.ref.struct_size = sizeOf<gh_nds_video_info>();
      _check(
        _bindings.gh_player_copy_video(
          _liveHandle,
          rgba,
          GH_PLAYER_FRAME_BYTES,
          info,
        ),
      );
      final view = info.ref;
      if (view.width != 256 ||
          view.height != 192 ||
          view.stride_bytes != 1024 ||
          view.screen_bytes * 2 != GH_PLAYER_FRAME_BYTES ||
          view.pixel_format != gh_nds_pixel_format.GH_NDS_RGBA8888.value) {
        throw StateError(
          'Formato de vídeo retornado pelo núcleo é incompatível.',
        );
      }
      return (
        generation: view.generation,
        frame: view.frame_number,
        pixels: Uint8List.fromList(rgba.asTypedList(GH_PLAYER_FRAME_BYTES)),
      );
    } finally {
      calloc.free(rgba);
      calloc.free(info);
    }
  }

  Future<void> dispose() => _disposing ??= _dispose();

  Future<void> _dispose() async {
    final pointer = _handle;
    if (pointer == nullptr) return;
    _handle = nullptr;
    _bindings.gh_player_close(pointer);
    calloc.free(_status);
    await _releaseOnBackground(_library, pointer.address);
  }
}

void _check(int code) {
  if (code != gh_nds_result.GH_NDS_OK.value) {
    throw StateError(nativeError(code));
  }
}

// Joining the native worker can wait for the current frame or file read.
Future<void> _releaseOnBackground(String library, int address) => Isolate.run(
  () =>
      GameHubBindings(DynamicLibrary.open(library))
          .gh_player_release(Pointer<gh_player>.fromAddress(address)),
);
