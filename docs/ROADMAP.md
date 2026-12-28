# GameHub_R-A — Roadmap Desktop-first

Versão inicial orientada a Windows e Linux. Cada gate exige evidência, não apenas tarefa marcada. Android é projeto posterior com aprovação específica.

| Fase | Objetivo | Gate |
|---|---|---|
| 0 | Auditoria do ambiente e upstream | SHA fixado, APIs/targets/licenças/dependências documentados, fixture permitida identificada ou bloqueio registrado |
| 1 | Núcleo real e runner | Build host real e teste headless com frames e conteúdo esperado |
| 2 | App Flutter e vídeo 1x | FFI, duas telas reais da fixture e ciclo de vida sem concorrência |
| 3 | Input, áudio e saves | Controle mouse/teclado, áudio, flush/reload e cena jogável autorizada |
| 4 | Layouts e aprimoramento 3D | OpenGL confirmado, fallback software, escala 2x/4x testada, layouts corretos |
| 5 | Experiência desktop e release candidate | Biblioteca, refinamento, gamepad/save states se aprovados, matrix Windows/Linux e pacote testado |
| Futuro | Novos consoles, Android, Vulkan/IA | Fora do escopo atual; rediscutir após V1 |

## Fase 0 — decisão verificável

Registrar toolchains e versões, selecionar commit real do melonDS e confirmar suporte a build sem frontend. Auditar arquivo por arquivo as APIs necessárias. Eleger fixture própria/licenciada e política de distribuição. Definir ABI e backend de áudio candidato. Não inventar versões nem iniciar renderer novo.

## Fase 1 — core antes de interface

CMake e submódulo, wrapper, runner, errores, test de 300 frames efetivos. Se não houver ROM de teste, usar homebrew permitido ou sinalizar bloqueio. Não implementar Flutter ou GPU avançada para desviar de problema de integração.

## Fase 2 — Flutter Desktop

Criar app, gerar bindings, registrar texturas por plataforma, carregar ROM autorizada, apresentar snapshots das duas telas e responder a pause/resume/stop. Software 1x. Validar no host Linux e pipeline Windows, conforme disponibilidade.

## Fase 3 — jogável

Mapeamento teclado e mouse, loss-of-focus, áudio sem underrun persistente, save normal robusto com reload confirmado. Testar uma partida de Super Onze se o usuário fornecer ROM. Não exigir esse jogo como dependência de CI.

## Fase 4 — gráficos e ergonomia

Layouts desktop vertical/horizontal, fullscreen; OpenGL nativo do core, escalas suportadas, fallback. Filtros de apresentação são opcionais e entram por feature flag; cada filtro com demonstração e medição, sem promessa de ampliar texturas 2D nativamente.

## Fase 5 — versão desktop

Biblioteca original, busca e favoritos, configurações por jogo, controles USB, save states versionados se aprovados. Integração Linux e Windows com testes e evidência. Empacotamento e licenças revisados; nenhum release automático. Formalizar limitações de compatibilidade e hardware medido.

## Regra de escopo

Se surgir bloqueio de build, segurança, dependência, versão ou licença, resolver no gate atual ou registrar pendência e parar expansão dependente. Não prototipar Android nem implementar Vulkan para contornar dificuldades do baseline.
