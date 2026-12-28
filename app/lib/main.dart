import 'dart:io';

import 'package:material_ui/material_ui.dart';

import 'ffi/native_player.dart';
import 'player_screen.dart';

void main(List<String> args) {
  WidgetsFlutterBinding.ensureInitialized();
  final startupRom = args.length >= 2 && args[0] == '--rom' ? args[1] : null;
  runApp(
    GameHubApp(
      openPlayer: NativePlayer.open,
      startupRom: startupRom,
      startImmediately: args.length == 3 && args[2] == '--start',
    ),
  );
}

class GameHubApp extends StatelessWidget {
  const GameHubApp({
    super.key,
    required this.openPlayer,
    this.startupRom,
    this.startImmediately = false,
  });

  final NativePlayer Function() openPlayer;
  final String? startupRom;
  final bool startImmediately;

  @override
  Widget build(BuildContext context) => MaterialApp(
    debugShowCheckedModeBanner: false,
    title: 'GameHub R-A',
    theme: playerTheme(),
    home: PlayerScreen(
      openPlayer: openPlayer,
      startupRom: startupRom,
      startupName: startupRom == null
          ? null
          : File(startupRom!).uri.pathSegments.last,
      startImmediately: startImmediately,
    ),
  );
}
