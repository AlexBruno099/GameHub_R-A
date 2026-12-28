import 'dart:io';
import 'dart:typed_data';

import 'package:flutter/widgets.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gamehub_ra/ffi/gamehub_bindings.g.dart';
import 'package:gamehub_ra/ffi/native_player.dart';
import 'package:gamehub_ra/main.dart';
import 'package:integration_test/integration_test.dart';

final class _FrameColors {
  const _FrameColors(this.patch, this.top, this.bottom);

  factory _FrameColors.read(Uint8List data) {
    final bytes = ByteData.sublistView(data);
    return _FrameColors(
      bytes.getUint32(0, Endian.big),
      bytes.getUint32(90 * 1024 + 100 * 4, Endian.big),
      bytes.getUint32(196608 + 90 * 1024 + 100 * 4, Endian.big),
    );
  }

  final int patch, top, bottom;
}

Finder keyed(String name) => find.byKey(ValueKey(name));

Future<void> until(WidgetTester tester, bool Function() condition) async {
  final elapsed = Stopwatch()..start();
  while (!condition()) {
    if (elapsed.elapsed > const Duration(seconds: 12)) {
      fail('The real player did not reach the requested state.');
    }
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 25)),
    );
    await tester.pump(const Duration(milliseconds: 20));
  }
}

