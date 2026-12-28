# GameHub_R-A — Integração do núcleo melonDS

## Objetivo

Compilar o melonDS real como dependência do adaptador de GameHub_R-A, sem reaproveitar a interface Qt/SDL como interface do produto. O wrapper será escrito em C++ moderno; o padrão C++ efetivo de cada target deve respeitar o upstream. O CMake público consultado anteriormente declara C++17 e opção BUILD_QT_SDL; não pressupor que o núcleo já é C++20.

## Fase 0: evidência obrigatória

- Consultar releases, código e documentação do [repositório](https://github.com/melonDS-emu/melonDS).
- Selecionar revisão reproduzível; fixar SHA completo em submódulo. Registrar SHA, tag se houver, licença, CMake mínimo, compiladores/dependências testados, data.
- Inspecionar CMakeLists.txt e src/CMakeLists.txt dessa revisão. Identificar target nativo reutilizável, include dirs, símbolos, Platform callbacks, flags JIT/OpenGL e como desligar frontend Qt/SDL.
- Inspecionar NDS.h/NDS.cpp e frontend de referência. Registrar caminhos, linhas e assinaturas reais para criar instância, carregar cartucho, configurar BIOS/firmware, boot, executar frame, ler áudio/vídeo, controlar input e salvar.
- Registrar resultado em docs/UPSTREAM_AUDIT.md (arquivo futuro gerado pelo agente). Não inventar SHA, API, target ou build bem-sucedido.

O código público consultado indica que NDS é usado por instância, com RunFrame e SetNDSCart na implementação. Isso é referência, não promessa de estabilidade de ABI. O adaptador encapsula essa dependência. Não copiar os exemplos estáticos NDS::Init()/LoadROM() do texto antecedente.

## Estrutura a implementar

```
native/
  CMakeLists.txt
  include/gamehub_nds.h
  src/session.cpp
  src/melonds_adapter.cpp
  src/video_snapshot.cpp
  src/audio_ring.cpp
  src/save_store.cpp
  tests/test_runner.cpp
  vendor/melonDS/
```

## C-ABI v1 da Fase 1

O [header público](../native/include/gamehub_nds.h) é consumível em C11 e a biblioteca é implementada em C++20. O melonDS continua em C++17. A ABI exporta 11 símbolos e recebe caminhos UTF-8. `gh_nds_create` valida a versão solicitada. As estruturas de saída começam por `struct_size`, que o chamador preenche com seu tamanho disponível. O contrato de layout no host validado é de 32 bytes para status e 40 para metadados de vídeo.

- A thread que cria a sessão executa todas as operações até destruí-la. Chamadas de outra thread retornam `GH_NDS_WRONG_THREAD`. A concorrência na mesma sessão exige o worker previsto para a fase seguinte.
- A sessão começa em `EMPTY`. O load instala o cartucho, prepara o direct boot e retorna em `READY` após `Start()`. Um load com erro preserva a sessão anterior. `step` exige `READY` e só conta frames confirmados pelo núcleo. Em erro durante o step, a sessão entra em `ERROR`. `stop` preserva o cartucho em `STOPPED` e `reset` reinicia o mesmo cartucho. `unload` libera o núcleo e volta a `EMPTY`.
- Um load ou reset bem-sucedido incrementa a geração e zera a sequência. `gh_nds_copy_video` requer pelo menos um frame completo nessa geração, em `READY`. O chamador disponibiliza 393216 bytes para o par RGBA8888, com a tela de cima primeiro. Cada tela ocupa 196608 bytes e tem stride de 1024 bytes. O chamador é proprietário da cópia.
- `gh_nds_last_error` copia uma mensagem terminada em NUL, sem paths ou conteúdo da ROM. Consultar status ou erro preserva o diagnóstico e uma operação bem-sucedida da sessão o limpa. As falhas de criação e as de thread retornam seu código diretamente.
- A carga admite arquivo regular local entre 4 KiB e 512 MiB, com checksum de cabeçalho e regiões ARM válidas para o baseline DS. O boot usa FreeBIOS e firmware gerado, RTC iniciando em 2000-01-01 e controles liberados. O status pode indicar gravação na memória de save, ainda volátil nesta fase.

## Contrato C-ABI candidato

Nomes próprios do GameHub_R-A. A v1 entrega versão, criação, destruição, carga, step manual, stop, reset, unload, cópia de vídeo, status e último erro. As demais operações da tabela pertencem às fases indicadas no backlog.

| Operação | Responsabilidade |
|---|---|
| gh_nds_abi_version | Compatibilidade da ABI |
| gh_nds_create / destroy | Criar e destruir sessão, sem vazamento |
| gh_nds_load_rom | Receber caminho UTF-8, validar arquivo e preparar instância |
| gh_nds_step | Execução manual de um frame para runner em modo manual |
| gh_nds_stop | Parar de forma síncrona e preservar o cartucho para reset |
| gh_nds_start / pause / resume | Controle do worker nativo para uso contínuo (Fase 2) |
| gh_nds_reset / unload | Reset e ejeção segura |
| gh_nds_set_input | Estado dos botões em bitmask próprio positivo |
| gh_nds_set_touch | Coordenadas e estado pressionado/liberado |
| gh_nds_copy_video | Snapshot consistente, buffer e capacidade fornecidos pelo chamador |
| gh_nds_read_audio | PCM estéreo via ring buffer, tamanho/quantidade documentados |
| gh_nds_flush_save | Persistência e resultado explícito |
| gh_nds_save_state / load_state | Operações versionadas, posteriormente |
| gh_nds_get_status / last_error | Estado, resultado e informações diagnósticas |

Manual step e worker de execução contínua são mutuamente exclusivos. Definir todos os códigos de erro (ex.: inválido, arquivo inacessível, ROM inválida, ABI incompatível, ocupado, não suportado, erro interno), propriedade e tempo de vida. Nunca declarar uma execução bem-sucedida antes de confirmação do núcleo. Documentar formato de status e thread safety.

## CMake

Usar add_subdirectory do upstream ou adaptação mínima documentada, linkando o target REAL do núcleo ao wrapper nativo. Começar com configuração software, JIT desabilitado se facilitar diagnóstico e dependências comprovadas. Ativar PIC onde necessário; resolver dependências e Threads antes de linkar. Não fixar flags de LTO, OpenGL ou JIT arbitrárias; habilitar por feature e somente após teste. Build Debug e Release, símbolos de exportação e verificação de carregamento. Compilar runner e testes com a biblioteca efetivamente vinculada; evitar erros de linker mascarados.

O CMake resolve o commit fixado por Git, exporta sua árvore para o diretório de build e aplica [duas correções pontuais](../native/melonds-1.1-runtime.patch) registradas pela rodada de sanitizers. Uma alinha os buffers da RAM do interpretador e a outra libera o buffer de áudio no destrutor da SPU. A configuração inclui a árvore preparada por `add_subdirectory` e vincula seu target `core`. O gitlink continua na revisão 1.1 auditada.

## Boot e arquivos

Usar mecanismo de firmware/BIOS compatível com revisão fixada. FreeBIOS pode permitir direct boot no upstream, mas não declarar que todos os jogos funcionam sem BIOS original. Não recriar BIOS proprietária nem baixar automaticamente arquivos; permitir fornecimento autorizado quando necessário. Validar entrada .nds e limites de arquivo, metadados e erros. Inicialização só retorna sucesso após cartucho configurado, boot preparado e estado válido.

## Primeira prova funcional

1. Compilar wrapper e runner sem Flutter.
2. Rodar fixture homebrew permitida, informar hash e origem.
3. Executar 300 frames efetivos do núcleo, validar sequência, imagem esperada e variação conhecida em cena controlada.
4. Testar erro com caminho inexistente e ROM inválida; sair com código != 0.
5. Parar e reiniciar sessão, validar limpeza; verificar .sav com fixture apropriada em fase de persistência.

O runner da Fase 1 comprovou os itens 1–4, o encerramento e a reinicialização no Linux x86-64. A prova de persistência de save é da Fase 3. [Testes e limitações](TESTING.md) · [Evidência](IMPLEMENTATION_LOG.md)
