# GameHub R-A — aplicativo desktop

Interface Flutter do emulador. O núcleo nativo em `../native` é compilado junto com o aplicativo.

- `lib/ffi/`: bindings gerados (`dart run ffigen --config ffigen.yaml`) e acesso ao player nativo.
- `lib/player_controller.dart`: estado da sessão e atualização da textura.
- `lib/player_screen.dart`: interface.
- `native/` e `*/runner/video_channel.*`: textura de vídeo em cada plataforma.
- `tool/verify_capture.py`: verifica uma captura da fixture (requer Pillow).

Build, testes e limitações estão no [README principal](../README.md) e no [registro de implementação](../docs/IMPLEMENTATION_LOG.md).
