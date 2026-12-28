# GameHub_R-A — Testes, compatibilidade e benchmarks

## Estado

As suítes das Fases 1 e 2 foram executadas em Linux x86-64, incluindo o aplicativo em janela. A matriz comercial e a execução nativa em Windows seguem pendentes. Os dados e jogos de teste são homebrew próprio ou licenciado, ou arquivos fornecidos e autorizados pelo usuário. [Resultados e comandos](IMPLEMENTATION_LOG.md)

## Estratégia

1. Testes unitários: parsing de header/erros/limites, hash, paths, bitmask, coordenadas, fila de comandos, ring buffer, gerenciamento de frames, validação ABI, gravação atômica e compatibilidade de estados.
2. Integração headless real: inicializar núcleo, carregar fixture licenciada, executar frames, ler snapshots e áudio, parar/resetar, flush de save.
3. Teste de FFI: carregar biblioteca real; chamadas válidas e inválidas, concorrência prevista e ciclo de vida. Testes sem núcleo são aceitáveis para lógica isolada de UI, não como prova de emulação.
4. Teste de plataforma: abrir app local, ROM, duas telas, input, áudio e save; repetir em Linux e Windows.
5. Testes manuais de jogos, com cenário e versão ROM documentados.

## Runner obrigatório

`test_runner <rom.nds> [frames] [--verify-dual-screen]` usa o núcleo real em software e o step manual pela C-ABI. O default é 300 frames. A saída é texto parseável com pares `chave=valor`. Exit codes são 0 para os checks executados com sucesso, 2 para uso inválido, 3 para erro da ponte e 4 para falha de validação. CTest aplica timeout de 120 segundos aos testes de execução.

O modo `--verify-dual-screen` exige ao menos 300 frames e usa a fixture original. Verifica todos os pixels das duas telas após os oito frames iniciais. A tela superior tem fundo vermelho e um quadrado de 16×16 que alterna vermelho e verde a cada 32 VBlanks. A inferior é azul. Os canais ativos valem 251 e o alpha 255 no renderer testado. Metadados e sequência são conferidos desde o primeiro frame. O modo sem essa opção mede a execução e a entrega dos snapshots, com validação de conteúdo reservada ao modo da fixture.

Os outros testes conferem as exportações da biblioteca, o uso do header em C11, limites dos buffers, ausência de ROM, caminhos inexistentes, diretórios, ROM truncada, CRC e regiões de programa inválidos, recarga, reset, recriação da sessão e caminho UTF-8. Uma falha de carga preserva o cartucho e o snapshot anteriores. Os arquivos de teste são gerados no build.

## Matriz proposta

| Jogo / fixture | Foco | Evidência |
|---|---|---|
| Homebrew próprio/licenciado | CPU, temporização, vídeo, input | resultado explícito e esperado |
| Fixture de salvamento | SRAM/EEPROM conforme caso | gravação, fecha, reabre, readback |
| Inazuma Eleven 1/2/3 DS (se fornecidos) | touchscreen, partidas, animações 3D | cena controlada, partida, save e reload |
| Pokémon (DS, se fornecido) | RTC, transições, saves | dados persistidos após restart |
| Mario Kart DS (se fornecido) | geometria, controles | corrida de referência, áudio/vídeo |
| New Super Mario Bros. (se fornecido) | mistura 2D/3D | sequência jogável e controles |
| Zelda DS (se fornecido) | touchscreen, microfone se implementado | input; mic classificado conforme escopo |

Não inventar game codes de variantes. Registrar hash SHA-256, game code real, região, revisão, renderer, escala, core SHA e status Pass / Fail / Blocked / Not tested com motivo e evidência. Inazuma Eleven 3 original DS não se confunde com edição 3DS. Sem jogos autorizados, benchmark comercial fica bloqueado.

## Benchmarks

Em hardware identificado, comparar mesmo cenário/save, perfil e input, versão release, JIT configuração registrada. Medir aquecimento 30 s e amostra 2 min, conforme repetibilidade. Registrar mediana e p95 frametime, frames emulados/apresentados, percentual de velocidade do núcleo, CPU/GPU e RAM, underrun de áudio, tempo de load, temperatura quando disponível. Referência ~59,8 atualizações/s; objetivo velocidade emulada normal (100% com tolerância inicialmente ±1% em hardware alvo proposto). Não confundir FPS da UI, frames apresentados e atualizações da lógica do jogo.

Alvos dependentes da medição: cenas software 1x fluídas sem underrun persistente, depois OpenGL 2x/4x; fallback e perfil por jogo. Sem prometer CPU <15%, 1080p60 em qualquer hardware, 100% de compatibilidade ou ausência de todos os bugs. Definir hardware mínimo somente após resultados reproduzíveis.

## Regressão e gates

- Debug + Release: build real do wrapper, CTest, runner real.
- flutter analyze/test e build da aplicação. Wrapper obrigatório para testes de emulação.
- CI Windows/Linux conforme acesso; guardar logs e testes, não enviar ROMs comerciais em artefatos.
- Stress: 100 ciclos de pause/resume, stop e troca de ROM, resize, perda de foco e repetições de save.
- Memória: ASan/UBSan ou ferramentas equivalentes quando suportadas; não mascarar problemas do código próprio.
- Save: interromper operação em fixture e verificar recuperação/backup; fechar/reabrir e confirmar integridade.
- V1: pelo menos uma fixture validada e matriz de jogos autorizados documentada em ambas plataformas; sessão prolongada de até 2h em jogo de referência ou fixture relevante, sem falhas conhecidas bloqueantes e com evidência de estabilidade. Se 2h não foi testado, marcar pendência, não aprovado.
