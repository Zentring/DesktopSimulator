#pragma once

#include <cstddef>

// 代理程式與 sessionctl 之間的約定：路徑、設定檔位置、認證標頭。兩邊都包含這個檔，才不會各寫一份而不一致
namespace agent_protocol {

inline constexpr unsigned short kDefaultPort = 47980;

// 登入時啟動代理程式的排程工作名稱，也是安裝與移除時認的名字
inline constexpr wchar_t kLogonTaskName[] = L"DesktopSimulatorSessionAgent";
inline constexpr wchar_t kAgentExecutableName[] = L"SessionAgent.exe";
// 安裝時模擬器把自己也複製到工具資料夾，sessionctl 要叫起模擬器時就開旁邊的這一份，與使用者另外放在哪的那份無關
inline constexpr wchar_t kSimulatorExecutableName[] = L"DesktopSimulator.exe";

// 代理程式啟動時把連線資訊（埠號、token、所在工作階段）寫在這裡，sessionctl 從這裡讀。
// 位在使用者設定檔底下，所以只有同一個使用者讀得到，主控台與 Child Session 看到的是同一份
inline constexpr wchar_t kConfigFolderName[] = L"DesktopSimulator";
inline constexpr wchar_t kConfigFileName[] = L"agent.json";
inline constexpr char kConfigPortKey[] = "port";
inline constexpr char kConfigTokenKey[] = "token";
inline constexpr char kConfigSessionKey[] = "session";

inline constexpr char kHealthPath[] = "/health";
inline constexpr char kScreenshotPath[] = "/screenshot";
inline constexpr char kClickPath[] = "/click";
inline constexpr char kTypePath[] = "/type";
inline constexpr char kKeyPath[] = "/key";
inline constexpr char kLogoutPath[] = "/logout";
inline constexpr char kLaunchPath[] = "/launch";
inline constexpr char kMousePath[] = "/mouse";
inline constexpr char kDragPath[] = "/drag";
inline constexpr char kScrollPath[] = "/scroll";
inline constexpr char kTreePath[] = "/tree";
// 模擬器的雙指手勢：action=down|move|up，兩指座標 x、y、x2、y2。是使用者本人在操作，不是 AI 的工具
inline constexpr char kTouchPath[] = "/touch";
inline constexpr char kSecondPointXParameter[] = "x2";
inline constexpr char kSecondPointYParameter[] = "y2";
// 最近一次操作是誰、多久以前，以及代理程式所在的 Session；模擬器輪詢它來顯示「誰在操作」與代理程式是否在跑
inline constexpr char kActivityPath[] = "/activity";

// 呼叫端自報的用戶端名稱（例如 MCP 的 clientInfo.name）。沒有驗證，只當顯示提示，不能當安全依據
inline constexpr char kClientHeader[] = "X-Client";
inline constexpr std::size_t kClientNameMaxLength = 64;
inline constexpr char kActivityClientKey[] = "client";
inline constexpr char kActivityIdleKey[] = "idle_ms";
// 代理程式自己執行檔的內容指紋；模擬器拿它與內嵌的那份比，不同就是舊的代理程式。舊版沒有這個欄位
inline constexpr char kActivityBuildKey[] = "build";
// 使用者在模擬器按了「暫停 AI」：代理程式拒絕所有操作，直到使用者恢復。/activity 回報目前是否暫停
inline constexpr char kActivityPausedKey[] = "paused";

// 暫停與結束只給模擬器用，sessionctl 與 MCP 不提供：這些是使用者踩煞車的手段，不是 AI 的工具
inline constexpr char kPausePath[] = "/pause";
inline constexpr char kPauseOnParameter[] = "on";
// 立刻結束代理程式。下一次 Child Session 登入時，排程工作才會再把它帶起來
inline constexpr char kStopPath[] = "/stop";
// 結束所有 AI 啟動的程式，同樣只給模擬器用
inline constexpr char kEndAllProgramsPath[] = "/jobs/end";

inline constexpr char kTreeRootParameter[] = "root";
inline constexpr char kTreeRootForeground[] = "foreground";
inline constexpr char kTreeRootDesktop[] = "desktop";
inline constexpr char kTreeDepthParameter[] = "depth";

inline constexpr char kKeyActionParameter[] = "action";
inline constexpr char kKeyHoldParameter[] = "hold_ms";
inline constexpr char kKeyActionPress[] = "press";
inline constexpr char kKeyActionDown[] = "down";
inline constexpr char kKeyActionUp[] = "up";

inline constexpr char kLogoutForceParameter[] = "force";

// AI 啟動的程式（工作）：列出狀態、結束其中一個
inline constexpr char kJobsPath[] = "/jobs";
inline constexpr char kEndJobPath[] = "/job/end";
inline constexpr char kJobIdParameter[] = "id";

inline constexpr char kLaunchFileParameter[] = "file";
inline constexpr char kLaunchArgumentsParameter[] = "args";
inline constexpr char kLaunchDirectoryParameter[] = "dir";

// 滑鼠類路由共用的參數：點、按鍵、次數、滾輪量
inline constexpr char kPointXParameter[] = "x";
inline constexpr char kPointYParameter[] = "y";
inline constexpr char kDragToXParameter[] = "to_x";
inline constexpr char kDragToYParameter[] = "to_y";
inline constexpr char kButtonParameter[] = "button";
inline constexpr char kButtonLeft[] = "left";
inline constexpr char kButtonRight[] = "right";
inline constexpr char kButtonMiddle[] = "middle";
inline constexpr char kClickCountParameter[] = "count";
inline constexpr char kScrollHorizontalParameter[] = "dx";
inline constexpr char kScrollVerticalParameter[] = "dy";

inline constexpr char kMouseActionParameter[] = "action";
inline constexpr char kMouseActionMove[] = "move";
inline constexpr char kMouseActionDown[] = "down";
inline constexpr char kMouseActionUp[] = "up";

inline constexpr char kAuthorizationHeader[] = "Authorization";
inline constexpr char kBearerPrefix[] = "Bearer ";

inline constexpr char kPngContentType[] = "image/png";
inline constexpr char kJsonContentType[] = "application/json";
inline constexpr char kTextContentType[] = "text/plain; charset=utf-8";

}  // namespace agent_protocol
