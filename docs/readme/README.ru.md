<div align="center">

[English](../../README.md) · [繁體中文](README.zh-TW.md) · [简体中文](README.zh-CN.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [Español](README.es.md) · [Français](README.fr.md) · [Deutsch](README.de.md) · [Português (Brasil)](README.pt-BR.md) · **Русский**

# Desktop Simulator

**Симуляция планшета Windows: сенсорный ввод, поворот, разрешение. Visual Studio не нужна.**

<img src="../images/demo.gif" alt="Claude Code на хосте управляет симулятором; свечение и значок показывают, что управляет ИИ" width="1100">

Повторная реализация Windows Simulator из Visual Studio 2012/2013 на основе дочерних сеансов (Child Sessions) Windows.<br>
Нативный C++ (Win32 + ATL), один исполняемый файл. Без .NET, Electron и WebView.

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](../../LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%2011-0078D4)
![Language](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Runtime](https://img.shields.io/badge/runtime-static%20CRT%20%2B%20ATL-lightgrey)

</div>

---

## Симулятор

<div align="center">
<img src="../images/screenshot.jpg" alt="Слева: Windows 11 хоста. Справа: та же сборка Windows 11 внутри Desktop Simulator, в корпусе планшета Windows 8 с панелью инструментов справа" width="1100">
</div>

### Возможности

| Возможность | Описание |
|---|---|
| **Корпус устройства** | Безрамочный планшет Windows 8 со скруглёнными углами. Физическая кнопка Windows на рамке отправляет клавишу Windows; окно перемещается перетаскиванием за любое место корпуса |
| **Однопальцевый ввод** | Мышь превращается в настоящий сенсорный ввод, передаваемый по MS-RDPEI. Веб-страницы получают Pointer Events с `pointerType: "touch"` |
| **Жесты двумя пальцами** | Масштаб щипком и поворот: положение задаётся двумя точками на экране, управление — колесом мыши. Нужен агент управления ИИ; приложение предлагает установить его |
| **Свайп от края** | При включённом однопальцевом вводе перетащите от рамки внутрь экрана. Пока включён любой сенсорный режим, рамка не перемещает окно |
| **Поворот** | На 90° по часовой стрелке или против неё. Окно меняет форму на месте; кнопка Windows и фронтальная камера переходят на соответствующий край |
| **Разрешение** | Те же девять пресетов, что и в оригинальном симуляторе; физический размер и масштаб имитируются вместе |
| **Снимок экрана** | Сохраняет PNG на рабочий стол |
| **Поверх всех окон** | Корпус и панель инструментов остаются сверху вместе |
| **Отдельная панель инструментов** | Небольшое окно, прикреплённое рядом с корпусом. Щелчок по нему не забирает фокус, поэтому ввод с клавиатуры в сеанс не прерывается |

### Принцип работы

```mermaid
flowchart LR
    subgraph Host["Хост (DesktopSimulator.exe)"]
        Skin["Корпус устройства<br/>MainWindow"]
        Tool["Панель инструментов<br/>ToolbarWindow"]
        Touch["TouchController<br/>мышь → сенсорная инъекция"]
        Rdp["RdpHost<br/>MsRdpClient10 ActiveX"]
        Skin --- Tool
        Skin --> Rdp
        Touch --> Rdp
    end
    Rdp -- "ConnectToChildSession<br/>localhost, CredSSP" --> Child["Child Session<br/>полноценный рабочий стол Windows"]
    Touch -. "InjectTouchInput<br/>MS-RDPEI" .-> Child
```

- Изображение берётся из **Child Session**: вложенного локального сеанса, встроенного в Windows, который использует установку Windows, профиль пользователя и файловую систему хоста.
- Сенсорный ввод внедряется в собственное окно приложения через `InjectTouchInput`; элемент управления RDP передаёт его по MS-RDPEI. Для самого сенсорного ввода агент внутри сеанса не нужен.
- Разрешение, физический размер, ориентация и масштаб применяются на лету через `UpdateSessionDisplaySettings`, без переподключения.

### Использование

При запуске приложение подключается автоматически и обычно ничего не запрашивает. Только если Windows не может войти в Child Session самостоятельно (например, Child Sessions были включены уже после вашего входа в Windows), показывается собственное окно безопасности Windows: введите там пароль текущей учётной записи. После включения Child Sessions выход из Windows и повторный вход должны убрать этот запрос. DesktopSimulator никогда не запрашивает, не читает и не хранит пароль.

| Кнопка | Действие |
|---|---|
| <img src="../images/icons/close.png" width="24" alt="close"> <img src="../images/icons/minimize.png" width="24" alt="minimize"> | Закрыть, свернуть |
| <img src="../images/icons/topmost.png" width="24" alt="topmost"> | Поверх всех окон |
| <img src="../images/icons/touch.png" width="24" alt="touch"> | Однопальцевый ввод: вкл./выкл. |
| <img src="../images/icons/pinch-zoom.png" width="24" alt="pinch-zoom"> | Масштаб щипком: вкл./выкл. |
| <img src="../images/icons/rotate-gesture.png" width="24" alt="rotate-gesture"> | Поворот двумя пальцами: вкл./выкл. |
| <img src="../images/icons/rotate-clockwise.png" width="24" alt="rotate-clockwise"> <img src="../images/icons/rotate-counterclockwise.png" width="24" alt="rotate-counterclockwise"> | Повернуть по часовой стрелке, против часовой стрелки |
| <img src="../images/icons/resolution.png" width="24" alt="resolution"> | Выбрать разрешение |
| <img src="../images/icons/zoom.png" width="24" alt="zoom"> | Масштаб окна: по размеру экрана, 100%, 75%, 50% |
| <img src="../images/icons/screenshot.png" width="24" alt="screenshot"> | Снимок экрана на рабочий стол |
| <img src="../images/icons/ai-agent.png" width="24" alt="ai-agent"> | Настройки управления ИИ |
| <img src="../images/icons/pause-ai.png" width="24" alt="pause-ai"> | Приостановить или возобновить управление ИИ |

- Клавиша Windows и `Alt+Tab` передаются прямо в сеанс, пока окно RDP находится в фокусе.
- **Язык**: следует порядку языков интерфейса Windows и берёт первый поддерживаемый, иначе английский. `--lang=<тег>` задаёт язык принудительно: `en`, `zh-TW`, `zh-CN`, `ja`, `ko`, `es`, `fr`, `de`, `pt-BR`, `ru`.
- **Ctrl+Alt+T** принудительно отключает режим сенсорного ввода. Пока в фокусе элемент управления RDP, нажатия клавиш уходят в сеанс, поэтому эту аварийную комбинацию перехватывает сам симулятор.
- **Ctrl+Alt+P** приостанавливает или возобновляет управление ИИ откуда угодно, даже при свёрнутом окне.
- Закрытие окна только разрывает соединение. Из Child Session выход не выполняется, её программы и состояние сохраняются до следующего подключения.
- Выход из системы внутри сеанса закрывает симулятор.

## Управление ИИ

ИИ-инструмент работает внутри Child Session — отдельного рабочего стола той же учётной записи: файлы общие, открытые окна и ввод — нет. Он делает снимки экрана, кликает и вводит текст, не трогая вашу мышь, клавиатуру и окна.

**Это не песочница.** Child Session — это та же учётная запись Windows: файлы, профиль и сеть общие, раздельны только рабочий стол, окна и ввод. Агент слушает `127.0.0.1` со случайным токеном, который может прочитать только ваша учётная запись, но использовать его может любая программа, запущенная от вашей учётной записи. Относитесь к ней как к любому сеансу, в который вы вошли. [Подробности о безопасности и установке](../security.md) (на английском).

- **Изоляция**: действия идут через агента внутри Child Session, а не через ввод хоста; пока ИИ работает, вы можете заниматься своими делами.
- **Видимость**: пока ИИ управляет, вокруг экрана появляется свечение и значок с именем клиента; примерно через 2,5 секунды после остановки они гаснут. Отключается в настройках.
- **Можно остановить в любой момент**: кнопка паузы (или Ctrl+Alt+P) заставляет агента отклонять все вызовы и замораживает программы, запущенные ИИ. В настройках их можно завершить или остановить агента. [Подробнее](../security.md) (на английском).
- **Любой MCP-клиент**: `sessionctl mcp` — MCP-сервер, с общим навыком для Claude, Codex и Gemini: [настройка](../ai-setup.md).

### Настройка через ИИ-инструмент

Вставьте в Claude Code, Codex CLI или Gemini CLI. ИИ сам скачает и установит DesktopSimulator, сверив загрузку с SHA-256 релиза. Обычно от вас ничего не требуется; только если Windows запросит пароль (см. «Использование»), он остановится и попросит ввести его. Ручные шаги: [настройка](../ai-setup.md).

**Что делает промпт:** скачивает zip релиза с GitHub и проверяет его SHA-256 по контрольной сумме, опубликованной вместе с релизом; копирует `DesktopSimulator.exe`, `sessionctl.exe` и `SessionAgent.exe` в `%LOCALAPPDATA%\DesktopSimulator\bin`; регистрирует пользовательскую задачу входа, которая запускает агента только внутри Child Session; регистрирует в вашем ИИ-инструменте MCP-сервер `desktop-simulator`. Чтобы удалить: кнопка «Удалить» в настройках DesktopSimulator, удалить эту папку и выполнить `mcp remove desktop-simulator` вашего инструмента.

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

## Требования

- Windows 8.1 и новее, включая Home; разработано на Windows 11 и также протестировано на Windows 8.1 и 10. В Home страница настроек удалённого рабочего стола сообщает, что функция не поддерживается, но Child Sessions работают
- Подключения удалённого рабочего стола не отключены (значение реестра `fDenyTSConnections` равно 0, это значение по умолчанию). Такие средства, как RDP Wrapper, не нужны
- Включённые **Child Sessions**. При запуске приложение проверяет первые два пункта и сообщает в окне, чего не хватает
- Сеанс, в который выполнен вход по паролю учётной записи. Работа входа по ПИН-коду ещё проверяется; см. «原版的限制與本專案的改進» (ограничения оригинала и улучшения здесь) в [спецификации функций](../features.md) (на традиционном китайском)

<details>
<summary>Проверка и включение Child Sessions</summary>

Microsoft документирует только путь через API, без переключателя в настройках: [`WTSEnableChildSessions`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsenablechildsessions) включает функцию, [`WTSIsChildSessionsEnabled`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsischildsessionsenabled) проверяет её.

Проверка (стандартные привилегии):

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSIsChildSessionsEnabled(out bool enabled);'
$enabled = $false
[void][Wts.Api]::WTSIsChildSessionsEnabled([ref]$enabled)
$enabled
```

Включение, затем выход из системы и повторный вход. Документация требует прав администратора; при тестировании вызов также удался из учётной записи без повышения прав в Windows 11 Home (сборка 26300):

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSEnableChildSessions(bool enable);'
[Wts.Api]::WTSEnableChildSessions($true)
```

</details>

## Сборка

Требуется Visual Studio с рабочей нагрузкой «Разработка классических приложений на C++» и ATL.

```powershell
msbuild DesktopSimulator.sln /p:Configuration=Release /p:Platform=x64
```

Результат: `bin\x64\Release\DesktopSimulator.exe`. CRT и ATL подключены статически, поэтому устанавливать среду выполнения не нужно.

## Известные ограничения

- **Нет жестов двумя пальцами** (масштабирование щипком, поворот). Инжектор и окно ввода RDP получают по два касания, но удалённая сторона получает только одно; причина кроется в `mstscax`. Исследование и возможные направления описаны в [спецификации функций](../features.md), раздел «雙指（捏合、旋轉）：擱置» (два пальца (щипок, поворот): отложено) (на традиционном китайском).
- **Снимки экрана захватывают отображаемые пиксели.** Если окно уменьшено, изображение увеличивается обратно до разрешения сеанса, поэтому детали, потерянные при уменьшении, не восстанавливаются.
- Раскладка клавиатуры в сеансе не синхронизируется с локальной настройкой.
- Имитация сети и местоположения не реализована.

## Документация

[docs/features.md](../features.md) (на традиционном китайском) содержит сравнение с функциями оригинала, результаты реверс-инжиниринга и тестирования (каждый помечен как документированный, проверенный или предполагаемый), компромиссы при внедрении сенсорного ввода и дорожную карту.

## Лицензия

[MIT](../../LICENSE) © 2026 Zentring LTD.

Проект не связан с Microsoft. Windows и Visual Studio являются товарными знаками Microsoft Corporation.

Обои на снимке экрана — фан-арт по игре Blue Archive. Авторские права принадлежат первоначальному автору и правообладателям и не покрываются лицензией MIT этого проекта.
