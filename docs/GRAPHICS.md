# GameHub_R-A — Renderização e aprimoramento gráfico

## Princípio

Preservar lógica, proporções, temporização e arte original exibida pelo jogo fornecido pelo usuário. Melhoria gráfica é opcional. Não criar novos assets comerciais nem distribuir ROMs, texturas, áudio, personagens ou capas de terceiros. O projeto melhora a execução e apresentação de material fornecido.

## Pipeline

```mermaid
flowchart LR
 A[ROM autorizada] --> B[melonDS GPU]
 B --> C[Software 1x]
 B --> D[OpenGL 3D escalado - posterior]
 C --> E[Par de telas]
 D --> E
 E --> F[Filtros opcionais]
 F --> G[Compositor desktop]
 G --> H[Flutter]
```

### Baseline software

Software do núcleo é referência para comparação visual, não garantia de precisão perfeita. Entregar primeiro as duas telas de 256x192, proporção 4:3, sem pós-processamento. Testar formato de canal, strides, sincronização entre telas, transições e glitches. Preferir nearest-neighbor para modo pixel-art e escalonamento inteiro quando couber.

### OpenGL posterior

Reutilizar o renderer 3D existente no melonDS fixado; inspecionar contextos, dependências, callbacks e configuração de escala na revisão auditada. Não assumir contextos FBO compartilháveis com Flutter nem que o renderer remove limites do hardware original. Definir dono do contexto e thread. Permitir fallback seguro para software se criação de contexto, shader ou driver falhar. O pipeline OpenGL pode produzir diferenças visuais; comparar as mesmas cenas com software.

| Escala interna 3D | Dimensão equivalente em uma tela |
|---|---|
| 1x | 256 × 192 |
| 2x | 512 × 384 |
| 3x | 768 × 576 |
| 4x | 1024 × 768 |
| 8x | 2048 × 1536 |

Os valores não representam a resolução de toda a janela, nem significam que os sprites 2D adquiriram detalhe geométrico. 8x é candidato condicionado ao suporte upstream e benchmark; 2x/4x são primeiras metas práticas.

### Pós-processamento de apresentação

- Nearest / linear: baseline de escalonamento e comparação.
- xBRZ: candidato para sprites/pixel art. Verificar implementação e licença; não pressupor GLSL.
- Anime4K: candidato experimental de contorno; não melhora necessariamente todo jogo e pode borrar texto.
- FSR 1: upscaling espacial, não IA. Integrar após estabelecer caminho de apresentação GPU estável; registrar licença e adaptação real.
- Sharpening e ajustes de cor opcionais; controles reversíveis, sem modificar arquivos de ROM.
- Widescreen verdadeiro, Vulkan dedicado, interpolação, IA, alteração de recursos e texturas alternativas: fora do MVP; somente propostas posteriores. Não exigir FPS de animação maior do que o original.

## Layouts desktop

Vertical e lado a lado inicialmente, com proporção 4:3 por tela e margens negras quando necessário. Depois, modo foco e alternância de tela única. O touchscreen acompanha sempre o retângulo da tela inferior, inclusive se as telas forem trocadas. Tela cheia não altera o relógio do núcleo.

## Perfis visuais propostos

Classic (1x, sem filtro), Enhanced (OpenGL 2x/4x conforme suporte e filtro opcional), Custom (ajustes por jogo após validação). Nunca mostrar opção indisponível como funcional. Preferências armazenadas por identidade do jogo, com botão restaurar. Mudar tooltip de features para "experimental" quando apropriado.

## Validação

Testes de cor/stride, troca de tamanho, orientação, fullscreen, pausa/retomada. Capturar a mesma cena a escalas 1x/2x/4x, medir frametime, velocidade emulada, uso CPU/GPU e falhas em hardware identificado; comparar texturas e geometria 2D/3D. Inazuma Eleven é caso útil para transições entre exploração, partida e técnicas especiais, não garantia de compatibilidade.
