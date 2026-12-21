#include "Translations.h"

#include <initializer_list>

namespace simulator {
namespace {

struct TextEntry {
    TextId id;
    const wchar_t* text;
};

// 每個 TextId 必須在每種語言恰好出現一次：漏寫或重複會讓編譯失敗，而不是到了畫面上才發現
consteval TextTable MakeTextTable(std::initializer_list<TextEntry> entries) {
    TextTable table{};
    for (const TextEntry& entry : entries) {
        const std::size_t index = static_cast<std::size_t>(entry.id);
        if (table[index] != nullptr) {
            throw "duplicate TextId in translation table";
        }
        table[index] = entry.text;
    }
    for (const wchar_t* text : table) {
        if (text == nullptr) {
            throw "missing TextId in translation table";
        }
    }
    return table;
}

constexpr TextTable kEnglish = MakeTextTable({
    {TextId::StatusConnecting, L"Connecting"},
    {TextId::DisplayPresetFormat, L"{:g} in, {} × {} ({}, {}%)"},
    {TextId::TooltipClose, L"Close"},
    {TextId::TooltipMinimize, L"Minimize"},
    {TextId::TooltipTopmost, L"Always on top"},
    {TextId::TooltipTouch, L"Single-finger touch"},
    {TextId::TooltipRotateClockwise, L"Rotate clockwise"},
    {TextId::TooltipRotateCounterClockwise, L"Rotate counter-clockwise"},
    {TextId::TooltipResolution, L"Resolution"},
    {TextId::TooltipScreenshot, L"Screenshot"},
    {TextId::ScreenshotFileNamePrefix, L"Screenshot"},
    {TextId::ScreenshotFailedFormat, L"Cannot save screenshot ({})"},
    {TextId::StatusDisconnectedFormat, L"Disconnected (code {})"},
    {TextId::StatusFatalErrorFormat, L"Connection failed (code {})"},
    {TextId::StatusLogonErrorFormat, L"Sign-in failed (code {})"},
    {TextId::StatusDetailSeparator, L": "},
    {TextId::StatusConnectFailedFormat, L"Cannot connect ({}, {})"},
    {TextId::StatusInitFailedFormat, L"Initialization failed ({})"},
    {TextId::ResolutionChangeFailedFormat, L"Cannot change resolution ({}). The previous setting is kept."},
    {TextId::StatusRemoteDesktopDisabled,
     L"Remote Desktop is disabled. Enable it in Settings > System > Remote Desktop."},
    {TextId::StatusChildSessionsDisabled,
     L"Child Sessions are not enabled. Enable them as administrator, then sign in again."},
    {TextId::StatusPrerequisiteCheckFailed, L"Cannot check prerequisites"},
    {TextId::StartupFailureFormat, L"Cannot start ({})"},
});

constexpr TextTable kTraditionalChinese = MakeTextTable({
    {TextId::StatusConnecting, L"連線中"},
    {TextId::DisplayPresetFormat, L"{:g} 吋，{} × {}（{}，{}%）"},
    {TextId::TooltipClose, L"關閉"},
    {TextId::TooltipMinimize, L"最小化"},
    {TextId::TooltipTopmost, L"置頂"},
    {TextId::TooltipTouch, L"單指觸控"},
    {TextId::TooltipRotateClockwise, L"順時針旋轉"},
    {TextId::TooltipRotateCounterClockwise, L"逆時針旋轉"},
    {TextId::TooltipResolution, L"解析度"},
    {TextId::TooltipScreenshot, L"截圖"},
    {TextId::ScreenshotFileNamePrefix, L"截圖"},
    {TextId::ScreenshotFailedFormat, L"無法儲存截圖（{}）"},
    {TextId::StatusDisconnectedFormat, L"已中斷（代碼 {}）"},
    {TextId::StatusFatalErrorFormat, L"連線失敗（代碼 {}）"},
    {TextId::StatusLogonErrorFormat, L"登入失敗（代碼 {}）"},
    {TextId::StatusDetailSeparator, L"："},
    {TextId::StatusConnectFailedFormat, L"無法連線（{}，{}）"},
    {TextId::StatusInitFailedFormat, L"初始化失敗（{}）"},
    {TextId::ResolutionChangeFailedFormat, L"無法變更解析度（{}），已維持原設定。"},
    {TextId::StatusRemoteDesktopDisabled, L"遠端桌面未啟用。請到「設定 > 系統 > 遠端桌面」開啟。"},
    {TextId::StatusChildSessionsDisabled, L"Child Session 未啟用。請以系統管理員啟用後重新登入。"},
    {TextId::StatusPrerequisiteCheckFailed, L"無法檢查前置條件"},
    {TextId::StartupFailureFormat, L"無法啟動（{}）"},
});

constexpr TextTable kSimplifiedChinese = MakeTextTable({
    {TextId::StatusConnecting, L"连接中"},
    {TextId::DisplayPresetFormat, L"{:g} 英寸，{} × {}（{}，{}%）"},
    {TextId::TooltipClose, L"关闭"},
    {TextId::TooltipMinimize, L"最小化"},
    {TextId::TooltipTopmost, L"置顶"},
    {TextId::TooltipTouch, L"单指触控"},
    {TextId::TooltipRotateClockwise, L"顺时针旋转"},
    {TextId::TooltipRotateCounterClockwise, L"逆时针旋转"},
    {TextId::TooltipResolution, L"分辨率"},
    {TextId::TooltipScreenshot, L"截图"},
    {TextId::ScreenshotFileNamePrefix, L"截图"},
    {TextId::ScreenshotFailedFormat, L"无法保存截图（{}）"},
    {TextId::StatusDisconnectedFormat, L"已断开（代码 {}）"},
    {TextId::StatusFatalErrorFormat, L"连接失败（代码 {}）"},
    {TextId::StatusLogonErrorFormat, L"登录失败（代码 {}）"},
    {TextId::StatusDetailSeparator, L"："},
    {TextId::StatusConnectFailedFormat, L"无法连接（{}，{}）"},
    {TextId::StatusInitFailedFormat, L"初始化失败（{}）"},
    {TextId::ResolutionChangeFailedFormat, L"无法更改分辨率（{}），已保持原设置。"},
    {TextId::StatusRemoteDesktopDisabled, L"远程桌面未启用。请到“设置 > 系统 > 远程桌面”开启。"},
    {TextId::StatusChildSessionsDisabled, L"Child Session 未启用。请以管理员身份启用后重新登录。"},
    {TextId::StatusPrerequisiteCheckFailed, L"无法检查前置条件"},
    {TextId::StartupFailureFormat, L"无法启动（{}）"},
});

constexpr TextTable kJapanese = MakeTextTable({
    {TextId::StatusConnecting, L"接続中"},
    {TextId::DisplayPresetFormat, L"{:g} インチ、{} × {}（{}、{}%）"},
    {TextId::TooltipClose, L"閉じる"},
    {TextId::TooltipMinimize, L"最小化"},
    {TextId::TooltipTopmost, L"最前面に表示"},
    {TextId::TooltipTouch, L"1 本指タッチ"},
    {TextId::TooltipRotateClockwise, L"時計回りに回転"},
    {TextId::TooltipRotateCounterClockwise, L"反時計回りに回転"},
    {TextId::TooltipResolution, L"解像度"},
    {TextId::TooltipScreenshot, L"スクリーンショット"},
    {TextId::ScreenshotFileNamePrefix, L"スクリーンショット"},
    {TextId::ScreenshotFailedFormat, L"スクリーンショットを保存できません（{}）"},
    {TextId::StatusDisconnectedFormat, L"切断済み（コード {}）"},
    {TextId::StatusFatalErrorFormat, L"接続失敗（コード {}）"},
    {TextId::StatusLogonErrorFormat, L"サインイン失敗（コード {}）"},
    {TextId::StatusDetailSeparator, L"："},
    {TextId::StatusConnectFailedFormat, L"接続できません（{}、{}）"},
    {TextId::StatusInitFailedFormat, L"初期化失敗（{}）"},
    {TextId::ResolutionChangeFailedFormat, L"解像度を変更できません（{}）。以前の設定を維持しました。"},
    {TextId::StatusRemoteDesktopDisabled,
     L"リモート デスクトップが無効です。「設定 > システム > リモート デスクトップ」で有効にしてください。"},
    {TextId::StatusChildSessionsDisabled,
     L"Child Session が無効です。管理者として有効にし、サインインし直してください。"},
    {TextId::StatusPrerequisiteCheckFailed, L"前提条件を確認できません"},
    {TextId::StartupFailureFormat, L"起動できません（{}）"},
});

constexpr TextTable kKorean = MakeTextTable({
    {TextId::StatusConnecting, L"연결 중"},
    {TextId::DisplayPresetFormat, L"{:g}인치, {} × {} ({}, {}%)"},
    {TextId::TooltipClose, L"닫기"},
    {TextId::TooltipMinimize, L"최소화"},
    {TextId::TooltipTopmost, L"항상 위"},
    {TextId::TooltipTouch, L"한 손가락 터치"},
    {TextId::TooltipRotateClockwise, L"시계 방향 회전"},
    {TextId::TooltipRotateCounterClockwise, L"시계 반대 방향 회전"},
    {TextId::TooltipResolution, L"해상도"},
    {TextId::TooltipScreenshot, L"스크린샷"},
    {TextId::ScreenshotFileNamePrefix, L"스크린샷"},
    {TextId::ScreenshotFailedFormat, L"스크린샷을 저장할 수 없습니다 ({})"},
    {TextId::StatusDisconnectedFormat, L"연결 끊김 (코드 {})"},
    {TextId::StatusFatalErrorFormat, L"연결 실패 (코드 {})"},
    {TextId::StatusLogonErrorFormat, L"로그인 실패 (코드 {})"},
    {TextId::StatusDetailSeparator, L": "},
    {TextId::StatusConnectFailedFormat, L"연결할 수 없음 ({}, {})"},
    {TextId::StatusInitFailedFormat, L"초기화 실패 ({})"},
    {TextId::ResolutionChangeFailedFormat, L"해상도를 변경할 수 없습니다 ({}). 이전 설정을 유지했습니다."},
    {TextId::StatusRemoteDesktopDisabled,
     L"원격 데스크톱을 사용할 수 없습니다. \"설정 > 시스템 > 원격 데스크톱\"에서 켜세요."},
    {TextId::StatusChildSessionsDisabled,
     L"Child Session을 사용할 수 없습니다. 관리자 권한으로 사용 설정한 뒤 다시 로그인하세요."},
    {TextId::StatusPrerequisiteCheckFailed, L"필수 조건을 확인할 수 없음"},
    {TextId::StartupFailureFormat, L"시작할 수 없음 ({})"},
});

constexpr TextTable kSpanish = MakeTextTable({
    {TextId::StatusConnecting, L"Conectando"},
    {TextId::DisplayPresetFormat, L"{:g} pulg., {} × {} ({}, {}%)"},
    {TextId::TooltipClose, L"Cerrar"},
    {TextId::TooltipMinimize, L"Minimizar"},
    {TextId::TooltipTopmost, L"Siempre visible"},
    {TextId::TooltipTouch, L"Toque con un dedo"},
    {TextId::TooltipRotateClockwise, L"Girar en sentido horario"},
    {TextId::TooltipRotateCounterClockwise, L"Girar en sentido antihorario"},
    {TextId::TooltipResolution, L"Resolución"},
    {TextId::TooltipScreenshot, L"Captura de pantalla"},
    {TextId::ScreenshotFileNamePrefix, L"Captura de pantalla"},
    {TextId::ScreenshotFailedFormat, L"No se puede guardar la captura de pantalla ({})"},
    {TextId::StatusDisconnectedFormat, L"Desconectado (código {})"},
    {TextId::StatusFatalErrorFormat, L"Error de conexión (código {})"},
    {TextId::StatusLogonErrorFormat, L"Error de inicio de sesión (código {})"},
    {TextId::StatusDetailSeparator, L": "},
    {TextId::StatusConnectFailedFormat, L"No se puede conectar ({}, {})"},
    {TextId::StatusInitFailedFormat, L"Error de inicialización ({})"},
    {TextId::ResolutionChangeFailedFormat,
     L"No se puede cambiar la resolución ({}). Se mantiene la configuración anterior."},
    {TextId::StatusRemoteDesktopDisabled,
     L"Escritorio remoto no está habilitado. Habilítelo en Configuración > Sistema > Escritorio remoto."},
    {TextId::StatusChildSessionsDisabled,
     L"Child Session no está habilitado. Habilítelo como administrador y vuelva a iniciar sesión."},
    {TextId::StatusPrerequisiteCheckFailed, L"No se pueden comprobar los requisitos previos"},
    {TextId::StartupFailureFormat, L"No se puede iniciar ({})"},
});

constexpr TextTable kFrench = MakeTextTable({
    {TextId::StatusConnecting, L"Connexion en cours"},
    {TextId::DisplayPresetFormat, L"{:g} po, {} × {} ({}, {}%)"},
    {TextId::TooltipClose, L"Fermer"},
    {TextId::TooltipMinimize, L"Réduire"},
    {TextId::TooltipTopmost, L"Toujours au premier plan"},
    {TextId::TooltipTouch, L"Toucher à un doigt"},
    {TextId::TooltipRotateClockwise, L"Rotation horaire"},
    {TextId::TooltipRotateCounterClockwise, L"Rotation antihoraire"},
    {TextId::TooltipResolution, L"Résolution"},
    {TextId::TooltipScreenshot, L"Capture d'écran"},
    {TextId::ScreenshotFileNamePrefix, L"Capture d'écran"},
    {TextId::ScreenshotFailedFormat, L"Impossible d'enregistrer la capture d'écran ({})"},
    {TextId::StatusDisconnectedFormat, L"Déconnecté (code {})"},
    {TextId::StatusFatalErrorFormat, L"Échec de la connexion (code {})"},
    {TextId::StatusLogonErrorFormat, L"Échec de l'ouverture de session (code {})"},
    {TextId::StatusDetailSeparator, L" : "},
    {TextId::StatusConnectFailedFormat, L"Connexion impossible ({}, {})"},
    {TextId::StatusInitFailedFormat, L"Échec de l'initialisation ({})"},
    {TextId::ResolutionChangeFailedFormat,
     L"Impossible de modifier la résolution ({}). Le paramètre précédent est conservé."},
    {TextId::StatusRemoteDesktopDisabled,
     L"Le Bureau à distance est désactivé. Activez-le dans Paramètres > Système > Bureau à distance."},
    {TextId::StatusChildSessionsDisabled,
     L"Les Child Sessions ne sont pas activées. Activez-les en tant qu'administrateur, puis reconnectez-vous."},
    {TextId::StatusPrerequisiteCheckFailed, L"Impossible de vérifier les prérequis"},
    {TextId::StartupFailureFormat, L"Démarrage impossible ({})"},
});

constexpr TextTable kGerman = MakeTextTable({
    {TextId::StatusConnecting, L"Verbindung wird hergestellt"},
    {TextId::DisplayPresetFormat, L"{:g} Zoll, {} × {} ({}, {}%)"},
    {TextId::TooltipClose, L"Schließen"},
    {TextId::TooltipMinimize, L"Minimieren"},
    {TextId::TooltipTopmost, L"Immer im Vordergrund"},
    {TextId::TooltipTouch, L"Ein-Finger-Touch"},
    {TextId::TooltipRotateClockwise, L"Im Uhrzeigersinn drehen"},
    {TextId::TooltipRotateCounterClockwise, L"Gegen den Uhrzeigersinn drehen"},
    {TextId::TooltipResolution, L"Auflösung"},
    {TextId::TooltipScreenshot, L"Screenshot"},
    {TextId::ScreenshotFileNamePrefix, L"Screenshot"},
    {TextId::ScreenshotFailedFormat, L"Der Screenshot kann nicht gespeichert werden ({})"},
    {TextId::StatusDisconnectedFormat, L"Getrennt (Code {})"},
    {TextId::StatusFatalErrorFormat, L"Verbindung fehlgeschlagen (Code {})"},
    {TextId::StatusLogonErrorFormat, L"Anmeldung fehlgeschlagen (Code {})"},
    {TextId::StatusDetailSeparator, L": "},
    {TextId::StatusConnectFailedFormat, L"Verbindung nicht möglich ({}, {})"},
    {TextId::StatusInitFailedFormat, L"Initialisierung fehlgeschlagen ({})"},
    {TextId::ResolutionChangeFailedFormat,
     L"Die Auflösung kann nicht geändert werden ({}). Die bisherige Einstellung bleibt erhalten."},
    {TextId::StatusRemoteDesktopDisabled,
     L"Remotedesktop ist deaktiviert. Aktivieren Sie es unter Einstellungen > System > Remotedesktop."},
    {TextId::StatusChildSessionsDisabled,
     L"Child Sessions sind nicht aktiviert. Aktivieren Sie sie als Administrator und melden Sie sich erneut an."},
    {TextId::StatusPrerequisiteCheckFailed, L"Voraussetzungen können nicht geprüft werden"},
    {TextId::StartupFailureFormat, L"Start nicht möglich ({})"},
});

constexpr TextTable kBrazilianPortuguese = MakeTextTable({
    {TextId::StatusConnecting, L"Conectando"},
    {TextId::DisplayPresetFormat, L"{:g} pol., {} × {} ({}, {}%)"},
    {TextId::TooltipClose, L"Fechar"},
    {TextId::TooltipMinimize, L"Minimizar"},
    {TextId::TooltipTopmost, L"Sempre visível"},
    {TextId::TooltipTouch, L"Toque com um dedo"},
    {TextId::TooltipRotateClockwise, L"Girar no sentido horário"},
    {TextId::TooltipRotateCounterClockwise, L"Girar no sentido anti-horário"},
    {TextId::TooltipResolution, L"Resolução"},
    {TextId::TooltipScreenshot, L"Captura de tela"},
    {TextId::ScreenshotFileNamePrefix, L"Captura de tela"},
    {TextId::ScreenshotFailedFormat, L"Não foi possível salvar a captura de tela ({})"},
    {TextId::StatusDisconnectedFormat, L"Desconectado (código {})"},
    {TextId::StatusFatalErrorFormat, L"Falha na conexão (código {})"},
    {TextId::StatusLogonErrorFormat, L"Falha no login (código {})"},
    {TextId::StatusDetailSeparator, L": "},
    {TextId::StatusConnectFailedFormat, L"Não foi possível conectar ({}, {})"},
    {TextId::StatusInitFailedFormat, L"Falha na inicialização ({})"},
    {TextId::ResolutionChangeFailedFormat,
     L"Não foi possível alterar a resolução ({}). A configuração anterior foi mantida."},
    {TextId::StatusRemoteDesktopDisabled,
     L"A Área de Trabalho Remota está desativada. Ative em Configurações > Sistema > Área de Trabalho Remota."},
    {TextId::StatusChildSessionsDisabled,
     L"Child Sessions não estão ativadas. Ative como administrador e faça login novamente."},
    {TextId::StatusPrerequisiteCheckFailed, L"Não foi possível verificar os pré-requisitos"},
    {TextId::StartupFailureFormat, L"Não foi possível iniciar ({})"},
});

constexpr TextTable kRussian = MakeTextTable({
    {TextId::StatusConnecting, L"Подключение"},
    {TextId::DisplayPresetFormat, L"{:g} дюйм., {} × {} ({}, {}%)"},
    {TextId::TooltipClose, L"Закрыть"},
    {TextId::TooltipMinimize, L"Свернуть"},
    {TextId::TooltipTopmost, L"Поверх всех окон"},
    {TextId::TooltipTouch, L"Касание одним пальцем"},
    {TextId::TooltipRotateClockwise, L"Повернуть по часовой стрелке"},
    {TextId::TooltipRotateCounterClockwise, L"Повернуть против часовой стрелки"},
    {TextId::TooltipResolution, L"Разрешение"},
    {TextId::TooltipScreenshot, L"Снимок экрана"},
    {TextId::ScreenshotFileNamePrefix, L"Снимок экрана"},
    {TextId::ScreenshotFailedFormat, L"Не удаётся сохранить снимок экрана ({})"},
    {TextId::StatusDisconnectedFormat, L"Отключено (код {})"},
    {TextId::StatusFatalErrorFormat, L"Сбой подключения (код {})"},
    {TextId::StatusLogonErrorFormat, L"Сбой входа (код {})"},
    {TextId::StatusDetailSeparator, L": "},
    {TextId::StatusConnectFailedFormat, L"Не удаётся подключиться ({}, {})"},
    {TextId::StatusInitFailedFormat, L"Сбой инициализации ({})"},
    {TextId::ResolutionChangeFailedFormat, L"Не удаётся изменить разрешение ({}). Прежняя настройка сохранена."},
    {TextId::StatusRemoteDesktopDisabled,
     L"Удалённый рабочий стол отключён. Включите его в разделе «Параметры > Система > Удалённый рабочий стол»."},
    {TextId::StatusChildSessionsDisabled,
     L"Child Session не включены. Включите их от имени администратора и войдите снова."},
    {TextId::StatusPrerequisiteCheckFailed, L"Не удаётся проверить предварительные условия"},
    {TextId::StartupFailureFormat, L"Не удаётся запустить ({})"},
});

// 順序與 Language 列舉相同
constexpr std::array<const TextTable*, kLanguageCount> kTextTables = {
    &kEnglish, &kTraditionalChinese, &kSimplifiedChinese, &kJapanese, &kKorean,
    &kSpanish, &kFrench,             &kGerman,            &kBrazilianPortuguese, &kRussian,
};

}  // namespace

const TextTable& TextTableFor(Language language) {
    return *kTextTables[static_cast<std::size_t>(language)];
}

}  // namespace simulator
