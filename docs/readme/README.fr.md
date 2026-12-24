<div align="center">

[English](../../README.md) · [繁體中文](README.zh-TW.md) · [简体中文](README.zh-CN.md) · [日本語](README.ja.md) · [한국어](README.ko.md) · [Español](README.es.md) · **Français** · [Deutsch](README.de.md) · [Português (Brasil)](README.pt-BR.md) · [Русский](README.ru.md)

# Desktop Simulator

**Simule une tablette Windows : toucher, rotation, résolution. Visual Studio n'est pas nécessaire.**

<img src="../images/demo.gif" alt="Claude Code sur l’hôte pilote le simulateur ; la lueur et le badge indiquent qu’une IA a la main" width="1100">

Une réimplémentation du Windows Simulator livré avec Visual Studio 2012/2013, construite sur les Child Sessions (sessions enfants) de Windows.<br>
C++ natif (Win32 + ATL), un seul exécutable. Sans .NET, sans Electron, sans WebView.

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](../../LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%2011-0078D4)
![Language](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Runtime](https://img.shields.io/badge/runtime-static%20CRT%20%2B%20ATL-lightgrey)

</div>

---

## Simulateur

<div align="center">
<img src="../images/screenshot.jpg" alt="À gauche : le Windows 11 de l'hôte. À droite : la même version de Windows 11 dans Desktop Simulator, dans un cadre de tablette Windows 8 avec la barre d'outils à droite" width="1100">
</div>

### Fonctionnalités

| Fonctionnalité | Description |
|---|---|
| **Cadre de l'appareil** | Aspect de tablette Windows 8, sans bordure, aux coins arrondis. Le bouton Windows physique, placé sur le cadre, envoie la touche Windows ; faire glisser n'importe où sur le cadre déplace la fenêtre |
| **Toucher à un doigt** | La souris devient une véritable entrée tactile, transmise par MS-RDPEI. Les pages web reçoivent des Pointer Events avec `pointerType: "touch"` |
| **Gestes à deux doigts** | Pincement pour zoomer et rotation, visés avec deux points à l'écran et pilotés à la molette. Nécessite l'agent de contrôle IA ; l'application propose de l'installer |
| **Balayage depuis le bord** | Avec le toucher à un doigt activé, faites glisser depuis le cadre vers l'écran. Tant qu'un mode tactile est actif, le cadre ne déplace pas la fenêtre |
| **Rotation** | 90° dans le sens horaire ou antihoraire. La fenêtre change de forme sur place ; le bouton Windows et la caméra frontale passent sur le bord correspondant |
| **Résolution** | Les mêmes neuf préréglages que le simulateur d'origine, avec simulation conjointe de la taille physique et du facteur d'échelle |
| **Capture d'écran** | Enregistre un PNG sur le bureau |
| **Toujours au premier plan** | Le cadre et la barre d'outils restent ensemble au premier plan |
| **Barre d'outils détachée** | Une petite fenêtre ancrée à côté du cadre. Un clic dessus ne prend pas le focus, la saisie au clavier vers la session n'est donc pas interrompue |

### Fonctionnement

```mermaid
flowchart LR
    subgraph Host["Hôte (DesktopSimulator.exe)"]
        Skin["Cadre de l'appareil<br/>MainWindow"]
        Tool["Barre d'outils<br/>ToolbarWindow"]
        Touch["TouchController<br/>souris → injection tactile"]
        Rdp["RdpHost<br/>MsRdpClient10 ActiveX"]
        Skin --- Tool
        Skin --> Rdp
        Touch --> Rdp
    end
    Rdp -- "ConnectToChildSession<br/>localhost, CredSSP" --> Child["Child Session<br/>un bureau Windows complet"]
    Touch -. "InjectTouchInput<br/>MS-RDPEI" .-> Child
```

- L'image provient d'une **Child Session** : une session locale imbriquée, intégrée à Windows, qui partage l'installation de Windows, le profil utilisateur et le système de fichiers de l'hôte.
- Le toucher est injecté dans la fenêtre de l'application avec `InjectTouchInput` ; le contrôle RDP le transmet par MS-RDPEI. Le toucher lui-même n'a besoin d'aucun agent dans la session.
- La résolution, la taille physique, l'orientation et l'échelle sont appliquées à chaud par `UpdateSessionDisplaySettings`, sans reconnexion.

### Utilisation

Au lancement, l'application se connecte automatiquement et ne demande normalement rien. Ce n'est que lorsque Windows ne peut pas ouvrir lui-même la Child Session (par exemple, si les Child Sessions ont été activées après votre connexion à Windows) qu'il affiche sa propre fenêtre Sécurité Windows : saisissez-y le mot de passe du compte courant. Se déconnecter de Windows puis se reconnecter après l'activation des Child Sessions devrait supprimer cette demande. DesktopSimulator ne demande, ne lit et ne stocke jamais de mot de passe.

| Bouton | Action |
|---|---|
| <img src="../images/icons/close.png" width="24" alt="close"> <img src="../images/icons/minimize.png" width="24" alt="minimize"> | Fermer, réduire |
| <img src="../images/icons/topmost.png" width="24" alt="topmost"> | Toujours au premier plan |
| <img src="../images/icons/touch.png" width="24" alt="touch"> | Toucher à un doigt activé/désactivé |
| <img src="../images/icons/pinch-zoom.png" width="24" alt="pinch-zoom"> | Pincer pour zoomer activé/désactivé |
| <img src="../images/icons/rotate-gesture.png" width="24" alt="rotate-gesture"> | Rotation à deux doigts activée/désactivée |
| <img src="../images/icons/rotate-clockwise.png" width="24" alt="rotate-clockwise"> <img src="../images/icons/rotate-counterclockwise.png" width="24" alt="rotate-counterclockwise"> | Rotation horaire, antihoraire |
| <img src="../images/icons/resolution.png" width="24" alt="resolution"> | Choisir la résolution |
| <img src="../images/icons/zoom.png" width="24" alt="zoom"> | Zoom de la fenêtre : ajuster à l’écran, 100 %, 75 %, 50 % |
| <img src="../images/icons/screenshot.png" width="24" alt="screenshot"> | Capture d'écran vers le bureau |
| <img src="../images/icons/ai-agent.png" width="24" alt="ai-agent"> | Paramètres du contrôle par IA |
| <img src="../images/icons/pause-ai.png" width="24" alt="pause-ai"> | Suspendre ou reprendre le contrôle par IA |

- La touche Windows et `Alt+Tab` vont directement dans la session lorsque la fenêtre RDP a le focus.
- **Langue** : suit l'ordre des langues d'affichage de Windows et prend la première prise en charge, sinon l'anglais. `--lang=<balise>` l'impose : `en`, `zh-TW`, `zh-CN`, `ja`, `ko`, `es`, `fr`, `de`, `pt-BR`, `ru`.
- **Ctrl+Alt+T** désactive de force le mode tactile. Tant que le contrôle RDP a le focus, les frappes vont dans la session ; ce raccourci de secours est donc intercepté par le simulateur lui-même.
- **Ctrl+Alt+P** suspend ou reprend le contrôle par IA depuis n'importe où, même fenêtre réduite.
- Fermer la fenêtre ne fait que déconnecter. La Child Session n'est pas fermée, et ses programmes et son état subsistent jusqu'à la connexion suivante.
- Fermer la session depuis l'intérieur ferme le simulateur.

## Contrôle par IA

Un outil d’IA travaille dans la Child Session, un bureau distinct du même compte : les fichiers sont partagés, les fenêtres ouvertes et la saisie ne le sont pas. Il y fait des captures, des clics et saisit du texte, sans toucher à votre souris, votre clavier ni vos fenêtres.

**Ce n'est pas un bac à sable.** La Child Session est le même compte Windows : fichiers, profil et réseau sont partagés, seuls le bureau, les fenêtres et la saisie sont séparés. L'agent écoute sur `127.0.0.1` avec un jeton aléatoire que seul votre compte peut lire, mais tout programme exécuté avec votre compte peut l'utiliser. Traitez-la comme n'importe quelle session ouverte. [Détails de sécurité et d'installation](../security.md) (en anglais).

- **Isolé** : les actions passent par un agent dans la Child Session, pas par la saisie de l’hôte ; vous pouvez continuer à travailler pendant que l’IA agit.
- **Visible** : pendant qu’une IA opère, une lueur entoure l’écran avec un badge portant le nom du client ; elle s’estompe environ 2,5 secondes après la fin. Désactivable dans les paramètres.
- **Arrêtable** : le bouton pause (ou Ctrl+Alt+P) fait refuser tout appel par l'agent et fige les programmes lancés par l'IA. Les paramètres permettent de fermer ces programmes ou d'arrêter l'agent. [Détails](../security.md) (en anglais).
- **Tout client MCP** : `sessionctl mcp` est un serveur MCP, avec un skill commun pour Claude, Codex et Gemini : [configuration](../ai-setup.md).

### Configurer avec un outil d’IA

À coller dans Claude Code, Codex CLI ou Gemini CLI. Elle télécharge et installe DesktopSimulator elle-même, en vérifiant le téléchargement avec le SHA-256 de la version. Normalement rien n'est requis de votre part ; seulement si Windows demande votre mot de passe (voir Utilisation), elle s'arrête et vous le demande. Étapes manuelles : [configuration](../ai-setup.md).

**Ce que fait le prompt :** télécharge le zip de la version depuis GitHub et vérifie son SHA-256 avec la somme de contrôle publiée avec la version ; copie `DesktopSimulator.exe`, `sessionctl.exe` et `SessionAgent.exe` dans `%LOCALAPPDATA%\DesktopSimulator\bin` ; enregistre une tâche d'ouverture de session par utilisateur qui ne démarre l'agent que dans une Child Session ; enregistre dans votre outil d'IA un serveur MCP nommé `desktop-simulator`. Pour le retirer : bouton Supprimer dans les paramètres de DesktopSimulator, suppression de ce dossier, puis `mcp remove desktop-simulator` de votre outil.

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

## Prérequis

- Windows 8.1 ou ultérieur, édition Famille comprise ; développé sous Windows 11 et également testé sous Windows 8.1 et 10. Sur l'édition Famille, la page de paramètres Bureau à distance indique que la fonction n'est pas prise en charge, mais les Child Sessions fonctionnent quand même
- Connexions Bureau à distance non désactivées (la valeur de registre `fDenyTSConnections` vaut 0, valeur par défaut). Des outils tels que RDP Wrapper ne sont pas nécessaires
- **Child Sessions** activées. L'application vérifie les deux premiers points au démarrage et indique dans la fenêtre ce qui manque
- Une session ouverte avec un mot de passe de compte. Le fonctionnement de la connexion par code PIN reste à vérifier ; voir « 原版的限制與本專案的改進 » (Limites de l'original et améliorations apportées ici) dans la [Spécification des fonctionnalités](../features.md) (en chinois traditionnel)

<details>
<summary>Vérifier et activer les Child Sessions</summary>

Microsoft ne documente que la voie par API, sans commutateur dans les paramètres : [`WTSEnableChildSessions`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsenablechildsessions) l'active, [`WTSIsChildSessionsEnabled`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsischildsessionsenabled) la vérifie.

Vérification (privilèges standard) :

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSIsChildSessionsEnabled(out bool enabled);'
$enabled = $false
[void][Wts.Api]::WTSIsChildSessionsEnabled([ref]$enabled)
$enabled
```

Activation, puis déconnexion et reconnexion. La documentation exige des droits d'administrateur ; lors des tests, l'opération a aussi réussi depuis un compte non élevé sur Windows 11 Famille (build 26300) :

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSEnableChildSessions(bool enable);'
[Wts.Api]::WTSEnableChildSessions($true)
```

</details>

## Compilation

Nécessite Visual Studio avec la charge de travail « Développement Desktop en C++ » et ATL.

```powershell
msbuild DesktopSimulator.sln /p:Configuration=Release /p:Platform=x64
```

Le résultat est `bin\x64\Release\DesktopSimulator.exe`. Le CRT et ATL sont liés statiquement : aucun runtime à installer.

## Limites connues

- **Pas de gestes à deux doigts** (pincement, rotation). L'injecteur et la fenêtre d'entrée RDP reçoivent bien deux contacts, mais le côté distant n'en reçoit qu'un ; la cause se trouve dans `mstscax`. L'enquête et les pistes possibles figurent dans la [Spécification des fonctionnalités](../features.md), section « 雙指（捏合、旋轉）：擱置 » (Deux doigts (pincement, rotation) : mis de côté) (en chinois traditionnel).
- **Les captures d'écran reprennent les pixels affichés.** Lorsque la fenêtre est réduite, l'image est agrandie à la résolution de la session ; le détail perdu à la réduction ne revient pas.
- La disposition du clavier de la session n'est pas synchronisée avec le paramètre local.
- La simulation du réseau et de la localisation n'est pas implémentée.

## Documentation

[docs/features.md](../features.md) (en chinois traditionnel) couvre la comparaison avec les fonctionnalités de l'original, les constats issus de la rétro-ingénierie et des tests (chacun marqué comme documenté, testé ou déduit), les compromis de l'injection tactile et la feuille de route.

## Licence

[MIT](../../LICENSE) © 2026 Zentring LTD.

Ce projet n'est pas affilié à Microsoft. Windows et Visual Studio sont des marques de Microsoft Corporation.

Le fond d'écran de la capture est un fan art de Blue Archive. Les droits appartiennent au créateur d'origine et aux ayants droit, et sont en dehors de la licence MIT de ce projet.
