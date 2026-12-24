<div align="center">

[English](../../README.md) · [繁體中文](README.zh-TW.md) · [简体中文](README.zh-CN.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [Español](README.es.md) · [Français](README.fr.md) · [Deutsch](README.de.md) · **Português (Brasil)** · [Русский](README.ru.md)

# Desktop Simulator

**Simule um tablet Windows: toque, rotação, resolução. Sem Visual Studio.**

<img src="../images/demo.gif" alt="Claude Code no host operando o simulador; o brilho e a insígnia indicam que uma IA está no controle" width="1100">

Uma reimplementação do Windows Simulator que acompanhava o Visual Studio 2012/2013, construída sobre as Child Sessions do Windows.<br>
C++ nativo (Win32 + ATL), um único executável. Sem .NET, sem Electron, sem WebView.

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](../../LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%2011-0078D4)
![Language](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Runtime](https://img.shields.io/badge/runtime-static%20CRT%20%2B%20ATL-lightgrey)

</div>

---

## Simulador

<div align="center">
<img src="../images/screenshot.jpg" alt="Esquerda: o Windows 11 do host. Direita: a mesma versão do Windows 11 dentro do Desktop Simulator, em uma moldura de tablet Windows 8 com a barra de ferramentas à direita" width="1100">
</div>

### Recursos

| Recurso | Descrição |
|---|---|
| **Moldura do dispositivo** | Aparência de tablet Windows 8, sem borda e com cantos arredondados. O botão físico do Windows fica na moldura e envia a tecla Windows; arraste em qualquer ponto da moldura para mover a janela |
| **Toque com um dedo** | O mouse vira entrada de toque real, entregue por MS-RDPEI. As páginas web recebem Pointer Events com `pointerType: "touch"` |
| **Gestos com dois dedos** | Pinça para zoom e rotação, mirados com dois pontos na tela e controlados pela roda do mouse. Precisa do agente de controle de IA; o aplicativo oferece instalá-lo |
| **Deslizar da borda** | Com o toque com um dedo ligado, arraste da moldura para dentro da tela. Com qualquer modo de toque ligado, a moldura não move a janela |
| **Rotação** | 90° no sentido horário ou anti-horário. A janela muda de forma no lugar; o botão do Windows e a câmera frontal vão para a borda correspondente |
| **Resolução** | Os mesmos nove predefinidos do simulador original, com tamanho físico e fator de escala simulados em conjunto |
| **Captura de tela** | Salva um PNG na área de trabalho |
| **Sempre no topo** | A moldura e a barra de ferramentas ficam no topo juntas |
| **Barra de ferramentas separada** | Uma janela pequena acoplada ao lado da moldura. Clicar nela não tira o foco, então a entrada de teclado na sessão não é interrompida |

### Como funciona

```mermaid
flowchart LR
    subgraph Host["Host (DesktopSimulator.exe)"]
        Skin["Moldura do dispositivo<br/>MainWindow"]
        Tool["Barra de ferramentas<br/>ToolbarWindow"]
        Touch["TouchController<br/>mouse → injeção de toque"]
        Rdp["RdpHost<br/>MsRdpClient10 ActiveX"]
        Skin --- Tool
        Skin --> Rdp
        Touch --> Rdp
    end
    Rdp -- "ConnectToChildSession<br/>localhost, CredSSP" --> Child["Child Session<br/>uma área de trabalho Windows completa"]
    Touch -. "InjectTouchInput<br/>MS-RDPEI" .-> Child
```

- A imagem vem de uma **Child Session**: uma sessão local aninhada, incluída no Windows, que compartilha a instalação do Windows, o perfil de usuário e o sistema de arquivos do host.
- O toque é injetado na janela do próprio aplicativo com `InjectTouchInput`; o controle RDP o encaminha por MS-RDPEI. O toque em si não precisa de nenhum agente dentro da sessão.
- Resolução, tamanho físico, orientação e escala são aplicados em tempo real por `UpdateSessionDisplaySettings`, sem reconexão.

### Uso

Ao iniciar, o aplicativo se conecta automaticamente e normalmente não pede nada. Somente quando o Windows não consegue entrar sozinho na Child Session (por exemplo, se as Child Sessions foram ativadas depois de você entrar no Windows) ele mostra sua própria janela de Segurança do Windows: digite ali a senha da conta atual. Sair do Windows e entrar novamente depois de ativar as Child Sessions deve eliminar o pedido. O DesktopSimulator nunca pede, lê nem armazena uma senha.

| Botão | Ação |
|---|---|
| <img src="../images/icons/close.png" width="24" alt="close"> <img src="../images/icons/minimize.png" width="24" alt="minimize"> | Fechar, minimizar |
| <img src="../images/icons/topmost.png" width="24" alt="topmost"> | Sempre no topo |
| <img src="../images/icons/touch.png" width="24" alt="touch"> | Toque com um dedo ligado/desligado |
| <img src="../images/icons/pinch-zoom.png" width="24" alt="pinch-zoom"> | Pinçar para zoom ligado/desligado |
| <img src="../images/icons/rotate-gesture.png" width="24" alt="rotate-gesture"> | Girar com dois dedos ligado/desligado |
| <img src="../images/icons/rotate-clockwise.png" width="24" alt="rotate-clockwise"> <img src="../images/icons/rotate-counterclockwise.png" width="24" alt="rotate-counterclockwise"> | Girar no sentido horário, anti-horário |
| <img src="../images/icons/resolution.png" width="24" alt="resolution"> | Escolher a resolução |
| <img src="../images/icons/zoom.png" width="24" alt="zoom"> | Zoom da janela: ajustar à tela, 100%, 75%, 50% |
| <img src="../images/icons/screenshot.png" width="24" alt="screenshot"> | Captura de tela para a área de trabalho |
| <img src="../images/icons/ai-agent.png" width="24" alt="ai-agent"> | Configurações do controle por IA |
| <img src="../images/icons/pause-ai.png" width="24" alt="pause-ai"> | Pausar ou retomar o controle por IA |

- A tecla Windows e `Alt+Tab` vão diretamente para a sessão enquanto a janela RDP tem o foco.
- **Idioma**: segue a ordem dos idiomas de exibição do Windows e usa o primeiro compatível; se nenhum for, inglês. `--lang=<tag>` força um idioma: `en`, `zh-TW`, `zh-CN`, `ja`, `ko`, `es`, `fr`, `de`, `pt-BR`, `ru`.
- **Ctrl+Alt+T** desativa o modo de toque à força. Enquanto o controle RDP tem o foco, as teclas pressionadas vão para a sessão; por isso, esse atalho de escape é interceptado pelo próprio simulador.
- **Ctrl+Alt+P** pausa ou retoma o controle por IA de qualquer lugar, mesmo com a janela minimizada.
- Fechar a janela apenas desconecta. A Child Session não é encerrada, e seus programas e estado permanecem até a próxima conexão.
- Encerrar a sessão por dentro dela fecha o simulador.

## Controle por IA

Uma ferramenta de IA trabalha dentro da Child Session, uma área de trabalho separada da mesma conta: os arquivos são compartilhados; as janelas abertas e a entrada, não. Lá ela faz capturas de tela, cliques e digita, sem tocar no seu mouse, teclado ou janelas.

**Não é um sandbox.** A Child Session é a mesma conta do Windows: arquivos, perfil e rede são compartilhados, e apenas a área de trabalho, as janelas e a entrada são separadas. O agente escuta em `127.0.0.1` com um token aleatório que só a sua conta consegue ler, mas qualquer programa executado com a sua conta pode usá-lo. Trate-a como qualquer sessão em que você esteja conectado. [Detalhes de segurança e instalação](../security.md) (em inglês).

- **Isolado**: as ações passam por um agente dentro da Child Session, não pela entrada do host; você pode continuar trabalhando enquanto a IA age.
- **Visível**: enquanto uma IA opera, aparece um brilho em volta da tela e uma insígnia com o nome do cliente; somem cerca de 2,5 segundos depois que ela para. Dá para desativar nas configurações.
- **Pode ser interrompido**: o botão de pausa (ou Ctrl+Alt+P) faz o agente recusar toda chamada e congela os programas iniciados pela IA. Nas configurações é possível encerrar esses programas ou parar o agente. [Detalhes](../security.md) (em inglês).
- **Qualquer cliente MCP**: `sessionctl mcp` é um servidor MCP, com uma skill comum para Claude, Codex e Gemini: [configuração](../ai-setup.md).

### Configurar com uma ferramenta de IA

Cole no Claude Code, Codex CLI ou Gemini CLI. Ela baixa e instala o DesktopSimulator sozinha, conferindo o download com o SHA-256 da versão. Normalmente nada é exigido de você; só se o Windows pedir a sua senha (veja Uso) ela para e pede. Etapas manuais: [configuração](../ai-setup.md).

**O que o prompt faz:** baixa o zip da versão no GitHub e verifica seu SHA-256 com a soma de verificação publicada junto à versão; copia `DesktopSimulator.exe`, `sessionctl.exe` e `SessionAgent.exe` para `%LOCALAPPDATA%\DesktopSimulator\bin`; registra uma tarefa de logon por usuário que inicia o agente somente dentro de uma Child Session; registra na sua ferramenta de IA um servidor MCP chamado `desktop-simulator`. Para remover: use o botão Remover nas configurações do DesktopSimulator, apague essa pasta e execute `mcp remove desktop-simulator` da sua ferramenta.

```text
Set up DesktopSimulator AI control. Follow https://raw.githubusercontent.com/zentring/DesktopSimulator/main/docs/ai-setup.md

1. Install or update DesktopSimulator yourself, even if it is already installed: download
   https://github.com/zentring/DesktopSimulator/releases/latest/download/DesktopSimulator-x64.zip and
   https://github.com/zentring/DesktopSimulator/releases/latest/download/DesktopSimulator-x64.zip.sha256, and check
   that the zip's SHA-256 equals the one in the .sha256 file. If it differs, or the .sha256 file is missing, stop and
   tell me. Then extract the zip to a temporary folder and run "DesktopSimulator.exe --install-ai" from there and
   wait for it to exit (it opens no window; exit code 0 means installed. In PowerShell pipe it to Out-String so it
   waits). It copies the simulator and its tools to %LOCALAPPDATA%\DesktopSimulator\bin, so the temporary folder is
   only needed until step 3.
2. Register it as an MCP server named desktop-simulator, using the command line of the tool you run in
   (claude mcp add / codex mcp add / gemini mcp add) with the full path to sessionctl.exe and the argument mcp.
3. If your tool supports skills, install or overwrite skills\desktop-simulator (from the extracted folder, or
   https://github.com/zentring/DesktopSimulator/tree/main/skills/desktop-simulator) into its user-level skills folder,
   then delete the temporary folder.
4. Verify with: sessionctl.exe start
   It opens DesktopSimulator if it is closed and waits for the agent. If it says I must do something (for example,
   a Windows Security window asking for my password), tell me and wait; do not retry in a loop.
5. Tell me to restart you so the MCP server loads.

Never log out of the Child Session unless I ask.
```

## Requisitos

- Windows 8.1 ou posterior, incluindo a edição Home; desenvolvido no Windows 11 e também testado no Windows 8.1 e 10. No Home, a página de configurações da Área de Trabalho Remota indica que não há suporte, mas as Child Sessions continuam funcionando
- Conexões da Área de Trabalho Remota não desabilitadas (o valor de registro `fDenyTSConnections` é 0, o padrão). Ferramentas como o RDP Wrapper não são necessárias
- **Child Sessions** habilitadas. O aplicativo verifica os dois primeiros itens na inicialização e explica na janela o que está faltando
- Uma sessão iniciada com a senha da conta. Ainda se verifica se o login por PIN funciona; consulte "原版的限制與本專案的改進" (limites do original e melhorias aqui) na [Especificação de recursos](../features.md) (em chinês tradicional)

<details>
<summary>Verificar e habilitar as Child Sessions</summary>

A Microsoft documenta apenas a via por API, sem opção nas configurações: [`WTSEnableChildSessions`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsenablechildsessions) habilita, [`WTSIsChildSessionsEnabled`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsischildsessionsenabled) verifica.

Verificar (privilégios padrão):

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSIsChildSessionsEnabled(out bool enabled);'
$enabled = $false
[void][Wts.Api]::WTSIsChildSessionsEnabled([ref]$enabled)
$enabled
```

Habilitar e, em seguida, sair e entrar novamente. A documentação exige direitos de administrador; nos testes, também funcionou a partir de uma conta sem elevação no Windows 11 Home (build 26300):

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSEnableChildSessions(bool enable);'
[Wts.Api]::WTSEnableChildSessions($true)
```

</details>

## Compilação

Requer o Visual Studio com a carga de trabalho "Desenvolvimento para desktop com C++" e o ATL.

```powershell
msbuild DesktopSimulator.sln /p:Configuration=Release /p:Platform=x64
```

A saída é `bin\x64\Release\DesktopSimulator.exe`. O CRT e o ATL são vinculados estaticamente, portanto nenhum runtime precisa ser instalado.

## Limitações conhecidas

- **Sem gestos com dois dedos** (pinça, rotação). O injetor e a janela de entrada RDP recebem dois pontos de contato, mas o lado remoto recebe apenas um; a causa está dentro do `mstscax`. A investigação e as possíveis direções estão na [Especificação de recursos](../features.md), seção "雙指（捏合、旋轉）：擱置" (dois dedos (pinça, rotação): adiado) (em chinês tradicional).
- **As capturas de tela registram os pixels exibidos.** Quando a janela está reduzida, a imagem é ampliada de volta à resolução da sessão, de modo que os detalhes perdidos na redução não são recuperados.
- O layout de teclado da sessão não é sincronizado com a configuração local.
- Simulação de rede e de localização não implementada.

## Documentação

[docs/features.md](../features.md) (em chinês tradicional) cobre a comparação com os recursos do original, as descobertas da engenharia reversa e dos testes (cada uma marcada como documentada, testada ou inferida), os compromissos da injeção de toque e o roteiro.

## Licença

[MIT](../../LICENSE) © 2026 Zentring LTD.

Este projeto não é afiliado à Microsoft. Windows e Visual Studio são marcas registradas da Microsoft Corporation.

O papel de parede na captura de tela é uma fan art de Blue Archive. Os direitos autorais pertencem ao criador original e aos detentores dos direitos, e estão fora da licença MIT deste projeto.
