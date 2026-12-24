<div align="center">

[English](../../README.md) · [繁體中文](README.zh-TW.md) · [简体中文](README.zh-CN.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · **Español** · [Français](README.fr.md) · [Deutsch](README.de.md) · [Português (Brasil)](README.pt-BR.md) · [Русский](README.ru.md)

# Desktop Simulator

**Simula una tableta Windows: táctil, rotación y resolución. Sin necesidad de Visual Studio.**

<img src="../images/demo.gif" alt="Claude Code en el equipo anfitrión operando el simulador; el resplandor y la insignia indican que una IA tiene el control" width="1100">

Una reimplementación del Windows Simulator incluido en Visual Studio 2012/2013, construida sobre las Child Sessions de Windows.<br>
C++ nativo (Win32 + ATL), un único ejecutable. Sin .NET, sin Electron, sin WebView.

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](../../LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%2011-0078D4)
![Language](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Runtime](https://img.shields.io/badge/runtime-static%20CRT%20%2B%20ATL-lightgrey)

</div>

---

## Simulador

<div align="center">
<img src="../images/screenshot.jpg" alt="Izquierda: el Windows 11 del host. Derecha: la misma compilación de Windows 11 dentro de Desktop Simulator, en un marco de tableta Windows 8 con la barra de herramientas a la derecha" width="1100">
</div>

### Características

| Característica | Descripción |
|---|---|
| **Marco del dispositivo** | Aspecto de tableta Windows 8, sin bordes y con esquinas redondeadas. El botón físico de Windows, ubicado en el bisel, envía la tecla Windows; arrastre desde cualquier punto del marco para mover la ventana |
| **Táctil de un dedo** | El ratón se convierte en entrada táctil real, enviada por MS-RDPEI. Las páginas web reciben Pointer Events con `pointerType: "touch"` |
| **Gestos con dos dedos** | Pellizco para zoom y rotación, apuntando con dos puntos en pantalla y usando la rueda del ratón. Requiere el agente de control de IA; la aplicación ofrece instalarlo |
| **Deslizamiento desde el borde** | Con el táctil de un dedo activado, arrastre desde el marco hacia la pantalla. Con cualquier modo táctil activo, el marco no mueve la ventana |
| **Rotación** | 90° en sentido horario o antihorario. La ventana cambia de forma en su lugar; el botón de Windows y la cámara frontal pasan al borde correspondiente |
| **Resolución** | Los mismos nueve ajustes preestablecidos del simulador original, con simulación conjunta del tamaño físico y del factor de escala |
| **Captura de pantalla** | Guarda un PNG en el escritorio |
| **Siempre visible** | El marco y la barra de herramientas permanecen al frente juntos |
| **Barra de herramientas independiente** | Una ventana pequeña acoplada junto al marco. Al hacer clic en ella no toma el foco, por lo que la entrada de teclado hacia la sesión no se interrumpe |

### Funcionamiento

```mermaid
flowchart LR
    subgraph Host["Host (DesktopSimulator.exe)"]
        Skin["Marco del dispositivo<br/>MainWindow"]
        Tool["Barra de herramientas<br/>ToolbarWindow"]
        Touch["TouchController<br/>ratón → inyección táctil"]
        Rdp["RdpHost<br/>MsRdpClient10 ActiveX"]
        Skin --- Tool
        Skin --> Rdp
        Touch --> Rdp
    end
    Rdp -- "ConnectToChildSession<br/>localhost, CredSSP" --> Child["Child Session<br/>un escritorio Windows completo"]
    Touch -. "InjectTouchInput<br/>MS-RDPEI" .-> Child
```

- La imagen proviene de una **Child Session** (sesión secundaria): una sesión local anidada incluida en Windows, que comparte la instalación de Windows, el perfil de usuario y el sistema de archivos del host.
- La entrada táctil se inyecta en la ventana de la propia aplicación con `InjectTouchInput`; el control RDP la reenvía por MS-RDPEI. La entrada táctil en sí no necesita ningún agente dentro de la sesión.
- La resolución, el tamaño físico, la orientación y la escala se aplican en vivo mediante `UpdateSessionDisplaySettings`, sin reconectar.

### Uso

Al iniciarse, la aplicación se conecta automáticamente y normalmente no pide nada. Solo cuando Windows no puede iniciar sesión por sí mismo en la Child Session (por ejemplo, si se habilitaron las Child Sessions después de iniciar sesión en Windows) muestra su propia ventana de Seguridad de Windows: introduzca ahí la contraseña de la cuenta actual. Cerrar sesión en Windows y volver a entrar después de habilitar las Child Sessions debería eliminar la solicitud. DesktopSimulator nunca solicita, lee ni guarda una contraseña.

| Botón | Acción |
|---|---|
| <img src="../images/icons/close.png" width="24" alt="close"> <img src="../images/icons/minimize.png" width="24" alt="minimize"> | Cerrar, minimizar |
| <img src="../images/icons/topmost.png" width="24" alt="topmost"> | Siempre visible |
| <img src="../images/icons/touch.png" width="24" alt="touch"> | Activar o desactivar el táctil de un dedo |
| <img src="../images/icons/pinch-zoom.png" width="24" alt="pinch-zoom"> | Activar o desactivar pellizcar para zoom |
| <img src="../images/icons/rotate-gesture.png" width="24" alt="rotate-gesture"> | Activar o desactivar la rotación con dos dedos |
| <img src="../images/icons/rotate-clockwise.png" width="24" alt="rotate-clockwise"> <img src="../images/icons/rotate-counterclockwise.png" width="24" alt="rotate-counterclockwise"> | Girar en sentido horario, antihorario |
| <img src="../images/icons/resolution.png" width="24" alt="resolution"> | Elegir resolución |
| <img src="../images/icons/zoom.png" width="24" alt="zoom"> | Zoom de la ventana: ajustar a la pantalla, 100%, 75%, 50% |
| <img src="../images/icons/screenshot.png" width="24" alt="screenshot"> | Captura de pantalla en el escritorio |
| <img src="../images/icons/ai-agent.png" width="24" alt="ai-agent"> | Ajustes del control por IA |
| <img src="../images/icons/pause-ai.png" width="24" alt="pause-ai"> | Pausar o reanudar el control por IA |

- La tecla Windows y `Alt+Tab` van directamente a la sesión mientras la ventana RDP tiene el foco.
- **Idioma**: sigue el orden de los idiomas de visualización de Windows y usa el primero compatible; si ninguno lo es, inglés. `--lang=<etiqueta>` lo fuerza: `en`, `zh-TW`, `zh-CN`, `ja`, `ko`, `es`, `fr`, `de`, `pt-BR`, `ru`.
- **Ctrl+Alt+T** fuerza la desactivación del modo táctil. Mientras el control RDP tiene el foco, las pulsaciones de teclas van a la sesión, por lo que el propio simulador intercepta esta combinación de escape.
- **Ctrl+Alt+P** pausa o reanuda el control por IA desde cualquier sitio, incluso con la ventana minimizada.
- Cerrar la ventana solo desconecta. La Child Session no se cierra, y sus programas y su estado se conservan hasta la siguiente conexión.
- Cerrar sesión dentro de la sesión cierra el simulador.

## Control por IA

Una herramienta de IA trabaja dentro de la Child Session, un escritorio separado de la misma cuenta: los archivos se comparten, las ventanas abiertas y la entrada no. Allí hace capturas, clics y escribe, sin tocar su ratón, teclado ni ventanas.

**No es un sandbox.** La Child Session es la misma cuenta de Windows: archivos, perfil y red se comparten, y solo el escritorio, las ventanas y la entrada están separados. El agente escucha en `127.0.0.1` con un token aleatorio que solo su cuenta puede leer, pero cualquier programa que se ejecute con su cuenta puede usarlo. Trátelo como cualquier sesión en la que haya iniciado sesión. [Detalles de seguridad e instalación](../security.md) (en inglés).

- **Aislado**: las acciones pasan por un agente dentro de la Child Session, no por la entrada del equipo anfitrión; puede seguir trabajando mientras la IA actúa.
- **Visible**: mientras una IA opera, aparece un resplandor alrededor de la pantalla y una insignia con el nombre del cliente; se desvanecen unos 2,5 segundos después de que termine. Se puede desactivar en Configuración.
- **Se puede detener**: el botón de pausa (o Ctrl+Alt+P) hace que el agente rechace toda llamada y congela los programas que inició la IA. En Ajustes se pueden cerrar esos programas o detener el agente. [Detalles](../security.md) (en inglés).
- **Cualquier cliente MCP**: `sessionctl mcp` es un servidor MCP, con una skill común para Claude, Codex y Gemini: [configuración](../ai-setup.md).

### Configurar con una herramienta de IA

Péguelo en Claude Code, Codex CLI o Gemini CLI. Descarga e instala DesktopSimulator por sí misma y comprueba la descarga con el SHA-256 de la versión. Normalmente no necesita nada de usted; solo si Windows le pide su contraseña (véase Uso) se detiene y se la solicita. Pasos manuales: [configuración](../ai-setup.md).

**Qué hace el prompt:** descarga el zip de la versión desde GitHub y verifica su SHA-256 con la suma de comprobación publicada junto a la versión; copia `DesktopSimulator.exe`, `sessionctl.exe` y `SessionAgent.exe` en `%LOCALAPPDATA%\DesktopSimulator\bin`; registra una tarea de inicio de sesión por usuario que arranca el agente solo dentro de una Child Session; y registra en su herramienta de IA un servidor MCP llamado `desktop-simulator`. Para quitarlo: use el botón Quitar de la configuración de DesktopSimulator, borre esa carpeta y ejecute `mcp remove desktop-simulator` de su herramienta.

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

- Windows 8.1 o posterior, incluida la edición Home; desarrollado en Windows 11 y probado también en Windows 8.1 y 10. En Home, la página de configuración de Escritorio remoto indica que no es compatible, pero las Child Sessions funcionan igualmente
- Conexiones de Escritorio remoto no deshabilitadas (el valor de registro `fDenyTSConnections` es 0, el valor predeterminado). No se necesitan herramientas como RDP Wrapper
- **Child Sessions** habilitadas. La aplicación comprueba los dos primeros puntos al iniciar e indica en la ventana qué falta
- Una sesión iniciada con contraseña de cuenta. Aún se verifica si el inicio de sesión con PIN funciona; consulte «原版的限制與本專案的改進» (límites del original y mejoras aquí) en la [especificación de funciones](../features.md) (en chino tradicional)

<details>
<summary>Comprobar y habilitar las Child Sessions</summary>

Microsoft documenta solo la vía por API, sin ningún interruptor en la configuración: [`WTSEnableChildSessions`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsenablechildsessions) la habilita y [`WTSIsChildSessionsEnabled`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsischildsessionsenabled) la comprueba.

Comprobar (privilegios estándar):

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSIsChildSessionsEnabled(out bool enabled);'
$enabled = $false
[void][Wts.Api]::WTSIsChildSessionsEnabled([ref]$enabled)
$enabled
```

Habilitar y, después, cerrar sesión y volver a iniciarla. La documentación exige derechos de administrador; en las pruebas también funcionó desde una cuenta sin elevación en Windows 11 Home (compilación 26300):

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSEnableChildSessions(bool enable);'
[Wts.Api]::WTSEnableChildSessions($true)
```

</details>

## Compilación

Requiere Visual Studio con la carga de trabajo «Desarrollo de escritorio con C++» y ATL.

```powershell
msbuild DesktopSimulator.sln /p:Configuration=Release /p:Platform=x64
```

El resultado es `bin\x64\Release\DesktopSimulator.exe`. El CRT y ATL se enlazan de forma estática, por lo que no es necesario instalar ningún entorno de ejecución.

## Limitaciones conocidas

- **Sin gestos de dos dedos** (pellizcar, rotar). El inyector y la ventana de entrada RDP reciben ambos dos contactos, pero el lado remoto recibe solo uno; la causa está dentro de `mstscax`. La investigación y las posibles vías de solución están en la [especificación de funciones](../features.md), sección «雙指（捏合、旋轉）：擱置» (dos dedos (pellizcar, rotar): aplazado) (en chino tradicional).
- **Las capturas de pantalla toman los píxeles mostrados.** Cuando la ventana se reduce, la imagen se amplía de nuevo a la resolución de la sesión, por lo que el detalle perdido en la reducción no se recupera.
- La distribución del teclado de la sesión no se sincroniza con la configuración local.
- La simulación de red y de ubicación no está implementada.

## Documentación

[docs/features.md](../features.md) (en chino tradicional) cubre la comparación con las funciones del original, los hallazgos de la ingeniería inversa y las pruebas (cada uno marcado como documentado, probado o inferido), las contrapartidas de la inyección táctil y la hoja de ruta.

## Licencia

[MIT](../../LICENSE) © 2026 Zentring LTD.

Este proyecto no está afiliado a Microsoft. Windows y Visual Studio son marcas comerciales de Microsoft Corporation.

El fondo de pantalla de la captura es un fan art de Blue Archive. Los derechos pertenecen al creador original y a los titulares de los derechos, y quedan fuera de la licencia MIT de este proyecto.
