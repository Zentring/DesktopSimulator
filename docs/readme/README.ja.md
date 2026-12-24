<div align="center">

[English](../../README.md) · [繁體中文](README.zh-TW.md) · [简体中文](README.zh-CN.md) · **日本語** · [한국어](README.ko.md) · [Español](README.es.md) · [Français](README.fr.md) · [Deutsch](README.de.md) · [Português (Brasil)](README.pt-BR.md) · [Русский](README.ru.md)

# Desktop Simulator

**Windows タブレットをシミュレート: タッチ、回転、解像度。Visual Studio は不要。**

<img src="../images/demo.gif" alt="ホスト上の Claude Code がシミュレーターを操作中。画面周囲のグローとバッジが AI の操作を示す" width="1100">

Visual Studio 2012/2013 に同梱されていた Windows Simulator を、Windows の Child Session（子セッション）上で再実装したものです。<br>
ネイティブ C++（Win32 + ATL）、単一の実行ファイル。.NET、Electron、WebView は使用しません。

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](../../LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%2011-0078D4)
![Language](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Runtime](https://img.shields.io/badge/runtime-static%20CRT%20%2B%20ATL-lightgrey)

</div>

---

## シミュレーター

<div align="center">
<img src="../images/screenshot.jpg" alt="左: ホストの Windows 11。右: Desktop Simulator 内の同じビルドの Windows 11。Windows 8 タブレットのフレームの右側にツールバーがある" width="1100">
</div>

### 機能

| 機能 | 説明 |
|---|---|
| **デバイスフレーム** | 枠なし、角丸の Windows 8 タブレット風デザイン。ベゼル上の物理 Windows ボタンは Windows キーを送信し、フレームのどこをドラッグしてもウィンドウを移動できる |
| **シングルフィンガータッチ** | マウス操作を実際のタッチ入力に変換し、MS-RDPEI で送信する。Web ページは `pointerType: "touch"` の Pointer Events を受け取る |
| **2 本指ジェスチャー** | ピンチズームと回転。画面の 2 つの点で位置を合わせ、マウスホイールで操作する。AI 操作エージェントが必要で、未インストールの場合はインストールを確認する |
| **エッジスワイプ** | シングルフィンガータッチがオンのとき、枠から画面内へドラッグする。タッチモード中は枠をドラッグしてもウィンドウは移動しない |
| **回転** | 時計回りまたは反時計回りに 90°。ウィンドウはその場で形状が変わり、Windows ボタンとフロントカメラは対応する辺に移動する |
| **解像度** | 元のシミュレーターと同じ 9 つのプリセット。物理サイズとスケール係数も併せてシミュレートする |
| **スクリーンショット** | PNG をデスクトップに保存する |
| **常に手前に表示** | フレームとツールバーをまとめて最前面に保持する |
| **分離型ツールバー** | フレームの横に配置される小さなウィンドウ。クリックしてもフォーカスを奪わないため、セッションへのキーボード入力は中断されない |

### 仕組み

```mermaid
flowchart LR
    subgraph Host["ホスト (DesktopSimulator.exe)"]
        Skin["デバイスフレーム<br/>MainWindow"]
        Tool["ツールバー<br/>ToolbarWindow"]
        Touch["TouchController<br/>マウス → タッチ注入"]
        Rdp["RdpHost<br/>MsRdpClient10 ActiveX"]
        Skin --- Tool
        Skin --> Rdp
        Touch --> Rdp
    end
    Rdp -- "ConnectToChildSession<br/>localhost, CredSSP" --> Child["Child Session<br/>完全な Windows デスクトップ"]
    Touch -. "InjectTouchInput<br/>MS-RDPEI" .-> Child
```

- 画面は **Child Session** から取得する。Child Session は Windows に組み込まれた入れ子のローカルセッションで、ホストの Windows インストール、ユーザープロファイル、ファイルシステムを共有する。
- タッチはアプリ自身のウィンドウに `InjectTouchInput` で注入され、RDP コントロールが MS-RDPEI で転送する。タッチ自体はセッション内のエージェントを必要としない。
- 解像度、物理サイズ、向き、スケールは `UpdateSessionDisplaySettings` により、再接続なしでリアルタイムに適用される。

### 使い方

起動すると自動的に接続し、通常は何も入力を求められません。Windows が Child Session に自力でサインインできない場合（たとえば Windows にサインインした後で Child Session を有効にした場合）に限り、Windows 自身のセキュリティ画面が表示されるので、そこで現在のアカウントのパスワードを入力してください。Child Session を有効にしたあとで Windows からサインアウトして再度サインインすると、この画面は出なくなるはずです。DesktopSimulator はパスワードを要求せず、読み取らず、保存しません。

| ボタン | 動作 |
|---|---|
| <img src="../images/icons/close.png" width="24" alt="close"> <img src="../images/icons/minimize.png" width="24" alt="minimize"> | 閉じる、最小化 |
| <img src="../images/icons/topmost.png" width="24" alt="topmost"> | 常に手前に表示 |
| <img src="../images/icons/touch.png" width="24" alt="touch"> | シングルフィンガータッチの オン/オフ |
| <img src="../images/icons/pinch-zoom.png" width="24" alt="pinch-zoom"> | ピンチでズームのオン/オフ |
| <img src="../images/icons/rotate-gesture.png" width="24" alt="rotate-gesture"> | 2 本指回転のオン/オフ |
| <img src="../images/icons/rotate-clockwise.png" width="24" alt="rotate-clockwise"> <img src="../images/icons/rotate-counterclockwise.png" width="24" alt="rotate-counterclockwise"> | 時計回り、反時計回りに回転 |
| <img src="../images/icons/resolution.png" width="24" alt="resolution"> | 解像度を選択 |
| <img src="../images/icons/zoom.png" width="24" alt="zoom"> | ウィンドウの拡大率：画面に合わせる、100%、75%、50% |
| <img src="../images/icons/screenshot.png" width="24" alt="screenshot"> | デスクトップにスクリーンショットを保存 |
| <img src="../images/icons/ai-agent.png" width="24" alt="ai-agent"> | AI 操作の設定 |
| <img src="../images/icons/pause-ai.png" width="24" alt="pause-ai"> | AI 操作の一時停止と再開 |

- RDP ウィンドウにフォーカスがある間、Windows キーと `Alt+Tab` はそのままセッションに送られる。
- **言語**は Windows の設定にある表示言語の優先順位に従い、対応している最初の言語を使います。どれも対応していない場合は英語です。`--lang=<タグ>` で上書きできます: `en`, `zh-TW`, `zh-CN`, `ja`, `ko`, `es`, `fr`, `de`, `pt-BR`, `ru`。
- **Ctrl+Alt+T** でタッチモードを強制的に無効にする。RDP コントロールにフォーカスがある間、キー入力はセッションに送られるため、このエスケープ用ホットキーはシミュレーター自身が横取りする。
- **Ctrl+Alt+P** でいつでも AI 操作を一時停止・再開できる。ウィンドウを最小化していても有効。
- ウィンドウを閉じると切断のみ行う。Child Session はサインアウトされず、プログラムと状態は次回の接続まで残る。
- セッション内でサインアウトすると、シミュレーターが閉じる。

## AI 操作

AI ツールは Child Session の中で作業します。同じアカウントの独立したデスクトップで、ファイルは共有されますが、開いているウィンドウと入力は共有されません。その中でスクリーンショット、クリック、入力を行い、手元のマウス、キーボード、ウィンドウには触れません。

**サンドボックスではありません。** Child Session は同じ Windows アカウントです。ファイル、プロファイル、ネットワークは共有され、デスクトップ、ウィンドウ、入力だけが分かれています。エージェントは `127.0.0.1` でランダムなトークンを使って待ち受け、トークンは自分のアカウントだけが読めますが、自分のアカウントで動くプログラムなら誰でも使えます。サインイン中の他のセッションと同じ扱いにしてください。[セキュリティとインストールの詳細](../security.md)（英語）。

- **分離**: 操作は Child Session 内のエージェント経由で送られ、ホストの入力は使いません。AI の作業中も自分の作業を続けられます。
- **見える**: AI の操作中は画面の周囲にグローと、クライアント名を示すバッジが表示され、操作が止まって約 2.5 秒後に消えます。設定で無効にできます。
- **いつでも止められる**: 一時停止ボタン（または Ctrl+Alt+P）で、エージェントはすべての呼び出しを拒否し、AI が起動したプログラムを凍結します。設定から、それらのプログラムの終了やエージェントの停止もできます。[詳細](../security.md)（英語）。
- **任意の MCP クライアント**: `sessionctl mcp` は MCP サーバーで、Claude、Codex、Gemini 共通のスキルも付属します: [設定方法](../ai-setup.md)

### AI ツールでセットアップ

Claude Code、Codex CLI、Gemini CLI に貼り付けます。AI が DesktopSimulator のダウンロードとインストールを自分で行い、ダウンロードをリリースの SHA-256 で検証します。通常は何も操作する必要がなく、Windows がパスワードを求めたときだけ（「使い方」参照）止まって依頼します。手動の手順：[セットアップ](../ai-setup.md)。

**プロンプトが行うこと：** GitHub からリリースの zip をダウンロードし、リリースに添付されたチェックサムで SHA-256 を検証します。`DesktopSimulator.exe`、`sessionctl.exe`、`SessionAgent.exe` を `%LOCALAPPDATA%\DesktopSimulator\bin` にコピーし、Child Session の中だけでエージェントを起動するユーザー単位のログオンタスクを登録し、AI ツールに `desktop-simulator` という名前の MCP サーバーを登録します。削除するには、DesktopSimulator の設定で「削除」を押し、そのフォルダを削除して、お使いのツールの `mcp remove desktop-simulator` を実行します。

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

## 要件

- Windows 8.1 以降（Home を含む）。開発は Windows 11 で行い、Windows 8.1、10 でもテスト済み。Home では「リモート デスクトップ」の設定ページに非対応と表示されるが、Child Session は動作する
- リモート デスクトップ接続が無効化されていないこと（レジストリ値 `fDenyTSConnections` が 0、既定値）。RDP Wrapper などのツールは不要
- **Child Sessions** が有効であること。アプリは起動時に最初の 2 項目を確認し、不足しているものをウィンドウ内に表示する
- アカウントのパスワードでサインインしたセッション。PIN サインインで動作するかは検証中。[機能仕様](../features.md)（繁体字中国語）の「原版的限制與本專案的改進」（元のシミュレーターの制限と本プロジェクトでの改善）を参照

<details>
<summary>Child Sessions の確認と有効化</summary>

Microsoft が公開しているのは API による方法のみで、設定画面のスイッチはありません。有効化は [`WTSEnableChildSessions`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsenablechildsessions)、確認は [`WTSIsChildSessionsEnabled`](https://learn.microsoft.com/windows/win32/api/wtsapi32/nf-wtsapi32-wtsischildsessionsenabled) です。

確認（標準権限）:

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSIsChildSessionsEnabled(out bool enabled);'
$enabled = $false
[void][Wts.Api]::WTSIsChildSessionsEnabled([ref]$enabled)
$enabled
```

有効化後、サインアウトして再度サインインします。ドキュメントでは管理者権限が必要とされていますが、テストでは Windows 11 Home（ビルド 26300）の非昇格アカウントからでも成功しました:

```powershell
Add-Type -Namespace Wts -Name Api -MemberDefinition '[DllImport("wtsapi32.dll", SetLastError=true)] public static extern bool WTSEnableChildSessions(bool enable);'
[Wts.Api]::WTSEnableChildSessions($true)
```

</details>

## ビルド

「C++ によるデスクトップ開発」ワークロードと ATL を含む Visual Studio が必要です。

```powershell
msbuild DesktopSimulator.sln /p:Configuration=Release /p:Platform=x64
```

出力は `bin\x64\Release\DesktopSimulator.exe` です。CRT と ATL は静的リンクされているため、ランタイムのインストールは不要です。

## 既知の制限

- **2 本指ジェスチャー（ピンチ、回転）は非対応。** インジェクターと RDP 入力ウィンドウはどちらも 2 点の接触を受け取るが、リモート側には 1 点しか届かない。原因は `mstscax` の内部にある。調査内容と今後の方向性は [機能仕様](../features.md) の「雙指（捏合、旋轉）：擱置」（2 本指（ピンチ、回転）: 保留）の節（繁体字中国語）にある。
- **スクリーンショットは表示されているピクセルを取得する。** ウィンドウが縮小表示されている場合、画像はセッション解像度に拡大し直されるため、縮小で失われたディテールは戻らない。
- セッションのキーボードレイアウトはローカルの設定と同期されない。
- ネットワークと位置情報のシミュレーションは未実装。

## ドキュメント

[docs/features.md](../features.md)（繁体字中国語）では、元のシミュレーターの機能との比較、リバースエンジニアリングとテストで得られた知見（それぞれ「ドキュメント記載」「テスト済み」「推定」を明記）、タッチ注入のトレードオフ、ロードマップを扱っています。

## ライセンス

[MIT](../../LICENSE) © 2026 Zentring LTD.

本プロジェクトは Microsoft とは無関係です。Windows および Visual Studio は Microsoft Corporation の商標です。

スクリーンショットの壁紙は『ブルーアーカイブ』のファンアートです。著作権は原作者および権利者に帰属し、本プロジェクトの MIT ライセンスの対象外です。
