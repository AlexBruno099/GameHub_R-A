# GameHub_R-A — Plataformas desktop

Escopo V1: Linux x86-64 e Windows x86-64. Não introduzir módulos Android, NDK, Kotlin, iOS nem ARM64 desktop até validar a versão inicial. Manter abstrações portáveis, sem criar trabalho mobile prematuro.

## Ambiente e versão

Antes de criar o build, registrar revisão do core, Flutter/Dart, CMake, compilador e libs requeridas. Em Linux, consultar flutter doctor -v e dependências do embedder GTK e do upstream. Em Windows usar Visual Studio com componentes C++ desktop compatíveis e CMake; validar arquitetura x64 de todas as bibliotecas. Fixar versões reproduzíveis conforme disponibilidade verificada, não assumir que CMake 3.22 ou Flutter 3.19 são mínimos universais.

| Aspecto | Linux | Windows |
|---|---|---|
| Toolchain | GCC/Clang conforme fixado | MSVC/Clang conforme fixado |
| Biblioteca própria | libgamehub_nds.so | gamehub_nds.dll |
| Distribuição | bundle Flutter + dependências licenciadas | pasta Release com DLLs necessárias |
| Áudio | backend escolhido com suporte Linux | mesmo backend escolhido com suporte Windows |
| Textura | API de plugin do embedder Linux | API de plugin do embedder Windows |
| Seleção de arquivo | diálogo nativo | diálogo nativo (caminho Unicode) |

Escolher uma única abstração multiplataforma de áudio/gamepad (por exemplo, SDL versão compatível ou biblioteca equivalente) após spike; não instalar todas as alternativas. SDL é candidato, não decisão de integração confirmada.

## Persistência por plataforma

Definir diretórios pelo sistema, não pelo diretório de trabalho. Linux: seguir XDG_CONFIG_HOME para config, XDG_DATA_HOME para saves e banco/biblioteca, XDG_CACHE_HOME para cache. Windows: diretório de dados do aplicativo em AppData/local conforme função e escolha de path provider. Não gravar em Program Files nem no diretório da ROM por padrão. Criar diretórios no primeiro uso.

Exemplo lógico: config.json, saves/<sha256>.sav, states/<sha256>/, logs/, cache/. Configurações e saves sobrevivem a upgrades. Fallback de escrita deve informar erro específico, nunca perder progresso silenciosamente.

## Importação, input e áudio

MVP: arquivos .nds locais, seletor nativo, limites e erros claros. ZIP opcional posterior: validar tamanho antes de descompactar, escolher arquivo quando múltiplos, evitar travessia de diretório e tratar falhas. Não habilitar extensões arbitrárias como .bin sem especificação. Seus jogos não serão baixados pelo app.

Keyboard/mouse funcionais nas duas plataformas; gamepad opcional depois do baseline. Usar bindings nativos ou plugin validado, não presumir que hardware_keyboard lê gamepads. Áudio com formato amostras/frames explícito, resample para dispositivo quando necessário e controle de volume. Tratar saída ausente, troca de dispositivo e encerramento; em headless usar backend de teste.

## Sequência

1. Build host Linux, runner headless e app.
2. CI/host Windows nativo, verificar ferramenta e ABI (não declarar sucesso de Windows com build só de Linux).
3. Smoke test UI no host gráfico de cada plataforma.
4. Empacotar dependências, licenças e bibliotecas relativas ao executável; testar instalação limpa e reinício.
5. Suporte Android fica fora da V1 e requer decisão posterior.

Se não houver host gráfico ou toolchain, registrar validação bloqueada e instruções de reprodução, sem alegar sucesso.

## Entrega V1

Gerar artefatos executáveis reais somente após gates de TESTING. Documentar hardware e versões. Não publicar automaticamente sem pedido e revisão de licenciamento/distribuição.
