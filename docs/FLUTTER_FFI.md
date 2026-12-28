# GameHub_R-A — Flutter Desktop, FFI e vídeo

## Interface e organização

O frontend será Flutter Desktop com biblioteca de jogos, tela de jogo, preferências, estado da sessão e diagnóstico. Dart FFI para comandos ao contrato C-ABI próprio. Um plugin nativo desktop adicional registra texturas e encapsula APIs específicas dos embedders; FFI isoladamente não registra nem desenha uma Texture do Flutter.

```
app/
  lib/
    main.dart
    features/library/
    features/player/
    features/settings/
    core/ffi/
    core/session/
    core/video/
    core/input/
  windows/
  linux/
  test/
```

## Bindings e contrato

Gerar bindings a partir de native/include/gamehub_nds.h com ffigen ou ferramenta equivalente; não duplicar manualmente layouts sem testes. Definir versão ABI e validar ao carregar. Compilar em Linux e Windows. Mapear tipos int32_t/uint32_t/size_t, structs e ponteiros, UTF-8 e códigos de retorno. Tratar caminho Unicode no Windows corretamente no lado nativo. Bibliotecas carregadas por caminho explícito dentro do pacote do app, não pelo ambiente arbitrário.

Ownership: quem aloca libera com o alocador compatível; buffers Dart alocados por calloc liberados em finally; native handle destruído após stop; dados de erro copiados antes de próxima chamada. Se ponteiro emprestado, especificar prazo de validade e não armazenar view após a liberação. Testar repetição de carregar/fechar e exceções.

O worker C++ controla o clock emulado. Um isolate Dart pode realizar chamadas bloqueantes de controle, mas não deve criar um segundo loop de emulação ou dirigir o tempo por Future.delayed / SchedulerBinding. Definir resultados assíncronos, timeout, geração de sessão e cancelamento seguro. Manter UI responsiva quando núcleo demorar. Não utilizar microtask em loop sem pausa, não reproduzir comandos de sessão antiga.

## Texturas

- Implementado na Fase 2: uma única textura de 256×384 com as duas telas do mesmo snapshot, recortada em dois widgets. Substitui as duas texturas previstas no item seguinte.
- Registrar duas texturas por meio de um plugin nativo apropriado a cada embedder Desktop. Exibir Texture(textureId: ...) somente após registro válido.
- Baseline: o plugin recebe/copía snapshot RGBA protegido e notifica disponibilidade de novo frame. Não trafegar o vídeo por JSON nem reconstruir widgets a cada pixel.
- O widget Texture referencia um ID do registro da plataforma, e não um endereço de memória.
- Desregistrar texturas ao fechar sessão; nenhum callback deve ler buffers destruídos. Implementar protocolo de retenção/liberação.
- Validar formato/pixel, troca de orientação e aspect ratio; comparar cores com fixture.
- Caminho GPU compartilhado e zero-copy são otimizações experimentais, dependentes de API, contexto e driver. Não presumir OpenGL FBO compartilhável com Flutter.

## Mapeamento sugerido

| Botão DS | Tecla padrão |
|---|---|
| D-pad | Setas |
| A | X |
| B | Z |
| X | S |
| Y | A |
| L | Q |
| R | E |
| Start | Enter |
| Select | Shift direito |

Permitir personalização, impedir conflitos inadvertidos, aceitar estado simultâneo de botões. Não atribuir teclas L/R a A/S. O adaptador deve converter o mapeamento lógico à polaridade esperada pelo núcleo.

Touch: calcular o retângulo real da tela inferior após aspect-fit, converter (x-left)/width * 256 e (y-top)/height * 192; arredondar e limitar a 0..255 e 0..191. Clique fora não gera toque. Arraste, mouse-up, perda de foco e recorte precisam liberar corretamente. A tela inferior pode estar em qualquer posição visual.

## Estados e UX mínima

Idle, loading (feedback e cancelamento quando seguro), playing, paused, stopping, error. Comandos desabilitados em estados inválidos. Não apresentar banner "carregado" sem resposta real. Tela de jogo utiliza proporção nativa e opções de layout; input e save não dependem de redimensionamento.

## Aceitação

Carregar fixture real por FFI, renderizar as duas telas, testar repetir pause/resume sem loop duplicado, stop/close sem vazamento ou callback depois de destruir, testar erro de ABI e lib ausente. Validar no Linux e Windows separadamente conforme infraestrutura.
