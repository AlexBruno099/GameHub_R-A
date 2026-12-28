# Registro de desenvolvimento

## 2026-12-28 — Fase 0

Host Ubuntu 26.04.1 LTS, Linux 7.0.0-48-generic, x86-64, Intel Core i5-13420H de 12 CPUs lógicas. Horário do host America/Sao_Paulo. Projeto iniciado em um repositório vazio com `main` sem commits. O ZIP passou em `unzip -t` (0). Foram lidos integralmente os 11 arquivos de documentação e importados para o workspace. A revisão abaixo é o estado local antes do primeiro commit.

### AUD-01 — Ambiente

| Comando | Saída e código |
|---|---|
| `cat /etc/os-release`, `uname -srmo`, `lscpu` | 0. Host conforme descrito acima. |
| `gcc --version`, `g++ --version`, `make --version`, `git --version` | 0. GCC/G++ 15.2.0, Make 4.4.1, Git 2.53.0. |
| `cmake --version`, `clang --version`, `ninja --version`, `pkg-config --version` no PATH original | 127. Ausentes no PATH. |
| `flutter doctor -v`, `dart --version` | 127. SDKs ausentes no PATH e nos locais de instalação consultados. A configuração do Flutter será validada com o app desktop. [Pré-requisitos Linux](https://docs.flutter.dev/platform-integration/linux/setup) |
| `command -v x86_64-w64-mingw32-g++ cl wine arm-none-eabi-gcc ndstool` | 1. Ferramentas ausentes no PATH. Build Windows e SDK de homebrew externo não foram executados. |
| `dpkg-query -W libgtk-3-0t64 libarchive13t64 libgl1 libzstd1 libsdl2-2.0-0` | 0. Runtimes GTK 3.24.52, libarchive 3.8.5, GLVND 1.7.0, Zstd 1.5.7 e SDL2 2.32.10. Os pacotes de desenvolvimento consultados para GTK, OpenGL, SDL2, libarchive e Zstd estavam ausentes. |
| `python3 --version`, `dpkg-query -W binutils libc6` | 0. Python 3.14.4, binutils do host 2.46 e glibc 2.43. |
| `cmake --version` com os pacotes extraídos | 0. CMake 4.2.3. |

Ferramentas usadas em diretório temporário. A partir de `apt-get --print-uris download`, os pacotes foram baixados por HTTPS, conferidos com `sha512sum --check` (0) e extraídos com `dpkg-deb -x` (0). O PATH e o LD_LIBRARY_PATH foram ajustados apenas nos comandos de auditoria. Pacotes usados: `cmake` e `cmake-data` 4.2.3-2ubuntu2, `libjsoncpp26` 1.9.6-5, `librhash1` 1.4.6-1.1 e `binutils-arm-none-eabi` 2.45.50.20251209-1ubuntu1+23build1. O probe de SDL2 por `ctypes.CDLL("libSDL2-2.0.so.0")`, `SDL_GetVersion` e `SDL_GetAudioDriver` terminou em 0 e listou PulseAudio, ALSA, sndio, PipeWire, DSP, disk e dummy. Nenhum dispositivo foi aberto.

### AUD-02 — Submódulo

`git ls-remote --symref https://github.com/melonDS-emu/melonDS.git HEAD 'refs/tags/*'` terminou em 0 e mostrou a tag `1.1` no SHA selecionado. `git submodule add --depth 1`, o fetch da tag, o checkout detached e o registro do gitlink terminaram em 0.

```bash
git ls-files --stage -- .gitmodules native/vendor/melonDS
git submodule status --recursive
git -C native/vendor/melonDS rev-parse HEAD
git -C native/vendor/melonDS status --porcelain
```

Os quatro comandos terminaram em 0. Modo `160000`, SHA `b86390e4428bf38ce4c1ce0e9ca446d6d25955e8`, tag local `1.1` e árvore upstream limpa. Também foi criado um repositório temporário vazio com somente `.gitmodules` e o mesmo gitlink. `git submodule update --init --depth 1 native/vendor/melonDS` terminou em 0 e buscou o SHA fixado no remoto oficial.

### AUD-03 — Núcleo headless

Comandos usados para configurar e compilar o target upstream a partir da raiz. `audit_dir` aponta para o diretório temporário da auditoria. Para reproduzir com CMake e GNU Make no PATH:

```bash
audit_dir=$(mktemp -d)
for config in Debug Release; do
  cmake -S native/vendor/melonDS -B "$audit_dir/core-$config" -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE="$config" -DBUILD_QT_SDL=OFF -DENABLE_OGLRENDERER=OFF \
    -DENABLE_JIT=OFF -DENABLE_GDBSTUB=OFF -DENABLE_LTO_RELEASE=OFF -DENABLE_LTO=OFF
  cmake --build "$audit_dir/core-$config" --target core --parallel 5
  ar t "$audit_dir/core-$config/src/libcore.a" | wc -l
  nm -C --defined-only "$audit_dir/core-$config/src/libcore.a" | rg ' T melonDS::NDS::RunFrame\(\)'
done
```

| Configuração | Configure | Build | Evidência |
|---|---:|---:|---|
| Debug | 0 | 0 | `libcore.a` de 17 MiB, 58 objetos, e `libteakra.a` de 39 MiB. `RunFrame()` definido. |
| Release | 0 | 0 | `libcore.a` de 2,3 MiB, 58 objetos, e `libteakra.a` de 5,2 MiB. `RunFrame()` definido. |

O CMake 4.2.3 emitiu aviso de depreciação sobre a compatibilidade com CMake anterior a 3.10 declarada por Teakra. A configuração e as compilações prosseguiram com a árvore upstream limpa. `nm -C -u` localizou símbolos de `melonDS::Platform` ainda exigidos pelo link final.

Uma segunda configuração em diretório temporário usou um projeto CMake mínimo com `add_subdirectory("${MELONDS_SOURCE}" upstream EXCLUDE_FROM_ALL)`. O comando terminou em 0:

```bash
cmake -S "$audit_dir/cmake-parent" -B "$audit_dir/cmake-parent-build" \
  -DMELONDS_SOURCE="$PWD/native/vendor/melonDS" -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_QT_SDL=OFF -DENABLE_OGLRENDERER=OFF -DENABLE_JIT=OFF \
  -DENABLE_GDBSTUB=OFF -DENABLE_LTO=OFF -DENABLE_LTO_RELEASE=OFF
```

O probe confirmou `core` como `STATIC_LIBRARY`, `POSITION_INDEPENDENT_CODE=ON`, dois diretórios de include e ausência do target executável `melonDS`. As assinaturas, dependências e decisões de integração estão na [auditoria](UPSTREAM_AUDIT.md).

### AUD-04 — Fixture própria

GNU assembler e objcopy ARM 2.45.50.20251209 (pacote extraído acima). Comandos executados da raiz com ambos no PATH:

```bash
python3 native/tests/fixtures/build_dual_screen.py "$audit_dir/dual-screen.nds"
python3 native/tests/fixtures/build_dual_screen.py "$audit_dir/dual-screen-rebuild.nds"
cmp "$audit_dir/dual-screen.nds" "$audit_dir/dual-screen-rebuild.nds"
sha256sum "$audit_dir/dual-screen.nds" "$audit_dir/dual-screen-rebuild.nds"
arm-none-eabi-as -o "$audit_dir/fixture-review.o" native/tests/fixtures/dual-screen.S
arm-none-eabi-objdump -r "$audit_dir/fixture-review.o"
```

Os seis comandos terminaram em 0. Os dois binários medem 131072 bytes e têm SHA-256 `2897118100406b538d85a9517b66ed2f5b88b1cf2f24d7c45f5de96b925128d5`. `objdump -r` identificou ELF ARM little-endian sem relocations no objeto de origem. Uma checagem independente em Python com `struct.unpack_from` e cálculo dos CRCs confirmou modo DS, game code `####`, área de logo zerada, CRCs `0xe155` e `0xe517` e limites das duas regiões de carga. ARM9 começa em `0x4000`, com 204 bytes e endereço `0x02000000`. ARM7 começa em `0x4200`, com 20 bytes e endereço `0x03800000`. `file` retornou `data` para a imagem sem logo. A imagem se destina ao direct boot e foi verificada pela estrutura do cabeçalho.

### Gate

AUD-01 a AUD-04 validados no escopo da Fase 0. A Fase 1 tem como gate a ligação da ponte e do runner e a execução real da fixture com verificação de 300 frames. Execução de ROM, áudio no dispositivo, build e execução no Windows e Flutter desktop seguem sem teste. Nenhum commit ou publicação foi feito.

## 2026-12-28 — Fase 1

Ubuntu 26.04.1 LTS, kernel Linux 7.0.0-48-generic, x86-64, Intel Core i5-13420H. GCC/G++ 15.2.0, CMake 4.2.3, GNU Make 4.4.1, Python 3.14.4 e binutils ARM 2.45.50.20251209. A execução reutilizou as ferramentas extraídas na Fase 0. O gitlink e o checkout do melonDS permaneceram em `b86390e4428bf38ce4c1ce0e9ca446d6d25955e8` (1.1) com a árvore upstream limpa.

### Build e verificação

Comandos executados da raiz, com CMake e as ferramentas ARM no PATH. No host de validação, o prefixo temporário usado foi `/tmp/gamehub-phase0.4lS7kQ/toolchain/usr`, com as bibliotecas da toolchain em `lib/x86_64-linux-gnu`.

```bash
cmake -S native -B build/native-debug -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build/native-debug --parallel 3
ctest --test-dir build/native-debug -C Debug --output-on-failure -V

cmake -S native -B build/native-release -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build/native-release --parallel 3
ctest --test-dir build/native-release -C Release --output-on-failure -V

for variant in debug release; do
    nm -D --defined-only "build/native-$variant/libgamehub_nds.so"
    nm -C --defined-only "build/native-$variant/libgamehub_nds.so" | rg ' [tT] melonDS::NDS::RunFrame\(\)'
    readelf -d "build/native-$variant/test_runner" | rg 'Shared library: \[libgamehub_nds.so\]'
    sha256sum "build/native-$variant/tests/dual-screen.nds"
done
git submodule status --recursive
git -C native/vendor/melonDS status --porcelain
```

| Configuração | CMake | Build | CTest | Resultado |
|---|---:|---:|---:|---|
| Debug com as correções locais | 0 | 0 | 0 | 4/4 testes em 11,44 s. Teste visual em 6,01 s. |
| Release com as correções locais | 0 | 0 | 0 | 4/4 testes em 3,19 s. Teste visual em 1,14 s. |
| Debug instrumentado com as correções locais | 0 | 0 | 0 | 4/4 testes em 66,41 s. Teste visual em 21,68 s. |
| Debug, referência antes das correções de sanitizers | 0 | 0 | 0 | 4/4 testes em 6,42 s. Teste visual em 3,60 s. |
| Release, referência antes das correções de sanitizers | 0 | 0 | 0 | 4/4 testes em 1,76 s. Teste visual em 0,58 s. |

Tempos de execução da suíte no host descrito. Os builds com as correções foram testados durante a compilação da árvore instrumentada. O runner usa step manual, sem limitar o relógio à cadência de apresentação. `nm` e `readelf` terminaram em 0, confirmando 11 exportações C, `melonDS::NDS::RunFrame()` dentro de `libgamehub_nds.so` e a dependência do runner nessa biblioteca compartilhada. A ponte usa C++20 e o núcleo upstream mantém C++17. O aviso de política antiga do CMake em Teakra permaneceu. Os dois builds finais não emitiram warnings do código próprio.

### Resultados por tarefa

| Tarefa | Evidência |
|---|---|
| CORE-01 | Build da biblioteca compartilhada vinculada ao `core` fixado e ao Teakra, com os símbolos reais de plataforma resolvidos. O runner carrega a biblioteca por seu caminho de build. |
| CORE-02 | ABI v1, layout confirmado por programa C11, rejeição de versões incompatíveis e verificação do conjunto de exportações ELF. O teste confirma que somente a thread proprietária pode executar ou destruir a sessão. |
| CORE-03 | Abertura em leitura, validação de cabeçalho, CRC e segmentos ARM e direct boot. O teste rejeitou arquivo inexistente e diretório com `GH_NDS_IO_ERROR`, e ROM vazia, truncada, com CRC incorreto, sem segmento ou com ponto de entrada inválido com `GH_NDS_INVALID_ROM`. Um cabeçalho de modo DSi exclusivo foi rejeitado com `GH_NDS_UNSUPPORTED`. Arquivo com caminho UTF-8 executou e permaneceu byte a byte idêntico. |
| CORE-04 | 300 frames efetivos em cada build, com avanço observado no contador do núcleo e alternância dos buffers exibidos. A prova visual observou nove mudanças do quadrado, espaçadas em 32 VBlanks. |
| CORE-05 | Duas telas de 256×192 RGBA8888 e stride de 1024 bytes, sequência e geração coerentes. Todos os pixels de 292 pares após aquecimento foram verificados. O teste de C confirmou rejeição de buffer curto, preservação de sentinelas e cópias consistentes após reset, recarga e recriação. |
| CORE-06 | O teste de C concluiu oito resets, unload/reload, destruição e recriação da sessão, além da destruição de uma segunda instância enquanto a primeira continuava. Uma tentativa de carga inválida preservou a primeira sessão e seu snapshot. Os mesmos testes passaram com ASan, LeakSanitizer e UBSan estritos após as correções locais. |

Saída registrada nos dois builds:

```text
result=pass mode=fixture frames=300 renderer=software width=256 height=192 stride=1024 checked_frames=292 patch_transitions=9 top_red=251,0,0,255 patch_green=0,251,0,255 bottom_blue=0,0,251,255
result=pass abi=1 resets=8 reloads=1 recreations=1 snapshots_match=yes
```

### Fixture e problemas corrigidos

- O primeiro build da ponte (`BUILD_TESTING=OFF`) configurou em 0 e terminou em 2 no link por divergência de assinatura no callback `Platform::AAC_DecodeFrame`. A implementação passou a usar a assinatura exata de `Platform.h`. A conversão de caminhos foi atualizada para C++20 e removemos um warning de tipos do status.
- O primeiro CTest Debug com a fixture da Fase 0 terminou em 8. O teste visual falhou e os dois outros testes passaram. A observação teve duas telas brancas mesmo com o contador do núcleo avançando. O layout da fixture própria foi corrigido, movendo o programa ARM9 para `0x8000`, fora da faixa de boot de cartucho usada por essa revisão. A mesma ponte executou a fixture corrigida com o padrão esperado. O submódulo, o código das CPUs da fixture e os critérios do teste visual foram preservados.
- A fixture corrigida tem game code `####`, modo DS e 131072 bytes. Os payloads ARM9 e ARM7 têm 204 e 20 bytes, em offsets `0x8000` e `0x8200`. O CRC do cabeçalho é `0xe3b2`. Os dois builds reproduziram o SHA-256 `98c1965b6295ceff8aacf2628155004c6b86a104bfb3ec7e6dcc633dadc4aeda`. A licença permanece 0BSD, e o binário é gerado no diretório de build. [Fonte da fixture](../native/tests/fixtures/dual-screen.S)

### ASan, LeakSanitizer e UBSan

O primeiro build completo com ASan e UBSan configurou e compilou em 0. O CTest com `UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1` terminou em 8 devido a acesso a RAM desalinhada no direct boot, em `src/NDS.cpp:2219`. A rodada de diagnóstico com `halt_on_error=0` no UBSan manteve o ASan e a detecção de vazamentos ativos e terminou em 8. Confirmou acessos desalinhados no caminho do interpretador e um vazamento de 8192 bytes por instância destruída, originado em `SPU::InitOutput()` (`src/SPU.cpp:1084`).

O [patch local](../native/melonds-1.1-runtime.patch) alinha os arrays de RAM do interpretador em `src/ARMJIT_Memory.h` e adiciona a liberação de `OutputBuffer` em `SPU::~SPU()`. O CMake o aplica somente na cópia de build exportada do commit fixado. SHA-256 do patch `a0021c67a4c4e1ff9c5da670d66d1903c2a3156267c17cd03228ff5544d7b115`. `git -C native/vendor/melonDS apply --check ../../melonds-1.1-runtime.patch` terminou em 0 e o submódulo continuou limpo. Em cada configuração, a comparação dos 734 arquivos versionados da árvore preparada com o checkout confirmou diferenças somente nesses dois arquivos.

Comandos para revalidar a árvore preparada com os sanitizers:

```bash
cmake -S native -B build/native-sanitize -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON \
  '-DCMAKE_C_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  '-DCMAKE_CXX_FLAGS=-fsanitize=address,undefined -fno-omit-frame-pointer' \
  -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined \
  -DCMAKE_SHARED_LINKER_FLAGS=-fsanitize=address,undefined
cmake --build build/native-sanitize --parallel 3
ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \
UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 \
  ctest --test-dir build/native-sanitize -C Debug --output-on-failure -V
```

Os três comandos terminaram em 0. A suíte instrumentada executou os 300 frames e o teste de ciclo de vida, sem diagnóstico de ASan, LeakSanitizer ou UBSan. Os logs locais das rodadas finais estão em `build/phase1-logs`, com sufixo `-patched.log`.

### Arquivos da Fase 1

| Área | Arquivos |
|---|---|
| Build | `.gitignore`, `native/CMakeLists.txt`, `native/melonds-1.1-runtime.patch` e `native/src/gamehub_nds.map`. |
| Ponte | `native/include/gamehub_nds.h`, `native/src/session.cpp`, `native/src/melonds_adapter.h`, `native/src/melonds_adapter.cpp` e `native/src/melonds_platform.cpp`. |
| Runner e suíte | `native/tests/CMakeLists.txt`, `native/tests/test_runner.cpp`, `native/tests/test_bridge.c`, `native/tests/check_cli.py` e `native/tests/check_exports.cmake`. |
| Fixture | `native/tests/fixtures/dual-screen.S` e `native/tests/fixtures/build_dual_screen.py`. |
| Documentação | `README.md`, `docs/BACKLOG.md`, `docs/CORE_INTEGRATION.md`, `docs/IMPLEMENTATION_LOG.md`, `docs/TESTING.md` e `docs/UPSTREAM_AUDIT.md`. |

### Limites da validação

O gate da Fase 1 foi validado no Linux x86-64 e o trabalho permanece nessa fase. O baseline executa em modo Nintendo DS, com FreeBIOS upstream, firmware gerado, renderização por software e CPU em interpretador. A prova funcional usa somente a fixture original. ROMs comerciais, BIOS e firmware externos, áudio em dispositivo e persistência de saves seguem sem validação. O Windows x86-64 está pendente por falta de ambiente nativo. As alterações estão no workspace local, sem commit.

## 2026-12-28 — Fase 2

Mesmo host da Fase 1. Flutter 3.50.4 (revisão `fd84ba6db8`), Dart 3.14.4, Clang 21.1.8. A Fase 1 foi consolidada no commit local `505e8ef`. O submódulo permaneceu em `b86390e4428bf38ce4c1ce0e9ca446d6d25955e8`, sem alterações. O Codex iniciou a fase e o Claude Code a concluiu a partir dos arquivos e logs locais.

### Implementação

| Tarefa | Resultado |
|---|---|
| UI-01 | App em `app/` com tema escuro, layouts horizontal e vertical, controles da sessão, FPS e mensagens de erro. |
| FFI-01 | Bindings gerados por ffigen a partir de `gamehub_nds.h` e `gamehub_player.h`. O app confere as duas versões de ABI e o tamanho das três structs ao carregar as bibliotecas do bundle. |
| FFI-02 | `gamehub_player` executa o núcleo em uma `std::thread` própria, que cria, usa e destrói a sessão. O Dart só envia comandos e lê estado. O `join` final ocorre fora da thread da interface. |
| UI-02 | Uma textura de 256×384 contém o par de telas do mesmo snapshot, copiado sob o mesmo lock. Difere das duas texturas previstas em FLUTTER_FFI para impedir telas de quadros diferentes. |
| ROM-01 | Seletor nativo filtrado por `.nds`, com os erros do núcleo traduzidos. |

### Falhas encontradas e corrigidas

- **Uma ROM inválida encerrava o aplicativo com SIGABRT.** `libflutter_linux_gtk.so` exporta `_Unwind_RaiseException` do LLVM e se antepunha à `libgcc_s`. A `libstdc++` misturava os dois unwinders e qualquer exceção C++ do núcleo terminava o processo. O runner agora vincula `libgcc_s` antes do Flutter. Os testes nativos não detectam o caso, pois não carregam o engine. O teste de integração passou a cobri-lo.
- **Uma linha da tela inferior aparecia na base da superior** no layout vertical, por recorte em pixel fracionário. As telas agora têm dimensões múltiplas de 4×3 pixels físicos e são pintadas em coordenadas inteiras.
- O rótulo "Horizontal" era truncado no painel lateral. O painel foi alargado e o teste de widget verifica o texto.
- `NativePlayer.status` escrevia em memória liberada quando chamado após `dispose`. O handle agora é validado antes.

### Validação

| Verificação | Resultado |
|---|---|
| CTest Debug, Release e ASan + LeakSanitizer + UBSan | 5/5 em cada: os quatro testes da Fase 1 e o worker. |
| Worker com ThreadSanitizer | Aprovado sem diagnóstico, com 2724 snapshots lidos em concorrência. |
| `flutter analyze` | Sem ocorrências. |
| `flutter test` | 7/7, com janelas de 660×480 a 1920×1080. |
| Integração em janela Linux, Debug | 4/4: cores das duas telas, layouts, pausa, retomada, reset, encerramento, ROM inválida e ciclos repetidos. |
| Memória, 25 sessões na mesma janela | +10,6 MiB de RSS após a quinta sessão. |
| Memória, 25 players criados e destruídos | +1,6 MiB de RSS após o quinto. |
| Release em execução contínua por 99 s | RSS entre 323 e 378 MiB, sem tendência de crescimento. |
| Capturas do Release | Aprovadas por `verify_capture.py` em 1200×800, 1000×850, 660×480 e em pausa. |
| Fechamento da janela com `WM_DELETE_WINDOW` | Código de saída 0. |
| Seletor GTK | A fixture foi escolhida no diálogo e executada. |

![Layout horizontal](evidence/fase2-horizontal.png)
![Layout vertical](evidence/fase2-vertical.png)
![ROM inválida](evidence/fase2-rom-invalida.png)

Uma rodada intermediária do teste de janela excedeu o tempo limite, com o host sem swap livre e load acima de 200. As capturas verticais dessa rodada falharam pelo defeito de recorte. As rodadas posteriores às correções passaram.

### Reprodução

Com Flutter, Clang, Ninja, CMake e GTK 3 no PATH, e a fixture gerada pelo build nativo:

```bash
cd app
flutter analyze
flutter test
flutter test integration_test/player_window_test.dart -d linux \
  --dart-define=GAMEHUB_FIXTURE="$PWD/../build/native-release/tests/dual-screen.nds"
flutter build linux --release
build/linux/x64/release/bundle/gamehub_ra --rom ../build/native-release/tests/dual-screen.nds --start
```

Os logs locais estão em `build/phase2-logs`.

### Limites da validação

- O código Windows existe, mas não foi compilado nem executado.
- As janelas foram testadas em Xvfb com renderização OpenGL por CPU. GPU física, Wayland e escala de tela fracionária não foram testados.
- Nenhuma ROM comercial foi fornecida ou testada.
- Áudio, entrada e saves pertencem à Fase 3, que não foi iniciada.
- Flutter e as demais ferramentas estão em `/tmp/gamehub-phase0.4lS7kQ` e `/tmp/gamehub-phase2-tools`, e serão perdidos quando `/tmp` for limpo.
- As alterações da Fase 2 estão no workspace local, sem commit.

## 2026-12-28 — Primeiro build no Windows

Windows 11 Pro 10.0.26300, MSVC 19.44 (Build Tools 2022), SDK 10.0.22621.0, CMake 3.31.6, Flutter 3.50.4, Arm GNU Toolchain 12.2. Base: commit `6af5a83`. Submódulo inalterado.

### Correções

- `native/melonds-1.1-msvc.patch`, aplicado somente com MSVC: remove o include sem uso de `dirent.h` e a flag `-Og`, e substitui arrays de tamanho variável, `asm volatile` e a captura de `DSi` em lambdas genéricas.
- `native/src/msvc_compat.h`, incluído à força no núcleo e na ponte: equivalentes MSVC dos builtins e atributos do GCC.
- `native/CMakeLists.txt`: C++20 no núcleo com MSVC e exportação do melonDS sem conversão de fim de linha. `.gitattributes` mantém os patches em LF.
- `test_runner`: argumentos convertidos para UTF-8 no Windows. Antes, um caminho com `ç` falhava.
- Runner Windows do app: vínculo com `flutter_wrapper_plugin`, que faltava na ligação.

### Validação

| Verificação | Resultado |
|---|---|
| CTest Release | 4/4. O teste de símbolos exportados existe só no Linux. |
| `flutter analyze` e `flutter test` | Sem ocorrências; 7/7. |
| `flutter build windows --release` | Concluído. |
| ROM comercial fornecida pelo usuário, no runner | 1800 frames em 11,1 s. |
| A mesma ROM no aplicativo | Vídeo de abertura exibido, 59,3 FPS na captura feita após cerca de 15 s. |

### Reprodução

```powershell
cmake -S native -B build/native -G "Visual Studio 17 2022" -A x64
cmake --build build/native --config Release --parallel
ctest --test-dir build/native -C Release --output-on-failure
cd app
flutter build windows --release
```

### Limites da validação

- Debug, sanitizers, teste de integração em janela e execução prolongada não foram feitos no Windows.
- O build Linux não foi repetido após as mudanças em `native/CMakeLists.txt` e `test_runner.cpp`.
- Entrada, áudio e saves seguem pendentes para a Fase 3.