void main() {
  IntegrationTestWidgetsFlutterBinding.ensureInitialized();
  const location = String.fromEnvironment('GAMEHUB_FIXTURE');

  testWidgets('real Linux window, synchronized textures and player controls', (
    tester,
  ) async {
    expect(
      location,
      isNotEmpty,
      reason: 'Set GAMEHUB_FIXTURE to the authorized homebrew fixture.',
    );
    expect(File(location).existsSync(), isTrue);
    final native = NativePlayer.open();
    addTearDown(native.dispose);
    await tester.pumpWidget(
      GameHubApp(openPlayer: () => native, startupRom: location),
    );
    await tester.tap(keyed('start'));
    await until(
      tester,
      () => native.status.frame > 9 && keyed('top-lcd').evaluate().isNotEmpty,
    );

    final textureWidgets = tester
        .widgetList<Texture>(find.byType(Texture))
        .toList();
    expect(textureWidgets, hasLength(2));
    expect(textureWidgets[0].textureId, textureWidgets[1].textureId);
    final pair = native.copyVideo();
    final colors = _FrameColors.read(pair.pixels);
    expect(colors.top, 0xfb0000ff);
    expect(colors.bottom, 0x0000fbff);
    expect([0xfb0000ff, 0x00fb00ff], contains(colors.patch));
    await until(
      tester,
      () => _FrameColors.read(native.copyVideo().pixels).patch != colors.patch,
    );
    expect(_FrameColors.read(native.copyVideo().pixels).bottom, 0x0000fbff);
    await until(tester, () => native.status.fpsMilli > 0);

    final top = keyed('top-lcd');
    final bottom = keyed('bottom-lcd');
    expect(tester.getTopLeft(top).dx, lessThan(tester.getTopLeft(bottom).dx));
    await tester.tap(keyed('vertical'));
    await tester.pump();
    expect(tester.getTopLeft(top).dy, lessThan(tester.getTopLeft(bottom).dy));
    expect(tester.getSize(top).aspectRatio, closeTo(4 / 3, 0.01));
    await tester.tap(keyed('horizontal'));
    await tester.pump();
    expect(tester.getTopLeft(top).dx, lessThan(tester.getTopLeft(bottom).dx));

    await tester.tap(keyed('pause'));
    await until(
      tester,
      () => native.status.state == gh_player_state.GH_PLAYER_PAUSED,
    );
    final paused = native.status;
    await tester.runAsync(
      () => Future<void>.delayed(const Duration(milliseconds: 250)),
    );
    await tester.pump(const Duration(milliseconds: 250));
    expect(native.status.frame, paused.frame);
    await tester.tap(keyed('resume'));
    await until(tester, () => native.status.frame > paused.frame + 4);
    expect(native.status.generation, paused.generation);

    await tester.tap(keyed('reset'));
    await until(tester, () => native.status.generation > paused.generation);
    expect(native.status.frame, lessThan(paused.frame));
    await until(tester, () => native.status.frame > 9);
    expect(_FrameColors.read(native.copyVideo().pixels).top, 0xfb0000ff);
    await tester.tap(keyed('end'));
    await until(
      tester,
      () =>
          native.status.state == gh_player_state.GH_PLAYER_IDLE &&
          find.byType(Texture).evaluate().isEmpty,
    );
    expect(native.status.frame, 0);
    await tester.pumpWidget(const SizedBox.shrink());
  });

  testWidgets('an invalid ROM reports the native error and keeps the UI idle', (
    tester,
  ) async {
    final folder = Directory.systemTemp.createTempSync('gamehub-invalid-');
    addTearDown(() => folder.deleteSync(recursive: true));
    final rom = File('${folder.path}/inválida.nds')
      ..writeAsBytesSync(Uint8List(2048));
    final native = NativePlayer.open();
    addTearDown(native.dispose);
    await tester.pumpWidget(
      GameHubApp(openPlayer: () => native, startupRom: rom.path),
    );
    await tester.tap(keyed('start'));
    await until(tester, () => keyed('error').evaluate().isNotEmpty);
    expect(find.textContaining('não é uma ROM Nintendo DS válida'), findsOne);
    expect(native.status.state, gh_player_state.GH_PLAYER_IDLE);
    expect(find.byType(Texture), findsNothing);
    await tester.pumpWidget(const SizedBox.shrink());
  });

  testWidgets('repeated sessions in one window do not accumulate memory', (
    tester,
  ) async {
    final native = NativePlayer.open();
    addTearDown(native.dispose);
    await tester.pumpWidget(
      GameHubApp(openPlayer: () => native, startupRom: location),
    );
    var baseline = 0;
    for (var cycle = 0; cycle < 25; cycle++) {
      await tester.tap(keyed('start'));
      await until(
        tester,
        () => native.status.frame > 3 && keyed('top-lcd').evaluate().isNotEmpty,
      );
      await tester.tap(keyed('pause'));
      await until(
        tester,
        () => native.status.state == gh_player_state.GH_PLAYER_PAUSED,
      );
      await tester.pump();
      await tester.tap(keyed('resume'));
      await until(
        tester,
        () => native.status.state == gh_player_state.GH_PLAYER_RUNNING,
      );
      await tester.pump();
      await tester.tap(keyed('end'));
      await until(
        tester,
        () =>
            native.status.state == gh_player_state.GH_PLAYER_IDLE &&
            find.byType(Texture).evaluate().isEmpty,
      );
      if (cycle == 4) baseline = ProcessInfo.currentRss;
    }
    final growth = ProcessInfo.currentRss - baseline;
    debugPrint('session_cycles=25 rss_growth_kib=${growth ~/ 1024}');
    expect(growth, lessThan(64 << 20));
    await tester.pumpWidget(const SizedBox.shrink());
  });

  testWidgets('native players are released and reject later use', (
    tester,
  ) async {
    await tester.runAsync(() async {
      var baseline = 0;
      for (var cycle = 0; cycle < 25; cycle++) {
        final native = NativePlayer.open();
        native.submit(gh_player_action.GH_PLAYER_START, path: location);
        final elapsed = Stopwatch()..start();
        while (native.status.frame < 2) {
          if (elapsed.elapsed.inSeconds > 10) fail('Native start timed out.');
          await Future<void>.delayed(const Duration(milliseconds: 5));
        }
        await native.dispose();
        expect(() => native.status, throwsStateError);
        expect(native.copyVideo, throwsStateError);
        if (cycle == 4) baseline = ProcessInfo.currentRss;
      }
      final growth = ProcessInfo.currentRss - baseline;
      debugPrint('player_cycles=25 rss_growth_kib=${growth ~/ 1024}');
      expect(growth, lessThan(64 << 20));
    });
  });
}
