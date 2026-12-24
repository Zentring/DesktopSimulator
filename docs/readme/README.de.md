<div align="center">

[English](../../README.md) · [繁體中文](README.zh-TW.md) · [简体中文](README.zh-CN.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [Español](README.es.md) · [Français](README.fr.md) · **Deutsch** · [Português (Brasil)](README.pt-BR.md) · [Русский](README.ru.md)

# Desktop Simulator

**Ein Windows-Tablet simulieren: Touch, Drehung, Auflösung. Ohne Visual Studio.**

<img src="../images/demo.gif" alt="Claude Code auf dem Host steuert den Simulator; Leuchten und Badge zeigen, dass eine KI steuert" width="1100">

Eine Neuimplementierung des Windows Simulators aus Visual Studio 2012/2013, aufgebaut auf den Child Sessions (untergeordnete Sitzungen) von Windows.<br>
Natives C++ (Win32 + ATL), eine einzelne ausführbare Datei. Kein .NET, kein Electron, kein WebView.

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](../../LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%2011-0078D4)
![Language](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Runtime](https://img.shields.io/badge/runtime-static%20CRT%20%2B%20ATL-lightgrey)

</div>

---

## Simulator

<div align="center">
<img src="../images/screenshot.jpg" alt="Links: das Windows 11 des Hosts. Rechts: derselbe Windows-11-Build im Desktop Simulator, in einem Windows-8-Tablet-Rahmen mit der Symbolleiste auf der rechten Seite" width="1100">
</div>

### Funktionen

| Funktion | Beschreibung |
|---|---|
| **Geräterahmen** | Randloses Windows-8-Tablet-Design mit abgerundeten Ecken. Die physische Windows-Taste auf dem Rahmen sendet die Windows-Taste; zum Verschieben des Fensters den Rahmen an beliebiger Stelle ziehen |
| **Ein-Finger-Touch** | Die Maus wird zu echter Toucheingabe, übertragen über MS-RDPEI. Webseiten erhalten Pointer Events mit `pointerType: "touch"` |
| **Zwei-Finger-Gesten** | Zoomen und Drehen, ausgerichtet mit zwei Punkten auf dem Bildschirm und gesteuert mit dem Mausrad. Benötigt den KI-Steuerungsagenten; die App bietet die Installation an |
| **Wischen vom Rand** | Bei aktivem Ein-Finger-Touch vom Rahmen in den Bildschirm ziehen. Solange ein Touch-Modus aktiv ist, verschiebt der Rahmen das Fenster nicht |
| **Drehung** | 90° im oder gegen den Uhrzeigersinn. Das Fenster wird an Ort und Stelle umgeformt; Windows-Taste und Frontkamera wandern an den passenden Rand |
| **Auflösung** | Dieselben neun Voreinstellungen wie im ursprünglichen Simulator; physische Größe und Skalierungsfaktor werden gemeinsam simuliert |
| **Screenshot** | Speichert ein PNG auf dem Desktop |
| **Immer im Vordergrund** | Rahmen und Symbolleiste bleiben gemeinsam im Vordergrund |
| **Abgesetzte Symbolleiste** | Ein kleines Fenster neben dem Rahmen. Ein Klick darauf übernimmt nicht den Fokus, sodass die Tastatureingabe in die Sitzung nicht unterbrochen wird |

### Funktionsweise

```mermaid
flowchart LR
    subgraph Host["Host (DesktopSimulator.exe)"]
        Skin["Geräterahmen<br/>MainWindow"]
        Tool["Symbolleiste<br/>ToolbarWindow"]
        Touch["TouchController<br/>Maus → Touch-Injektion"]
        Rdp["RdpHost<br/>MsRdpClient10 ActiveX"]
        Skin --- Tool
        Skin --> Rdp
        Touch --> Rdp
    end
    Rdp -- "ConnectToChildSession<br/>localhost, CredSSP" --> Child["Child Session<br/>ein vollständiger Windows-Desktop"]
    Touch -. "InjectTouchInput<br/>MS-RDPEI" .-> Child
```

- Das Bild stammt aus einer **Child Session**: einer in Windows integrierten, verschachtelten lokalen Sitzung, die sich die Windows-Installation, das Benutzerprofil und das Dateisystem des Hosts teilt.
- Touch wird mit `InjectTouchInput` in das eigene Fenster der App injiziert; das RDP-Steuerelement leitet ihn über MS-RDPEI weiter. Für Touch selbst ist kein Agent in der Sitzung nötig.
- Auflösung, physische Größe, Ausrichtung und Skalierung werden über `UpdateSessionDisplaySettings` live angewendet, ohne neu zu verbinden.

### Verwendung

Beim Start verbindet sich die App automatisch und fragt normalerweise nichts ab. Nur wenn Windows die Child Session nicht selbst anmelden kann (zum Beispiel, weil Child Sessions erst nach Ihrer Windows-Anmeldung aktiviert wurden), zeigt Windows sein eigenes Sicherheitsfenster: Dort das Passwort des aktuellen Kontos eingeben. Nach dem Aktivieren von Child Sessions sollte das Abmelden von Windows und erneute Anmelden die Abfrage beseitigen. DesktopSimulator fragt nie nach einem Passwort, liest keines und speichert keines.

| Schaltfläche | Aktion |
|---|---|
| <img src="../images/icons/close.png" width="24" alt="close"> <img src="../images/icons/minimize.png" width="24" alt="minimize"> | Schließen, minimieren |
| <img src="../images/icons/topmost.png" width="24" alt="topmost"> | Immer im Vordergrund |
| <img src="../images/icons/touch.png" width="24" alt="touch"> | Ein-Finger-Touch ein/aus |
| <img src="../images/icons/pinch-zoom.png" width="24" alt="pinch-zoom"> | Zoom mit zwei Fingern ein/aus |
| <img src="../images/icons/rotate-gesture.png" width="24" alt="rotate-gesture"> | Drehen mit zwei Fingern ein/aus |
| <img src="../images/icons/rotate-clockwise.png" width="24" alt="rotate-clockwise"> <img src="../images/icons/rotate-counterclockwise.png" width="24" alt="rotate-counterclockwise"> | Im Uhrzeigersinn, gegen den Uhrzeigersinn drehen |
| <img src="../images/icons/resolution.png" width="24" alt="resolution"> | Auflösung wählen |
| <img src="../images/icons/zoom.png" width="24" alt="zoom"> | Fensterzoom: An Bildschirm anpassen, 100 %, 75 %, 50 % |
| <img src="../images/icons/screenshot.png" width="24" alt="screenshot"> | Screenshot auf den Desktop |
| <img src="../images/icons/ai-agent.png" width="24" alt="ai-agent"> | Einstellungen der KI-Steuerung |
| <img src="../images/icons/pause-ai.png" width="24" alt="pause-ai"> | KI-Steuerung pausieren oder fortsetzen |

- Die Windows-Taste und `Alt+Tab` gehen direkt in die Sitzung, solange das RDP-Fenster den Fokus hat.
- **Sprache**: folgt der Reihenfolge der Windows-Anzeigesprachen und nimmt die erste unterstützte, sonst Englisch. Mit `--lang=<Tag>` lässt sie sich erzwingen: `en`, `zh-TW`, `zh-CN`, `ja`, `ko`, `es`, `fr`, `de`, `pt-BR`, `ru`.
- **Ctrl+Alt+T** deaktiviert den Touch-Modus zwangsweise. Solange das RDP-Steuerelement den Fokus hat, gehen Tastenanschläge in die Sitzung; dieses Notfall-Tastenkürzel wird daher vom Simulator selbst abgefangen.
- **Ctrl+Alt+P** pausiert oder setzt die KI-Steuerung von überall aus fort, auch bei minimiertem Fenster.
- Das Schließen des Fensters trennt nur die Verbindung. Die Child Session wird nicht abgemeldet; ihre Programme und ihr Zustand bleiben bis zur nächsten Verbindung erhalten.
- Das Abmelden innerhalb der Sitzung schließt den Simulator.

## KI-Steuerung

Ein KI-Tool arbeitet in der Child Session, einem getrennten Desktop desselben Kontos: Dateien werden geteilt, geöffnete Fenster und Eingaben nicht. Dort macht es Screenshots, klickt und tippt, ohne Ihre Maus, Tastatur oder Fenster zu berühren.

**Keine Sandbox.** Die Child Session ist dasselbe Windows-Konto: Dateien, Profil und Netzwerk werden geteilt, nur Desktop, Fenster und Eingabe sind getrennt. Der Agent lauscht auf `127.0.0.1` mit einem zufälligen Token, den nur Ihr Konto lesen kann, aber jedes Programm, das unter Ihrem Konto läuft, kann ihn nutzen. Behandeln Sie sie wie jede andere Sitzung, bei der Sie angemeldet sind. [Sicherheits- und Installationsdetails](../security.md) (Englisch).

- **Getrennt**: Aktionen laufen über einen Agenten in der Child Session, nicht über die Eingabe des Hosts; Sie können weiterarbeiten, während die KI handelt.
- **Sichtbar**: Während eine KI steuert, erscheinen ein Leuchten um den Bildschirm und ein Badge mit dem Namen des Clients; beides verblasst etwa 2,5 Sekunden nach dem Ende. In den Einstellungen abschaltbar.
- **Jederzeit stoppbar**: Die Pause-Schaltfläche (oder Ctrl+Alt+P) lässt den Agent jeden Aufruf ablehnen und friert die von der KI gestarteten Programme ein. In den Einstellungen lassen sich diese Programme beenden oder der Agent stoppen. [Details](../security.md) (Englisch).
- **Jeder MCP-Client**: `sessionctl mcp` ist ein MCP-Server, mit einem gemeinsamen Skill für Claude, Codex und Gemini: [Einrichtung](../ai-setup.md).

### Mit einem KI-Tool einrichten

In Claude Code, Codex CLI oder Gemini CLI einfügen. Sie lädt DesktopSimulator selbst herunter, installiert es und prüft den Download gegen den SHA-256 des Releases. Normalerweise ist nichts von Ihnen nötig; nur wenn Windows nach Ihrem Passwort fragt (siehe Verwendung), hält sie an und bittet darum. Manuelle Schritte: [Einrichtung](../ai-setup.md).

**Was der Prompt tut:** lädt das Release-Zip von GitHub herunter und prüft dessen SHA-256 gegen die mit dem Release veröffentlichte Prüfsumme; kopiert `DesktopSimulator.exe`, `sessionctl.exe` und `SessionAgent.exe` nach `%LOCALAPPDATA%\DesktopSimulator\bin`; registriert eine benutzerbezogene Anmeldeaufgabe, die den Agent nur innerhalb einer Child Session startet; registriert in Ihrem KI-Tool einen MCP-Server namens `desktop-simulator`. Zum Entfernen: Schaltfläche „Entfernen“ in den Einstellungen von DesktopSimulator, den Ordner löschen und `mcp remove desktop-simulator` Ihres Tools ausführen.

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

## Voraussetzungen

- Windows 8.1 oder neuer, einschließlich Home; entwickelt unter Windows 11 und zusätzlich unter Windows 8.1 und 10 getestet. Unter Home meldet die Einstellungsseite für Remotedesktop die Funktion als nicht unterstützt, Child Sessions funktionieren dennoch
- Remotedesktopverbindungen nicht deaktiviert (Registrierungswert `fDenyTSConnections` ist 0, der Standardwert). Werkzeuge wie RDP Wrapper sind nicht nötig
- **Child Sessions** aktiviert. Die App prüft die ersten beiden Punkte beim Start und erklärt im Fenster, was fehlt
- Eine Sitzung, die mit dem Kontopasswort angemeldet ist. Ob die Anmeldung per PIN funktioniert, wird noch geprüft; siehe „原版的限制與本專案的改進" (Grenzen des Originals und Verbesserungen hier) in der [Funktionsspezifikation](../features.md) (auf Traditionellem Chinesisch)

<details>
<summary>Child Sessions prüfen und aktivieren</summary>

Microsoft dokumentiert nur den Weg über die API, keinen Schalter in den Einstellungen: [`WTSEnableChildSessions`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsenablechildsessions) aktiviert die Funktion, [`WTSIsChildSessionsEnabled`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsischildsessionsenabled) prüft sie.

Prüfen (Standardrechte):

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSIsChildSessionsEnabled(out bool enabled);'
$enabled = $false
[void][Wts.Api]::WTSIsChildSessionsEnabled([ref]$enabled)
$enabled
```

Aktivieren, danach ab- und wieder anmelden. Laut Dokumentation sind Administratorrechte erforderlich; im Test gelang es unter Windows 11 Home (Build 26300) auch aus einem Konto ohne erhöhte Rechte:

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSEnableChildSessions(bool enable);'
[Wts.Api]::WTSEnableChildSessions($true)
```

</details>

## Build

Erfordert Visual Studio mit der Workload „Desktopentwicklung mit C++" und ATL.

```powershell
msbuild DesktopSimulator.sln /p:Configuration=Release /p:Platform=x64
```

Die Ausgabe ist `bin\x64\Release\DesktopSimulator.exe`. CRT und ATL sind statisch gelinkt, daher muss keine Laufzeitumgebung installiert werden.

## Bekannte Einschränkungen

- **Keine Zwei-Finger-Gesten** (Zoomen, Drehen). Der Injektor und das RDP-Eingabefenster erhalten beide zwei Kontakte, die Gegenseite empfängt jedoch nur einen; die Ursache liegt in `mstscax`. Die Untersuchung und mögliche Ansätze stehen in der [Funktionsspezifikation](../features.md), Abschnitt „雙指（捏合、旋轉）：擱置" (Zwei Finger (Pinch, Drehen): zurückgestellt) (auf Traditionellem Chinesisch).
- **Screenshots erfassen die angezeigten Pixel.** Wird das Fenster verkleinert dargestellt, wird das Bild auf die Sitzungsauflösung hochskaliert; beim Verkleinern verlorene Details kehren nicht zurück.
- Das Tastaturlayout der Sitzung wird nicht mit der lokalen Einstellung synchronisiert.
- Netzwerk- und Standortsimulation sind nicht implementiert.

## Dokumentation

[docs/features.md](../features.md) (auf Traditionellem Chinesisch) behandelt den Vergleich mit den Funktionen des Originals, Erkenntnisse aus Reverse Engineering und Tests (jeweils als dokumentiert, getestet oder abgeleitet gekennzeichnet), die Abwägungen bei der Touch-Injektion und die Roadmap.

## Lizenz

[MIT](../../LICENSE) © 2026 Zentring LTD.

Dieses Projekt steht in keiner Verbindung zu Microsoft. Windows und Visual Studio sind Marken der Microsoft Corporation.

Das Hintergrundbild im Screenshot ist Fan-Art zu Blue Archive. Das Urheberrecht liegt bei der ursprünglichen Urheberin bzw. dem ursprünglichen Urheber und den Rechteinhabern und fällt nicht unter die MIT-Lizenz dieses Projekts.
