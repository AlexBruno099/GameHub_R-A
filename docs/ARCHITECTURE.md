# GameHub_R-A — Arquitetura

As fronteiras de integração foram definidas na Fase 0 após a auditoria do núcleo. A prova de integração está prevista na Fase 1. [Decisões de integração](UPSTREAM_AUDIT.md#fronteiras-de-integração-escolhidas-para-o-baseline)

## Camadas

```mermaid
flowchart TD
 A[Flutter Desktop - UI, biblioteca, input] --> B[Controller Dart / FFI]
 B --> C[C-ABI: comandos e eventos]
 C --> D[Worker nativo C++ - proprietário do núcleo]
 D --> E[Instância melonDS]
 E --> F[Vídeo: snapshots superior e inferior]
 E --> G[Áudio PCM]
 E --> H[Cartucho e persistência]
 F --> I[Plugin de textura desktop]
 I --> A
 G --> J[Backend de áudio]
```

1. **Flutter/Dart:** apresentação, biblioteca, seletor de arquivo, configurações, input e estados de sessão; sem executar o ciclo do console na UI.
2. **C-ABI:** interface versionada, handles opacos, mensagens de erro, callbacks/requisições claramente documentados. Nenhuma exceção C++ cruza a fronteira.
3. **Runtime C++:** único proprietário do objeto de emulação; controla comandos, clock monotônico, configuração, ciclo de vida, saves, buffers e métricas.
4. **melonDS:** implementação ARM946E-S e ARM7TDMI, memória, GPU 2D/3D, áudio, periféricos; reutilizar sem reimplementar subsistemas.
5. **Adaptadores desktop:** registro da textura Flutter, áudio, caminhos e input físico. A implementação variará por plataforma, mesmo com UI compartilhada.

## Fronteiras e threading

Um worker nativo por sessão será o dono exclusivo do núcleo. A UI ou isolate de controle envia comandos não bloqueantes (start/pause/resume/input/stop), recebe resultados e consulta snapshots. Não permitir chamadas concorrentes diretas à mesma instância. Operações de save state, reset e alterações de renderer são serializadas em pontos seguros. Usar uma fila limitada, sincronização explícita e um relógio monotônico; impedir loop duplo, corrida de dados e starvation. O áudio tem callback separado, sem I/O de disco, sem chamar o núcleo nem esperar mutex de longa duração.

O ritmo emulado acompanha a temporalidade do núcleo (~59,8 atualizações de tela/s), não o refresh do monitor ou uma taxa universal de animação. A apresentação pode descartar frames visuais se atrasada, sem executar instruções extras. Fast-forward, se adicionado, é um modo explícito.

## Estados de sessão

`idle → loading → ready → running ↔ paused → stopping → idle`.

Qualquer falha pode levar a `error`, com mensagem e limpeza. Proibir start duplicado; operações inválidas retornam erro. A sessão só muda para running após sucesso nativo comprovado. Stop interrompe worker, fecha áudio, drena saves, desregistra texturas e libera buffers de forma segura. Definir timeout e relatar falhas, sem fingir sucesso.

## Vídeo e memória

Duas telas nativas de 256×192. No formato de intercâmbio RGBA8888, cada tela ocupa 196608 bytes e o par 393216 bytes. Definir stride em bytes, dimensões, formato, ordem de canais explícita e número de sequência. O formato interno do melonDS pode ser diferente; normalizar e validar em teste de cores.

MVP: snapshots com cópia limitada e propriedade explícita; aproximadamente 23,5 MB/s para o par a 59,8 Hz, antes de outras cópias. Preferir correção a otimização prematura. Se usar dois ou três buffers, garantir que o produtor não escreva nos buffers retidos pelo consumidor. Descartar snapshots obsoletos e manter par de telas coerente pelo mesmo número de frame. Não devolver ponteiro global mutável sem proteção. Zero-copy é hipótese posterior, não requisito nem garantia.

## Input

Input digital normalizado no frontend e convertido para a polaridade/bitmask esperada pelo núcleo no adaptador real. Coordenadas de toque no espaço 256×192 da tela inferior; respeitar letterbox, escala, troca de posição e arraste. Ao perder foco, liberar botões e toque. Registrar eventos sem duplicar tecla por botão.

## Persistência

Identidade do jogo: hash de conteúdo (SHA-256) + metadados de cabeçalho. O game code não é identidade única. Salvar arquivo .sav separado da ROM; manter backup, write temp + atomic replace quando possível, flush antes de encerrar. Proteger contra duas instâncias gravando o mesmo save. Save states versionados, vinculados ao jogo, ao núcleo e à configuração; rejeitar incompatibilidade sem apagar saves normais.

## Dados, segurança e dependências

ROM fornecida pelo usuário, read-only. Validar limites de arquivo antes de alocar; erros de parsing não podem derrubar UI. Sem downloads automáticos de ROMs/BIOS. Sem rede no MVP. Logs locais sem caminhos pessoais completos ou conteúdo de ROM. Sem capas proprietárias empacotadas. Bibliotecas de terceiros versionadas e com licença verificada.

## Referências

Ver [CORE_INTEGRATION](CORE_INTEGRATION.md), [FLUTTER_FFI](FLUTTER_FFI.md), [GRAPHICS](GRAPHICS.md), [SOURCES](SOURCES.md).
