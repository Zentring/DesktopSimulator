<div align="center">

[English](../../README.md) · [繁體中文](README.zh-TW.md) · [简体中文](README.zh-CN.md) · [日本語](README.ja.md) · **한국어** · [Español](README.es.md) · [Français](README.fr.md) · [Deutsch](README.de.md) · [Português (Brasil)](README.pt-BR.md) · [Русский](README.ru.md)

# Desktop Simulator

**Windows 태블릿을 시뮬레이션합니다: 터치, 회전, 해상도. Visual Studio가 필요 없습니다.**

<img src="../images/demo.gif" alt="호스트의 Claude Code가 시뮬레이터를 조작하는 모습. 화면 둘레의 빛과 배지가 AI의 조작을 나타냄" width="1100">

Visual Studio 2012/2013에 포함되어 있던 Windows Simulator를 Windows Child Session(자식 세션) 기반으로 다시 구현했습니다.<br>
네이티브 C++(Win32 + ATL), 단일 실행 파일. .NET, Electron, WebView를 사용하지 않습니다.

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](../../LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%2011-0078D4)
![Language](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Runtime](https://img.shields.io/badge/runtime-static%20CRT%20%2B%20ATL-lightgrey)

</div>

---

## 시뮬레이터

<div align="center">
<img src="../images/screenshot.jpg" alt="왼쪽: 호스트의 Windows 11. 오른쪽: Desktop Simulator 안에서 실행 중인 동일한 빌드의 Windows 11. Windows 8 태블릿 프레임이며 툴바는 오른쪽에 있음" width="1100">
</div>

### 기능

| 기능 | 설명 |
|---|---|
| **기기 프레임** | 테두리 없는 둥근 Windows 8 태블릿 외형. 베젤의 물리 Windows 버튼은 Windows 키를 전송하며, 프레임의 아무 곳이나 끌어서 창을 이동할 수 있음 |
| **한 손가락 터치** | 마우스가 실제 터치 입력이 되어 MS-RDPEI로 전달됨. 웹 페이지는 `pointerType: "touch"`인 Pointer Events를 받음 |
| **두 손가락 제스처** | 핀치 확대/축소와 회전. 화면의 두 점으로 위치를 잡고 마우스 휠로 조작함. AI 제어 에이전트가 필요하며, 없으면 설치할지 물어봄 |
| **가장자리 스와이프** | 한 손가락 터치가 켜져 있으면 프레임에서 화면 안으로 끌기. 터치 모드 중에는 프레임을 끌어도 창이 움직이지 않음 |
| **회전** | 시계 방향 또는 반시계 방향으로 90°. 창이 제자리에서 모양을 바꾸고, Windows 버튼과 전면 카메라가 해당 가장자리로 이동함 |
| **해상도** | 원본 시뮬레이터와 같은 9가지 프리셋. 물리적 크기와 배율을 함께 시뮬레이션함 |
| **스크린샷** | 바탕 화면에 PNG로 저장 |
| **항상 위** | 프레임과 툴바가 함께 맨 위에 유지됨 |
| **분리형 툴바** | 프레임 옆에 도킹되는 작은 창. 클릭해도 포커스를 가져가지 않으므로 세션으로 가는 키보드 입력이 끊기지 않음 |

### 동작 방식

```mermaid
flowchart LR
    subgraph Host["호스트 (DesktopSimulator.exe)"]
        Skin["기기 프레임<br/>MainWindow"]
        Tool["툴바<br/>ToolbarWindow"]
        Touch["TouchController<br/>마우스 → 터치 주입"]
        Rdp["RdpHost<br/>MsRdpClient10 ActiveX"]
        Skin --- Tool
        Skin --> Rdp
        Touch --> Rdp
    end
    Rdp -- "ConnectToChildSession<br/>localhost, CredSSP" --> Child["Child Session<br/>완전한 Windows 데스크톱"]
    Touch -. "InjectTouchInput<br/>MS-RDPEI" .-> Child
```

- 화면은 **Child Session**에서 가져옵니다. Child Session은 Windows에 내장된 중첩 로컬 세션으로, 호스트의 Windows 설치, 사용자 프로필, 파일 시스템을 공유합니다.
- 터치는 `InjectTouchInput`으로 앱 자체의 창에 주입되고, RDP 컨트롤이 이를 MS-RDPEI로 전달합니다. 터치 자체는 세션 안의 에이전트가 필요하지 않습니다.
- 해상도, 물리적 크기, 방향, 배율은 `UpdateSessionDisplaySettings`를 통해 재연결 없이 실시간으로 적용됩니다.

### 사용법

실행하면 앱이 자동으로 연결하며, 보통은 아무것도 요구하지 않습니다. Windows가 Child Session에 스스로 로그인하지 못할 때(예: Windows에 로그인한 뒤에 Child Session을 켠 경우)에만 Windows 자체 보안 창이 나타나며, 거기에 현재 계정의 암호를 입력합니다. Child Session을 켠 뒤 Windows에서 로그아웃했다가 다시 로그인하면 이 창은 나타나지 않아야 합니다. DesktopSimulator는 암호를 요구하거나 읽거나 저장하지 않습니다.

| 버튼 | 동작 |
|---|---|
| <img src="../images/icons/close.png" width="24" alt="close"> <img src="../images/icons/minimize.png" width="24" alt="minimize"> | 닫기, 최소화 |
| <img src="../images/icons/topmost.png" width="24" alt="topmost"> | 항상 위 |
| <img src="../images/icons/touch.png" width="24" alt="touch"> | 한 손가락 터치 켜기/끄기 |
| <img src="../images/icons/pinch-zoom.png" width="24" alt="pinch-zoom"> | 핀치 확대/축소 켜기/끄기 |
| <img src="../images/icons/rotate-gesture.png" width="24" alt="rotate-gesture"> | 두 손가락 회전 켜기/끄기 |
| <img src="../images/icons/rotate-clockwise.png" width="24" alt="rotate-clockwise"> <img src="../images/icons/rotate-counterclockwise.png" width="24" alt="rotate-counterclockwise"> | 시계 방향, 반시계 방향 회전 |
| <img src="../images/icons/resolution.png" width="24" alt="resolution"> | 해상도 선택 |
| <img src="../images/icons/zoom.png" width="24" alt="zoom"> | 창 확대/축소: 화면에 맞춤, 100%, 75%, 50% |
| <img src="../images/icons/screenshot.png" width="24" alt="screenshot"> | 바탕 화면에 스크린샷 저장 |
| <img src="../images/icons/ai-agent.png" width="24" alt="ai-agent"> | AI 제어 설정 |
| <img src="../images/icons/pause-ai.png" width="24" alt="pause-ai"> | AI 제어 일시중지 또는 재개 |

- RDP 창에 포커스가 있는 동안 Windows 키와 `Alt+Tab`은 세션으로 바로 전달됩니다.
- **언어**는 Windows 설정의 표시 언어 순서를 따라 지원되는 첫 번째 언어를 사용하며, 없으면 영어를 사용합니다. `--lang=<태그>`로 직접 지정할 수 있습니다: `en`, `zh-TW`, `zh-CN`, `ja`, `ko`, `es`, `fr`, `de`, `pt-BR`, `ru`.
- **Ctrl+Alt+T**는 터치 모드를 강제로 끕니다. RDP 컨트롤에 포커스가 있으면 키 입력이 세션으로 들어가므로, 이 탈출용 단축키는 시뮬레이터가 직접 가로챕니다.
- **Ctrl+Alt+P**는 언제든 AI 제어를 일시중지하거나 재개합니다. 창을 최소화해도 동작합니다.
- 창을 닫으면 연결만 끊어집니다. Child Session은 로그아웃되지 않으며, 다음 연결 때까지 프로그램과 상태가 유지됩니다.
- 세션 안에서 로그아웃하면 시뮬레이터가 닫힙니다.

## AI 제어

AI 도구는 Child Session 안에서 작업합니다. 같은 계정의 별도 데스크톱으로, 파일은 공유되지만 열려 있는 창과 입력은 공유되지 않습니다. 그 안에서 스크린샷, 클릭, 입력을 하며 내 마우스, 키보드, 창에는 손대지 않습니다.

**샌드박스가 아닙니다.** Child Session은 같은 Windows 계정입니다. 파일, 프로필, 네트워크는 공유되고 데스크톱, 창, 입력만 분리됩니다. 에이전트는 `127.0.0.1`에서 무작위 토큰으로 수신하며 토큰은 내 계정만 읽을 수 있지만, 내 계정으로 실행되는 모든 프로그램이 사용할 수 있습니다. 로그인해 있는 다른 세션과 똑같이 취급하세요. [보안 및 설치 세부 정보](../security.md)(영어).

- **격리**: 동작은 Child Session 안의 에이전트를 통해 전달되며 호스트의 입력을 쓰지 않습니다. AI가 작업하는 동안에도 내 작업을 계속할 수 있습니다.
- **보임**: AI가 조작하는 동안 화면 둘레에 빛과 클라이언트 이름이 적힌 배지가 나타나고, 멈춘 뒤 약 2.5초 후 사라집니다. 설정에서 끌 수 있습니다.
- **언제든 멈출 수 있음**: 일시중지 버튼(또는 Ctrl+Alt+P)을 누르면 에이전트가 모든 호출을 거부하고 AI가 실행한 프로그램을 동결합니다. 설정에서 그 프로그램을 종료하거나 에이전트를 중지할 수 있습니다. [자세히](../security.md)(영어).
- **모든 MCP 클라이언트**: `sessionctl mcp`는 MCP 서버이며 Claude, Codex, Gemini 공용 스킬이 함께 제공됩니다: [설정 방법](../ai-setup.md)

### AI 도구로 설정

Claude Code, Codex CLI 또는 Gemini CLI에 붙여 넣습니다. AI가 DesktopSimulator를 직접 내려받아 설치하며, 다운로드를 릴리스의 SHA-256으로 검증합니다. 보통은 사용자가 할 일이 없고, Windows가 암호를 요구할 때만(사용법 참고) 멈추고 요청합니다. 수동 절차: [설정 방법](../ai-setup.md).

**프롬프트가 하는 일:** GitHub에서 릴리스 zip을 내려받고 릴리스에 게시된 체크섬으로 SHA-256을 검증합니다. `DesktopSimulator.exe`, `sessionctl.exe`, `SessionAgent.exe`를 `%LOCALAPPDATA%\DesktopSimulator\bin`에 복사하고, Child Session 안에서만 에이전트를 시작하는 사용자별 로그온 작업을 등록하며, AI 도구에 `desktop-simulator`라는 MCP 서버를 등록합니다. 제거하려면 DesktopSimulator 설정에서 제거를 누르고 그 폴더를 삭제한 뒤 사용하는 도구의 `mcp remove desktop-simulator`를 실행합니다.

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

## 요구 사항

- Windows 8.1 이상(Home 포함). Windows 11에서 개발했으며 Windows 8.1, 10에서도 테스트했습니다. Home에서는 원격 데스크톱 설정 페이지가 지원되지 않는다고 표시하지만 Child Session은 동작함
- 원격 데스크톱 연결이 비활성화되지 않았을 것(레지스트리 값 `fDenyTSConnections`가 0, 기본값). RDP Wrapper 같은 도구는 필요하지 않음
- **Child Session** 활성화. 앱은 시작할 때 앞의 두 항목을 확인하고, 부족한 것을 창에 설명함
- 계정 암호로 로그인한 세션. PIN 로그인이 동작하는지는 아직 검증 중임. [기능 명세](../features.md)(번체 중국어)의 "原版的限制與本專案的改進"(원본의 한계와 여기서의 개선)을 참조

<details>
<summary>Child Session 확인 및 활성화</summary>

Microsoft는 설정 스위치 없이 API 방식만 문서화합니다. 활성화는 [`WTSEnableChildSessions`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsenablechildsessions), 확인은 [`WTSIsChildSessionsEnabled`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsischildsessionsenabled)를 사용합니다.

확인(표준 권한):

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSIsChildSessionsEnabled(out bool enabled);'
$enabled = $false
[void][Wts.Api]::WTSIsChildSessionsEnabled([ref]$enabled)
$enabled
```

활성화한 뒤 로그아웃했다가 다시 로그인합니다. 문서에는 관리자 권한이 필요하다고 되어 있으나, 테스트에서는 Windows 11 Home(빌드 26300)의 관리자 권한이 아닌 계정에서도 성공했습니다:

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSEnableChildSessions(bool enable);'
[Wts.Api]::WTSEnableChildSessions($true)
```

</details>

## 빌드

"C++를 사용한 데스크톱 개발" 워크로드와 ATL이 설치된 Visual Studio가 필요합니다.

```powershell
msbuild DesktopSimulator.sln /p:Configuration=Release /p:Platform=x64
```

출력은 `bin\x64\Release\DesktopSimulator.exe`입니다. CRT와 ATL이 정적으로 링크되므로 런타임을 설치할 필요가 없습니다.

## 알려진 제한

- **두 손가락 제스처 없음**(핀치, 회전). 인젝터와 RDP 입력 창은 모두 두 개의 접점을 받지만 원격 쪽은 하나만 받습니다. 원인은 `mstscax` 내부에 있습니다. 조사 내용과 가능한 방향은 [기능 명세](../features.md)의 "雙指（捏合、旋轉）：擱置"(두 손가락(핀치, 회전): 보류) 절(번체 중국어)에 있습니다.
- **스크린샷은 표시된 픽셀을 캡처합니다.** 창이 축소된 경우 이미지는 세션 해상도로 다시 확대되므로, 축소하면서 잃은 세부 정보는 복원되지 않습니다.
- 세션의 키보드 레이아웃은 로컬 설정과 동기화되지 않습니다.
- 네트워크 및 위치 시뮬레이션은 구현되어 있지 않습니다.

## 문서

[docs/features.md](../features.md)(번체 중국어)는 원본 기능과의 비교, 리버스 엔지니어링과 테스트에서 얻은 결과(각각 문서화됨, 테스트됨, 추정됨으로 표시), 터치 주입의 절충점, 로드맵을 다룹니다.

## 라이선스

[MIT](../../LICENSE) © 2026 Zentring LTD.

이 프로젝트는 Microsoft와 관련이 없습니다. Windows와 Visual Studio는 Microsoft Corporation의 상표입니다.

스크린샷의 배경 화면은 Blue Archive(블루 아카이브)의 팬 아트입니다. 저작권은 원 제작자와 권리자에게 있으며, 이 프로젝트의 MIT 라이선스 범위에 포함되지 않습니다.
