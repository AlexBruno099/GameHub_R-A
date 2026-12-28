import 'dart:io';

import 'package:flutter/rendering.dart';
import 'package:flutter/services.dart';
import 'package:flutter/widgets.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:gamehub_ra/ffi/gamehub_bindings.g.dart';
import 'package:gamehub_ra/ffi/native_player.dart';
import 'package:gamehub_ra/main.dart';
import 'package:gamehub_ra/player_controller.dart';

// The default test font is much wider than the one used by the application.
Future<void> loadRoboto() async {
  final fonts =
      '${Platform.environment['FLUTTER_ROOT']}/bin/cache/artifacts/material_fonts';
  final loader = FontLoader('Roboto');
  for (final name in ['Regular', 'Medium', 'Bold']) {
    final bytes = File('$fonts/Roboto-$name.ttf').readAsBytesSync();
    loader.addFont(Future.value(ByteData.sublistView(bytes)));
  }
  await loader.load();
}

void main() {
  setUpAll(loadRoboto);

  test('the generated ABI enums map native failures to user messages', () {
    expect(nativeError(gh_nds_result.GH_NDS_IO_ERROR.value), contains('.nds'));
    expect(
      nativeError(gh_nds_result.GH_NDS_ABI_MISMATCH.value),
      contains('incompatível'),
    );
  });

  testWidgets(
    'an absent bundle leaves launch disabled and explains the error',
    (tester) async {
      final empty = Directory.systemTemp.createTempSync('gamehub-test-');
      addTearDown(() => empty.deleteSync());
      await tester.pumpWidget(
        GameHubApp(
          openPlayer: () => NativePlayer.open(bundleDirectory: empty.path),
        ),
      );
      expect(find.byKey(const ValueKey('error')), findsOneWidget);
      expect(
        find.textContaining('Bibliotecas do emulador ausentes'),
        findsOneWidget,
      );
      expect(find.byKey(const ValueKey('top-lcd')), findsNothing);
    },
  );

  test(
    'an absent library is not treated as a playable native session',
    () async {
      final empty = Directory.systemTemp.createTempSync('gamehub-test-');
      addTearDown(() => empty.deleteSync());
      final controller = PlayerController(
        () => NativePlayer.open(bundleDirectory: empty.path),
      );
      expect(controller.available, isFalse);
      expect(controller.textureId, isNull);
      await controller.close();
      controller.dispose();
    },
  );

  for (final size in const [
    Size(660, 480),
    Size(979, 600),
    Size(1200, 800),
    Size(1920, 1080),
  ]) {
    testWidgets('controls fit a ${size.width}x${size.height} window', (
      tester,
    ) async {
      final empty = Directory.systemTemp.createTempSync('gamehub-test-');
      addTearDown(() => empty.deleteSync());
      tester.view
        ..devicePixelRatio = 1
        ..physicalSize = size;
      addTearDown(tester.view.reset);
      await tester.pumpWidget(
        GameHubApp(
          openPlayer: () => NativePlayer.open(bundleDirectory: empty.path),
          startupRom: '/tmp/um-nome-de-arquivo-bastante-longo-para-a-tela.nds',
        ),
      );
      expect(tester.takeException(), isNull);
      for (final label in ['Vertical', 'Horizontal', 'Escolher ROM']) {
        final text = tester.renderObject<RenderParagraph>(find.text(label));
        expect(text.didExceedMaxLines, isFalse);
        expect(text.size.height, lessThan(24));
      }
      for (final key in ['choose-rom', 'start', 'pause', 'resume', 'end']) {
        final rect = tester.getRect(find.byKey(ValueKey(key)));
        expect((Offset.zero & size).contains(rect.topLeft), isTrue);
        expect((Offset.zero & size).contains(rect.bottomRight), isTrue);
      }
    });
  }
}
