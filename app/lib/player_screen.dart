import 'dart:math' as math;
import 'dart:ui' as ui;

import 'package:file_selector/file_selector.dart';
import 'package:flutter/rendering.dart';
import 'package:material_ui/material_ui.dart';

import 'ffi/gamehub_bindings.g.dart';
import 'ffi/native_player.dart';
import 'player_controller.dart';

const _background = Color(0xff0b1017);
const _panel = Color(0xff131c27);
const _well = Color(0xff090e15);
const _border = Color(0xff253445);
const _muted = Color(0xffa6b4c5);
const _white = Color(0xffeef3f9);
const _mint = Color(0xff67e8ba);
const _orange = Color(0xffffb375);

ThemeData playerTheme() => ThemeData(
  useMaterial3: true,
  brightness: Brightness.dark,
  scaffoldBackgroundColor: _background,
  colorScheme: const ColorScheme.dark(
    primary: _mint,
    onPrimary: Color(0xff0b211c),
    surface: _panel,
    onSurface: _white,
    outline: _border,
    error: Color(0xffffa5a0),
  ),
  filledButtonTheme: FilledButtonThemeData(
    style: FilledButton.styleFrom(
      shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(9)),
      minimumSize: const Size(0, 44),
    ),
  ),
  outlinedButtonTheme: OutlinedButtonThemeData(
    style: OutlinedButton.styleFrom(
      shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(9)),
      side: const BorderSide(color: _border),
      minimumSize: const Size(0, 44),
      foregroundColor: _white,
    ),
  ),
);

enum ScreenLayout { vertical, horizontal }

class PlayerScreen extends StatefulWidget {
  const PlayerScreen({
    super.key,
    required this.openPlayer,
    this.startupRom,
    this.startupName,
    this.startImmediately = false,
  });

  final NativePlayer Function() openPlayer;
  final String? startupRom;
  final String? startupName;
  final bool startImmediately;

  @override
  State<PlayerScreen> createState() => _PlayerScreenState();
}

class _PlayerScreenState extends State<PlayerScreen> {
  late final PlayerController _player;
  late final AppLifecycleListener _lifecycle;
  var _layout = ScreenLayout.horizontal;
  bool _selecting = false;

  @override
  void initState() {
    super.initState();
    _player = PlayerController(widget.openPlayer);
    _lifecycle = AppLifecycleListener(
      onExitRequested: () async {
        await _player.close();
        return ui.AppExitResponse.exit;
      },
    );
    if (widget.startupRom case final path?) {
      _player.select(path, widget.startupName ?? 'ROM local');
      if (widget.startImmediately) _player.start();
    }
  }

  @override
  void dispose() {
    _lifecycle.dispose();
    _player.dispose();
    super.dispose();
  }

  Future<void> _chooseRom() async {
    setState(() => _selecting = true);
    try {
      final file = await openFile(
        acceptedTypeGroups: const [
          XTypeGroup(label: 'ROM Nintendo DS', extensions: ['nds']),
        ],
      );
      if (mounted && file != null) _player.select(file.path, file.name);
    } on Exception {
      if (mounted) _player.showSelectionError();
    } finally {
      if (mounted) setState(() => _selecting = false);
    }
  }

  @override
  Widget build(BuildContext context) => ListenableBuilder(
    listenable: _player,
    builder: (context, _) => Scaffold(
      body: SafeArea(
        child: LayoutBuilder(
          builder: (context, constraints) {
            final wide = constraints.maxWidth >= 980;
            final tools = _SessionTools(
              player: _player,
              selected: _layout,
              onSelect:
                  _player.available &&
                      _player.idle &&
                      !_player.busy &&
                      !_selecting
                  ? _chooseRom
                  : null,
              onLayout: (layout) => setState(() => _layout = layout),
              wide: wide,
            );
            return Padding(
              padding: EdgeInsets.fromLTRB(
                wide ? 32 : 18,
                wide ? 24 : 14,
                wide ? 32 : 18,
                wide ? 24 : 14,
              ),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  _TitleBar(player: _player),
                  const SizedBox(height: 16),
                  if (!wide) ...[tools, const SizedBox(height: 12)],
                  Expanded(
                    child: Row(
                      crossAxisAlignment: CrossAxisAlignment.stretch,
                      children: [
                        Expanded(
                          child: _VideoSurface(
                            textureId: _player.textureId,
                            layout: _layout,
                            ready: _player.hasRom,
                            busy: _player.busy,
                            engineAvailable: _player.available,
                          ),
                        ),
                        if (wide) ...[
                          const SizedBox(width: 18),
                          SizedBox(width: 276, child: tools),
                        ],
                      ],
                    ),
                  ),
                  const SizedBox(height: 12),
                  _Transport(player: _player),
                  if (_player.error case final message?)
                    Padding(
                      padding: const EdgeInsets.only(top: 8),
                      child: _ErrorMessage(message: message),
                    ),
                ],
              ),
            );
          },
        ),
      ),
    ),
  );
}

