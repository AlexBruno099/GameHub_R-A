# GameHub_R-A

**Emulador de Nintendo DS para PC — especificação de implementação v1.0 (proposta)**

GameHub_R-A será um aplicativo desktop de emulação geral de Nintendo DS, com interface original, biblioteca de jogos, controle das duas telas, compatibilidade com ROMs .nds fornecidas pelo usuário e opções de aprimoramento gráfico. Inazuma Eleven (Super Onze) é um dos casos de validação, não uma restrição à franquia.

## Escopo decidido

- V1: Linux e Windows x86-64. Começar no ambiente Linux de desenvolvimento e validar Windows em máquina ou CI apropriada.
- Interface Flutter Desktop; núcleo melonDS em C++, adaptado por uma biblioteca C-ABI e integrado por Dart FFI.
- Renderizador por software como baseline; OpenGL existente do núcleo para aprimoramento posterior.
- Áudio, teclado, mouse para touchscreen, saves persistentes; gamepad, layouts flexíveis e biblioteca visual na evolução do MVP.
- V1 não inclui Android, NDK, iOS, outros consoles, recompilação de jogos específicos, Vulkan novo, IA generativa, netplay ou alteração de assets comerciais.
- OpenGL em alta resolução e os filtros opcionais serão validados nas fases posteriores.

## Estado da entrega

**Ponte nativa e runner da Fase 1 validados no Linux x86-64 em Debug e Release.** O submódulo fixa o melonDS 1.1. O runner executou a fixture homebrew original por 300 frames e verificou o conteúdo das duas telas. No Windows x86-64, o build Release com MSVC compila e passa nos testes nativos; Debug está pendente. O aplicativo Flutter da Fase 2 executa a fixture em janela no Linux x86-64, com as duas telas, controles da sessão e seletor de ROM. Entrada, áudio e saves pertencem à Fase 3. [Auditoria técnica](docs/UPSTREAM_AUDIT.md) · [Registro de desenvolvimento](docs/IMPLEMENTATION_LOG.md)

## Estrutura recomendada do futuro repositório

```
GameHub_R-A/
├── README.md
├── AGENTS.md
├── docs/
│   ├── ARCHITECTURE.md
│   ├── CORE_INTEGRATION.md
│   ├── FLUTTER_FFI.md
│   ├── GRAPHICS.md
│   ├── PLATFORM.md
│   ├── TESTING.md
│   ├── ROADMAP.md
│   ├── BACKLOG.md
│   ├── SOURCES.md
│   ├── UPSTREAM_AUDIT.md
│   └── IMPLEMENTATION_LOG.md
├── app/              # Flutter Desktop
├── native/
│   ├── CMakeLists.txt  # Build da ponte e do runner
│   ├── include/        # C-ABI v1
│   ├── src/            # Ponte C++20 e adaptador melonDS
│   ├── tests/          # Runner headless, testes da ABI e fixture
│   └── vendor/melonDS/ # Submódulo fixado
├── scripts/          # Ferramentas e validação (a criar)
└── .github/workflows/  # CI (a criar)
```

## Como compilar e testar no Linux x86-64

Use CMake 3.20 ou posterior, um compilador com C++20 e Git. A suíte usa Python 3 e os utilitários `arm-none-eabi-as` e `arm-none-eabi-objcopy` para gerar a fixture.

```bash
git submodule update --init --recursive
cmake -S native -B build/native-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/native-debug --parallel
ctest --test-dir build/native-debug -C Debug --output-on-failure
build/native-debug/test_runner build/native-debug/tests/dual-screen.nds 300 --verify-dual-screen
```

A opção `--verify-dual-screen` é específica da fixture. Para uma ROM autorizada, informe o caminho e o número de frames para uma execução manual do núcleo. Use `-DBUILD_TESTING=OFF` para compilar a ponte e o runner sem gerar a fixture. A prova funcional desta fase é restrita ao homebrew do projeto. [Contrato do runner e critérios](docs/TESTING.md#runner-obrigatório)

## Como executar o aplicativo no Linux

Requer Flutter com suporte a Linux Desktop, Clang, Ninja, CMake, pkg-config e GTK 3 de desenvolvimento.

```bash
cd app
flutter build linux --release
build/linux/x64/release/bundle/gamehub_ra
```

## Documentação

- [Arquitetura](docs/ARCHITECTURE.md)
- [Integração do núcleo](docs/CORE_INTEGRATION.md)
- [Flutter e C-ABI](docs/FLUTTER_FFI.md)
- [Gráficos](docs/GRAPHICS.md)
- [Plataformas](docs/PLATFORM.md)
- [Testes](docs/TESTING.md)
- [Roadmap](docs/ROADMAP.md)
- [Backlog](docs/BACKLOG.md)
- [Fontes](docs/SOURCES.md)
- [Instruções para agentes](AGENTS.md)

## Licenciamento e uso

Projeto independente, não afiliado à Nintendo nem à equipe melonDS. O melonDS declara GPL-3.0-or-later; tratar a aplicação integrada como projeto compatível com GPL, preservar avisos, atribuições e obrigações de código-fonte correspondente antes de distribuir. A versão concreta das dependências e a licença do aplicativo deverão ser registradas antes do lançamento. Não incluir ROMs, BIOS ou firmware proprietários, músicas, capas ou assets comerciais; arquivos de jogos são fornecidos pelo usuário de forma autorizada. Testes de CI usam apenas fixtures próprias ou licenciadas para redistribuição.

## Revisão desta especificação

Consolidação dos três blocos de pesquisa do NotebookLM, adaptada à prioridade PC e ao nome GameHub_R-A. Foram substituídos exemplos não verificados de API por contratos propostos, eliminadas promessas de compatibilidade total, zero-copy garantido e 60 FPS de animação, e antecipados os testes de saves e threading.
