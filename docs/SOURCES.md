# GameHub_R-A — Fontes e pendências de auditoria

Fontes coletadas na pesquisa prévia e durante a revisão. A lista não equivale a validação de cada versão ou licença nem a compilação. Fontes primárias e documentação técnica são referência; a revisão escolhida deve ser registrada com SHA completo durante a fase 0.

| Referência | Link | Uso |
|---|---|---|
| melonDS oficial | https://github.com/melonDS-emu/melonDS | núcleo principal e licença declarada GPL-3.0-or-later |
| README melonDS | https://github.com/melonDS-emu/melonDS/blob/master/README.md | escopo de BIOS/boot, licença |
| CMake upstream | https://github.com/melonDS-emu/melonDS/blob/master/CMakeLists.txt | BUILD_QT_SDL, opções de build; target real requer auditoria |
| NDS.cpp upstream | https://github.com/melonDS-emu/melonDS/blob/master/src/NDS.cpp | NDS por instância, RunFrame, SetNDSCart, fluxo de boot/save |
| EmuThread upstream | https://github.com/melonDS-emu/melonDS/blob/master/src/frontend/qt_sdl/EmuThread.cpp | referência de execução por instância e sincronização |
| melonDS FAQ | https://melonds.kuribo64.net/faq.php | opções de software/OpenGL e resolução interna 3D, limites |
| GBATEK | https://problemkaputt.de/gbatek.htm | documentação de hardware: ARM946E-S, ARM7TDMI, 2 telas 256×192, memória, timings |
| Flutter | https://flutter.dev | SDK e interface |
| FFI Flutter | https://docs.flutter.dev/interop/bind-native-code | estratégia de binding e plugin |
| Widget Texture | https://api.flutter.dev/flutter/widgets/Texture-class.html | ID de textura registrado pelo embedder, não ponteiro FFI |
| Dart FFI | https://dart.dev/guides/libraries/c-interop | C ABI e interoperabilidade |
| CMake | https://cmake.org | ferramenta de build |
| AMD FSR 1 | https://gpuopen.com/fidelityfx-superresolution/ | técnica espacial, não IA |
| Anime4K | https://github.com/bloc97/Anime4K | estudo futuro de filtro; licença/implementação a verificar |
| DeSmuME | https://github.com/TASEmulators/desmume | comparações; não integrar sem licença auditada |
| NooDS | https://github.com/Hydr8gon/NooDS | referência alternativa de estrutura |
| SkyEmu | https://github.com/skylersaleh/SkyEmu | referência multissistema |
| Libretro | https://docs.libretro.com/ | referência de C-ABI modular |
| RetroArch | https://github.com/libretro/RetroArch | frontend de referência |
| IE Recomp | https://github.com/NassCT/ie-recomp | recompilação específica de jogos, não substitui emulador genérico; não integrar no MVP |

## O que foi estabelecido nesta revisão

- O frontend público do melonDS usa uma instância e RunFrame; a integração estática proposta pelo relatório anterior não deve ser copiada.
- O CMake upstream consultado tem opção BUILD_QT_SDL; consultar o target real e dependências na revisão escolhida.
- O registro de textura Flutter tem APIs por plataforma; FFI não garante zero-copy.
- FSR 1 é upscaling espacial.
- O Nintendo DS utiliza ARM946E-S e ARM7TDMI, com duas telas de 256×192.

## Resultado da Fase 0

O núcleo 1.1, os caminhos e assinaturas do código fixado, as licenças, a configuração sem frontend e a fixture selecionada estão na [auditoria upstream](UPSTREAM_AUDIT.md). A execução com renderer por software, os modos avançados e as medições de desempenho serão verificadas nos gates respectivos.

## Uso responsável

GameHub_R-A é independente, não afiliado à Nintendo ou melonDS. Não incluir jogos comerciais, BIOS, firmware, músicas, capas, código ou recursos cuja redistribuição não esteja autorizada. Preservar atribuição e condições de licenças de todas as dependências e do aplicativo integrado. Não alegar que este documento é parecer jurídico.