BoxDecoration _frame(Color fill, {double radius = 12}) => BoxDecoration(
  color: fill,
  border: Border.all(color: _border),
  borderRadius: BorderRadius.circular(radius),
);

class _TitleBar extends StatelessWidget {
  const _TitleBar({required this.player});
  final PlayerController player;

  @override
  Widget build(BuildContext context) {
    final status = player.busy
        ? 'Processando'
        : switch (player.state) {
            gh_player_state.GH_PLAYER_RUNNING => 'Em execução',
            gh_player_state.GH_PLAYER_PAUSED => 'Em pausa',
            gh_player_state.GH_PLAYER_FAILED => 'Erro na sessão',
            _ => player.hasRom ? 'Pronto para iniciar' : 'Aguardando ROM',
          };
    final tint = player.busy || player.paused
        ? _orange
        : player.playing
        ? _mint
        : _muted;
    return Row(
      children: [
        Container(
          width: 46,
          height: 46,
          decoration: BoxDecoration(
            color: const Color(0xff18372f),
            borderRadius: BorderRadius.circular(12),
          ),
          child: const Icon(Icons.view_agenda_outlined, color: _mint, size: 24),
        ),
        const SizedBox(width: 12),
        const Expanded(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Text(
                'GameHub R-A',
                style: TextStyle(
                  fontSize: 24,
                  fontWeight: FontWeight.w700,
                  letterSpacing: -0.7,
                ),
              ),
              Text(
                'Nintendo DS',
                style: TextStyle(color: _muted, fontSize: 13),
              ),
            ],
          ),
        ),
        Container(
          padding: const EdgeInsets.symmetric(horizontal: 11, vertical: 9),
          decoration: _frame(_panel, radius: 8),
          child: Row(
            children: [
              Icon(Icons.circle, color: tint, size: 8),
              const SizedBox(width: 7),
              Text(status, style: TextStyle(color: tint, fontSize: 13)),
            ],
          ),
        ),
        const SizedBox(width: 8),
        Container(
          padding: const EdgeInsets.symmetric(horizontal: 11, vertical: 9),
          decoration: _frame(_panel, radius: 8),
          child: Text(
            player.playing && player.fps > 0
                ? '${player.fps.toStringAsFixed(1)} FPS'
                : '— FPS',
            key: const ValueKey('fps'),
            style: const TextStyle(
              fontSize: 13,
              fontFeatures: [ui.FontFeature.tabularFigures()],
            ),
          ),
        ),
      ],
    );
  }
}

class _SessionTools extends StatelessWidget {
  const _SessionTools({
    required this.player,
    required this.selected,
    required this.onSelect,
    required this.onLayout,
    required this.wide,
  });
  final PlayerController player;
  final ScreenLayout selected;
  final VoidCallback? onSelect;
  final ValueChanged<ScreenLayout> onLayout;
  final bool wide;

