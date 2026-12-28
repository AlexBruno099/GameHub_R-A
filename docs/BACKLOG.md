# GameHub_R-A — Backlog priorizado

IDs são estáveis. MUST = gate/mínimo, SHOULD = evolução desktop, COULD = opcional medido, FUTURE = não iniciar na V1. As tarefas a partir da Fase 3 estão pendentes. [Registro e evidências](IMPLEMENTATION_LOG.md)

| Fase 0 | Status | Evidência |
|---|---|---|
| AUD-01 | Concluída | Host, ferramentas presentes, ausências e versões da toolchain isolada registrados. |
| AUD-02 | Concluída | Gitlink no commit oficial 1.1, inicialização limpa reproduzida e licenças registradas. |
| AUD-03 | Concluída | `core` upstream compilado em Debug e Release no Linux, integração via `add_subdirectory` configurada e APIs mapeadas. |
| AUD-04 | Concluída | Fixture original 0BSD com dois builds idênticos, SHA-256 e validação estática. Execução é gate de CORE-04. |

| Fase 1 | Status no Linux x86-64 | Evidência |
|---|---|---|
| CORE-01 | Concluída | Build Debug/Release da ponte com o melonDS 1.1 fixado. |
| CORE-02 | Concluída | Onze exportações ELF, compatibilidade de versão, programa C11 e teste de thread proprietária. |
| CORE-03 | Concluída | Direct boot e carga em leitura, com casos de ROM inválida e arquivo inexistente. |
| CORE-04 | Concluída | 300 frames por configuração e nove alternâncias observadas na fixture. |
| CORE-05 | Concluída | Par RGBA8888 com stride, sequência, limites e conteúdo das duas telas verificados. |
| CORE-06 | Concluída | Oito resets, recarga, recriação e encerramento passaram em Debug, Release e na rodada estrita com ASan, LeakSanitizer e UBSan. As duas correções foram aplicadas na cópia de build. |

| Fase 2 | Status no Linux x86-64 | Evidência |
|---|---|---|
| UI-01 | Concluída | Build Debug e Release, analyze limpo e 7/7 testes de widget. |
| FFI-01 | Concluída | Bindings gerados dos headers e ABI verificada na carga do bundle. |
| FFI-02 | Concluída | Worker aprovado com ASan, UBSan e ThreadSanitizer. |
| UI-02 | Concluída no Linux | Duas telas reais verificadas por teste e captura. No Windows, app compilado em Release e vídeo conferido em janela. |
| ROM-01 | Concluída | Fixture aberta pelo seletor GTK e ROM inválida com mensagem de erro. |

No Windows, o build Release nativo e o aplicativo foram validados em 2026-12-28. Debug e o teste de integração em janela seguem pendentes.

| ID | Fase | Prio | Tarefa | Dependência | Evidência de conclusão |
|---|---:|---|---|---|---|
| AUD-01 | 0 | MUST | Inspecionar host, Flutter, CMake, compiladores, git, deps | — | versões e comandos registrados |
| AUD-02 | 0 | MUST | Selecionar e fixar SHA melonDS real, verificar licença | AUD-01 | submódulo, SHA e licença |
| AUD-03 | 0 | MUST | Mapear target CMake, APIs reais de instância, cartucho, frame, GPU, SPU, saves | AUD-02 | docs/UPSTREAM_AUDIT.md com paths e assinaturas |
| AUD-04 | 0 | MUST | Definir fixture homebrew permitida e origem/hash | AUD-01 | licença e hash ou bloqueio explícito |
| CORE-01 | 1 | MUST | CMake wrapper linkado à revisão real | AUD-03 | build Debug/Release, logs |
| CORE-02 | 1 | MUST | Contrato C-ABI versionado, handles, erros | CORE-01 | testes de ABI e exportações |
| CORE-03 | 1 | MUST | Implementar instância e carga de ROM read-only | CORE-02 | fixture válida + inválida |
| CORE-04 | 1 | MUST | Step manual e runner de 300 frames em software | CORE-03, AUD-04 | contagem e resultado esperado |
| CORE-05 | 1 | MUST | Snapshots top/bottom seguros e conversão de pixels | CORE-04 | teste de stride e cores |
| CORE-06 | 1 | MUST | Destruição, reinit, reset, erros sem vazamento | CORE-04 | testes e relatório sanitizers |
| UI-01 | 2 | MUST | Criar app Flutter Desktop | CORE-04 | app host build/analyze/test |
| FFI-01 | 2 | MUST | Gerar bindings e carregar biblioteca empacotada | CORE-02, UI-01 | teste ABI real |
| FFI-02 | 2 | MUST | Worker nativo exclusivo e fila; pause/resume/stop | FFI-01, CORE-06 | testes de sessão sem loop duplicado |
| UI-02 | 2 | MUST | Plugin de textura Linux e Windows | CORE-05, FFI-02 | duas telas reais, frames coerentes |
| ROM-01 | 2 | MUST | Seletor .nds e validação/erro | FFI-01 | fluxo de ROM autorizado |
| INP-01 | 3 | MUST | Teclado e mouse-touch, foco e mapeamento | UI-02 | teste de input/coord |
| AUD-05 | 3 | MUST | Áudio PCM e ring buffer/backend | FFI-02 | teste estéreo e underrun |
| SAV-01 | 3 | MUST | Save normal, hash/jogo, backup e flush | CORE-03 | reabrir e confirmar conteúdo |
| QA-01 | 3 | MUST | Cenário jogável de jogo/fixture autorizado | INP-01, AUD-05, SAV-01 | logs e evidências |
| GFX-01 | 4 | SHOULD | Layouts, fullscreen, filtros nearest/linear | UI-02, INP-01 | resize/touch corretos |
| GFX-02 | 4 | SHOULD | OpenGL upstream e fallback software | QA-01 | testes de renderer |
| GFX-03 | 4 | SHOULD | Escala 2x/4x; 8x se suportada | GFX-02 | comparação e benchmark |
| GFX-04 | 4 | COULD | FSR 1 ou filtros 2D opcionais | GFX-03 | licença e medição por filtro |
| UI-03 | 5 | SHOULD | Biblioteca, perfil por jogo, favoritos | ROM-01, SAV-01 | teste de dados e busca |
| INP-02 | 5 | SHOULD | Gamepad via backend real | INP-01 | controle físico testado |
| SAV-02 | 5 | SHOULD | Save states versionados | SAV-01 | rejeitar incompatibilidade, restore |
| QA-02 | 5 | MUST | Matriz Linux/Windows e stress/benchmark | QA-01 | evidência por OS, limitações |
| REL-01 | 5 | MUST | Distribuição local, licença e artefatos | QA-02 | instalação limpa, checksums |
| FUT-01 | — | FUTURE | Android, Vulkan, outros consoles e IA | V1 e aprovação | não iniciar |

## Definition of Done

Uma tarefa só é concluída quando o código existe, o build e os testes pertinentes foram executados, os resultados e comandos foram anotados, erros tratados e dependências/licenças registradas. Quando ambiente, fixture ou dispositivo necessário não está disponível, status BLOCKED ou NOT TESTED, nunca PASS. Testes exclusivamente unitários não comprovam execução de ROM.