  @override
  Widget build(BuildContext context) {
    final layout = SegmentedButton<ScreenLayout>(
      showSelectedIcon: false,
      style: SegmentedButton.styleFrom(
        foregroundColor: _muted,
        selectedForegroundColor: _mint,
        selectedBackgroundColor: const Color(0xff19372f),
        side: const BorderSide(color: _border),
        tapTargetSize: MaterialTapTargetSize.shrinkWrap,
        padding: const EdgeInsets.symmetric(horizontal: 6),
      ),
      segments: const [
        ButtonSegment(
          value: ScreenLayout.vertical,
          label: Text('Vertical', key: ValueKey('vertical'), maxLines: 1),
          icon: Icon(Icons.view_agenda_outlined, size: 16),
        ),
        ButtonSegment(
          value: ScreenLayout.horizontal,
          label: Text('Horizontal', key: ValueKey('horizontal'), maxLines: 1),
          icon: Icon(Icons.view_week_outlined, size: 16),
        ),
      ],
      selected: {selected},
      onSelectionChanged: (values) => onLayout(values.single),
    );
    final choose = OutlinedButton.icon(
      key: const ValueKey('choose-rom'),
      onPressed: onSelect,
      icon: const Icon(Icons.folder_open_outlined, size: 19),
      label: const Text('Escolher ROM'),
    );
    final name = Text(
      player.romName ?? 'Nenhum arquivo selecionado',
      key: const ValueKey('rom-name'),
      maxLines: wide ? 2 : 1,
      overflow: TextOverflow.ellipsis,
      style: TextStyle(color: player.hasRom ? _white : _muted, fontSize: 13),
    );
    return Container(
      decoration: _frame(_panel),
      padding: EdgeInsets.all(wide ? 16 : 10),
      child: wide
          ? Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                const Text(
                  'Arquivo .nds',
                  style: TextStyle(fontWeight: FontWeight.w600),
                ),
                const SizedBox(height: 10),
                Container(
                  padding: const EdgeInsets.all(12),
                  decoration: _frame(_well, radius: 9),
                  child: Row(
                    children: [
                      const Icon(
                        Icons.description_outlined,
                        color: _mint,
                        size: 17,
                      ),
                      const SizedBox(width: 8),
                      Expanded(child: name),
                    ],
                  ),
                ),
                const SizedBox(height: 8),
                choose,
                const Padding(
                  padding: EdgeInsets.symmetric(vertical: 14),
                  child: Divider(height: 1, color: _border),
                ),
                const Text(
                  'Layout das telas',
                  style: TextStyle(fontWeight: FontWeight.w600),
                ),
                const SizedBox(height: 10),
                layout,
              ],
            )
          : Row(
              children: [
                choose,
                const SizedBox(width: 10),
                Expanded(child: name),
                const SizedBox(width: 8),
                layout,
              ],
            ),
    );
  }
}

class _VideoSurface extends StatelessWidget {
  const _VideoSurface({
    required this.textureId,
    required this.layout,
    required this.ready,
    required this.busy,
    required this.engineAvailable,
  });

  final int? textureId;
  final ScreenLayout layout;
  final bool ready;
  final bool busy;
  final bool engineAvailable;

  @override
  Widget build(BuildContext context) => Container(
    key: const ValueKey('video-surface'),
    decoration: _frame(_well),
    padding: const EdgeInsets.all(14),
    child: LayoutBuilder(
      builder: (context, constraints) {
        final id = textureId;
        if (id == null) {
          return Center(
            child: Column(
              mainAxisSize: MainAxisSize.min,
              children: [
                if (busy)
                  const SizedBox(
                    width: 30,
                    height: 30,
                    child: CircularProgressIndicator(strokeWidth: 2),
                  )
                else
                  const Icon(
                    Icons.view_agenda_outlined,
                    color: _mint,
                    size: 32,
                  ),
                const SizedBox(height: 12),
                Text(
                  !engineAvailable
                      ? 'Núcleo indisponível'
                      : busy
                      ? 'Preparando a sessão'
                      : ready
                      ? 'Inicie a ROM selecionada'
                      : 'Escolha um arquivo .nds para começar',
                  style: const TextStyle(color: _muted),
                ),
              ],
            ),
          );
        }
        final horizontal = layout == ScreenLayout.horizontal;
        const gap = 14.0;
        const label = 24.0;
        final cellWidth = horizontal
            ? (constraints.maxWidth - gap) / 2
            : constraints.maxWidth;
        final cellHeight = horizontal
            ? constraints.maxHeight
            : (constraints.maxHeight - gap) / 2;
        // Multiples of 4x3 physical pixels keep the exact DS aspect ratio.
        final ratio = MediaQuery.devicePixelRatioOf(context);
        final fit = math.min(cellWidth, (cellHeight - label) * 4 / 3);
        final width = math.max(0, (fit * ratio / 4).floor()) * 4 / ratio;
        final height = width * 3 / 4;
        return Center(
          child: Flex(
            direction: horizontal ? Axis.horizontal : Axis.vertical,
            mainAxisSize: MainAxisSize.min,
            children: [
              _ScreenTile(
                textureId: id,
                width: width,
                height: height,
                top: true,
              ),
              SizedBox(
                width: horizontal ? gap : 0,
                height: horizontal ? 0 : gap,
              ),
              _ScreenTile(
                textureId: id,
                width: width,
                height: height,
                top: false,
              ),
            ],
          ),
        );
      },
    ),
  );
}

class _ScreenTile extends StatelessWidget {
  const _ScreenTile({
    required this.textureId,
    required this.width,
    required this.height,
    required this.top,
  });
  final int textureId;
  final double width;
  final double height;
  final bool top;

  @override
  Widget build(BuildContext context) => Column(
    mainAxisSize: MainAxisSize.min,
    children: [
      SizedBox(
        height: 24,
        child: Text(
          top ? 'Tela superior' : 'Tela inferior',
          style: const TextStyle(
            color: _muted,
            fontSize: 12,
            letterSpacing: 0.35,
          ),
        ),
      ),
      SizedBox(
        key: ValueKey(top ? 'top-lcd' : 'bottom-lcd'),
        width: width,
        height: height,
        child: _PixelAligned(
          ratio: MediaQuery.devicePixelRatioOf(context),
          child: ClipRect(
            child: OverflowBox(
              alignment: top ? Alignment.topCenter : Alignment.bottomCenter,
              minWidth: width,
              maxWidth: width,
              minHeight: height * 2,
              maxHeight: height * 2,
              child: Texture(
                textureId: textureId,
                filterQuality: FilterQuality.none,
              ),
            ),
          ),
        ),
      ),
    ],
  );
}

/// Paints on whole physical pixels. Both screens share one texture, so a
/// fractional clip edge would show a line of the other screen.
class _PixelAligned extends SingleChildRenderObjectWidget {
  const _PixelAligned({required this.ratio, super.child});
  final double ratio;

  @override
  RenderObject createRenderObject(BuildContext context) =>
      _RenderPixelAligned(ratio);

  @override
  void updateRenderObject(BuildContext context, _RenderPixelAligned object) =>
      object.ratio = ratio;
}

class _RenderPixelAligned extends RenderProxyBox {
  _RenderPixelAligned(this._ratio);

  double _ratio;
  set ratio(double value) {
    if (_ratio == value) return;
    _ratio = value;
    markNeedsPaint();
  }

  @override
  void paint(PaintingContext context, Offset offset) {
    final origin = localToGlobal(Offset.zero);
    final snapped = Offset(
      (origin.dx * _ratio).roundToDouble() / _ratio,
      (origin.dy * _ratio).roundToDouble() / _ratio,
    );
    super.paint(context, offset + snapped - origin);
  }
}

class _Transport extends StatelessWidget {
  const _Transport({required this.player});
  final PlayerController player;

  @override
  Widget build(BuildContext context) {
    final usable = player.available && !player.busy;
    return Container(
      decoration: _frame(_panel),
      padding: const EdgeInsets.all(8),
      child: Center(
        child: Wrap(
          spacing: 7,
          runSpacing: 6,
          alignment: WrapAlignment.center,
          children: [
            FilledButton.icon(
              key: const ValueKey('start'),
              onPressed: usable && player.idle && player.hasRom
                  ? player.start
                  : null,
              icon: const Icon(Icons.play_arrow_rounded, size: 19),
              label: const Text('Iniciar'),
            ),
            OutlinedButton.icon(
              key: const ValueKey('pause'),
              onPressed: usable && player.playing ? player.pause : null,
              icon: const Icon(Icons.pause_rounded, size: 19),
              label: const Text('Pausar'),
            ),
            OutlinedButton.icon(
              key: const ValueKey('resume'),
              onPressed: usable && player.paused ? player.resume : null,
              icon: const Icon(Icons.play_arrow_outlined, size: 19),
              label: const Text('Continuar'),
            ),
            OutlinedButton.icon(
              key: const ValueKey('reset'),
              onPressed: usable && (player.playing || player.paused)
                  ? player.reset
                  : null,
              icon: const Icon(Icons.restart_alt_rounded, size: 19),
              label: const Text('Reiniciar'),
            ),
            OutlinedButton.icon(
              key: const ValueKey('end'),
              onPressed: usable && !player.idle ? player.end : null,
              icon: const Icon(Icons.stop_rounded, size: 19),
              label: const Text('Encerrar'),
            ),
          ],
        ),
      ),
    );
  }
}

class _ErrorMessage extends StatelessWidget {
  const _ErrorMessage({required this.message});
  final String message;

  @override
  Widget build(BuildContext context) => Semantics(
    liveRegion: true,
    child: Container(
      decoration: _frame(const Color(0xff351e24), radius: 8),
      padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 10),
      child: Text(
        message,
        key: const ValueKey('error'),
        style: const TextStyle(color: Color(0xffffb9b2)),
      ),
    ),
  );
}
