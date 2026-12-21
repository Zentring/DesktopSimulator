#include "UiTree.h"

#include <objbase.h>
#include <oleauto.h>
#include <UIAutomationClient.h>
#include <wrl/client.h>

#include <array>
#include <format>
#include <string_view>

#include "AgentConstants.h"
#include "ErrorText.h"
#include "Utf8.h"

namespace agent {
namespace {

using Microsoft::WRL::ComPtr;
using simulator::Traced;

// UIA_ButtonControlTypeId (50000) 起依序排列
constexpr int kFirstControlTypeId = UIA_ButtonControlTypeId;
constexpr std::array<std::wstring_view, 41> kControlTypeNames = {
    L"Button",   L"Calendar", L"CheckBox", L"ComboBox",   L"Edit",     L"Hyperlink",   L"Image",       L"ListItem", L"List",
    L"Menu",     L"MenuBar",  L"MenuItem", L"ProgressBar", L"RadioButton", L"ScrollBar", L"Slider",    L"Spinner",  L"StatusBar",
    L"Tab",      L"TabItem",  L"Text",     L"ToolBar",    L"ToolTip",  L"Tree",        L"TreeItem",    L"Custom",   L"Group",
    L"Thumb",    L"DataGrid", L"DataItem", L"Document",   L"SplitButton", L"Window", L"Pane",        L"Header",      L"HeaderItem", L"Table",
    L"TitleBar", L"Separator", L"SemanticZoom", L"AppBar"};

constexpr int kIndentWidth = 2;
constexpr wchar_t kEllipsis = L'\u2026';

struct ElementInfo {
    std::wstring type;
    std::wstring name;
    std::wstring automationId;
    std::wstring className;
    std::wstring value;
    RECT bounds{};
    bool enabled = true;
    bool offscreen = false;
    bool focused = false;
};

std::wstring TakeBstr(BSTR text) {
    std::wstring copy = text ? std::wstring(text, SysStringLen(text)) : std::wstring{};
    SysFreeString(text);
    return copy;
}

// 大綱每個元素佔一行，所以字串不能含換行；引號改成單引號，免得讀的人分不出字串在哪裡結束
std::wstring MakeSingleLine(std::wstring text) {
    for (wchar_t& character : text) {
        if (character < L' ') {
            character = L' ';
        } else if (character == L'"') {
            character = L'\'';
        }
    }
    if (text.size() > kMaxTreeTextChars) {
        text.resize(kMaxTreeTextChars);
        text.push_back(kEllipsis);
    }
    return text;
}

std::wstring ControlTypeName(CONTROLTYPEID id) {
    const int index = static_cast<int>(id) - kFirstControlTypeId;
    return index >= 0 && index < static_cast<int>(kControlTypeNames.size()) ? std::wstring(kControlTypeNames[static_cast<std::size_t>(index)])
                                                                           : L"Unknown";
}

// 密碼欄位的值不能外洩給呼叫者
std::wstring ReadCachedValue(IUIAutomationElement& element) {
    BOOL isPassword = FALSE;
    if (FAILED(element.get_CachedIsPassword(&isPassword)) || isPassword) {
        return {};
    }
    VARIANT value;
    VariantInit(&value);
    std::wstring text;
    // 不支援 Value 的元素回傳的不是字串，這種情況當作沒有值
    if (SUCCEEDED(element.GetCachedPropertyValue(UIA_ValueValuePropertyId, &value)) && value.vt == VT_BSTR && value.bstrVal) {
        text.assign(value.bstrVal, SysStringLen(value.bstrVal));
    }
    VariantClear(&value);
    return text;
}

// 元素在走訪途中消失很常見（視窗關閉、清單更新），讀不到就略過那一個，不算整體失敗
bool ReadElement(IUIAutomationElement& element, ElementInfo& info) {
    CONTROLTYPEID controlType = 0;
    BSTR name = nullptr;
    BSTR automationId = nullptr;
    BSTR className = nullptr;
    BOOL enabled = TRUE;
    BOOL offscreen = FALSE;
    BOOL focused = FALSE;
    const HRESULT result = element.get_CachedControlType(&controlType);
    if (FAILED(result) || FAILED(element.get_CachedBoundingRectangle(&info.bounds)) || FAILED(element.get_CachedName(&name)) ||
        FAILED(element.get_CachedAutomationId(&automationId)) || FAILED(element.get_CachedClassName(&className)) ||
        FAILED(element.get_CachedIsEnabled(&enabled)) || FAILED(element.get_CachedIsOffscreen(&offscreen)) ||
        FAILED(element.get_CachedHasKeyboardFocus(&focused))) {
        // 已取得的 BSTR 仍要釋放
        TakeBstr(name);
        TakeBstr(automationId);
        TakeBstr(className);
        return false;
    }
    info.type = ControlTypeName(controlType);
    info.name = TakeBstr(name);
    info.automationId = TakeBstr(automationId);
    info.className = TakeBstr(className);
    info.enabled = enabled != FALSE;
    info.offscreen = offscreen != FALSE;
    info.focused = focused != FALSE;
    info.value = ReadCachedValue(element);
    return true;
}

std::wstring FormatLine(const ElementInfo& info, int depth) {
    std::wstring line(static_cast<std::size_t>(depth * kIndentWidth), L' ');
    line += info.type;
    if (!info.name.empty()) {
        line += std::format(L" \"{}\"", MakeSingleLine(info.name));
    }
    if (!info.automationId.empty()) {
        line += std::format(L" id={}", MakeSingleLine(info.automationId));
    }
    // 沒有名稱也沒有 id 時，類別名稱是唯一的辨識線索
    if (info.name.empty() && info.automationId.empty() && !info.className.empty()) {
        line += std::format(L" class={}", MakeSingleLine(info.className));
    }
    const LONG width = info.bounds.right - info.bounds.left;
    const LONG height = info.bounds.bottom - info.bounds.top;
    if (width > 0 && height > 0) {
        line += std::format(L" @({},{}) {}x{}", info.bounds.left + width / 2, info.bounds.top + height / 2, width, height);
    }
    if (!info.enabled) {
        line += L" disabled";
    }
    if (info.focused) {
        line += L" focused";
    }
    if (!info.value.empty()) {
        line += std::format(L" value=\"{}\"", MakeSingleLine(info.value));
    }
    line += L'\n';
    return line;
}

HRESULT BuildCacheRequest(IUIAutomation& automation, ComPtr<IUIAutomationCacheRequest>& request) {
    HRESULT result = Traced(automation.CreateCacheRequest(&request), L"CreateCacheRequest");
    constexpr std::array<PROPERTYID, 10> kProperties = {UIA_NamePropertyId,          UIA_ControlTypePropertyId, UIA_AutomationIdPropertyId,
                                                        UIA_ClassNamePropertyId,     UIA_BoundingRectanglePropertyId, UIA_IsEnabledPropertyId,
                                                        UIA_IsOffscreenPropertyId,   UIA_HasKeyboardFocusPropertyId,  UIA_IsPasswordPropertyId,
                                                        UIA_ValueValuePropertyId};
    for (std::size_t index = 0; SUCCEEDED(result) && index < kProperties.size(); ++index) {
        result = Traced(request->AddProperty(kProperties[index]), L"AddProperty");
    }
    return result;
}

class OutlineWriter {
public:
    OutlineWriter(IUIAutomationTreeWalker& walker, IUIAutomationCacheRequest& request, int maxDepth)
        : walker_(walker), request_(request), maxDepth_(maxDepth) {}

    void Describe(IUIAutomationElement& element, int depth) {
        ElementInfo info;
        // 螢幕外的元素點不到，也會把大清單塞滿；根元素例外，否則最小化的視窗連自己都看不到
        if (!ReadElement(element, info) || (info.offscreen && depth > 0)) {
            return;
        }
        if (nodeCount_ >= kMaxTreeNodes) {
            truncated_ = true;
            return;
        }
        ++nodeCount_;
        outline_ += FormatLine(info, depth);
        if (depth < maxDepth_) {
            DescribeChildren(element, depth + 1);
        }
    }

    std::wstring Finish() {
        if (truncated_) {
            outline_ += std::format(L"# truncated at {} elements; lower --depth or look at a smaller window\n", kMaxTreeNodes);
        }
        return std::move(outline_);
    }

private:
    void DescribeChildren(IUIAutomationElement& parent, int depth) {
        ComPtr<IUIAutomationElement> child;
        if (FAILED(walker_.GetFirstChildElementBuildCache(&parent, &request_, &child))) {
            return;
        }
        while (child && !truncated_) {
            Describe(*child.Get(), depth);
            ComPtr<IUIAutomationElement> next;
            if (FAILED(walker_.GetNextSiblingElementBuildCache(child.Get(), &request_, &next))) {
                return;
            }
            child = std::move(next);
        }
    }

    IUIAutomationTreeWalker& walker_;
    IUIAutomationCacheRequest& request_;
    int maxDepth_;
    int nodeCount_ = 0;
    bool truncated_ = false;
    std::wstring outline_;
};

HRESULT GetRootElement(IUIAutomation& automation, IUIAutomationCacheRequest& request, TreeRoot root, ComPtr<IUIAutomationElement>& element) {
    if (root == TreeRoot::Desktop) {
        return Traced(automation.GetRootElementBuildCache(&request, &element), L"GetRootElementBuildCache");
    }
    const HWND foreground = GetForegroundWindow();
    if (!foreground) {
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    }
    return Traced(automation.ElementFromHandleBuildCache(foreground, &request, &element), L"ElementFromHandleBuildCache");
}

}  // namespace

int DefaultTreeDepth(TreeRoot root) {
    return root == TreeRoot::Desktop ? kDefaultDesktopTreeDepth : kDefaultForegroundTreeDepth;
}

HRESULT DescribeUiTree(const TreeOptions& options, std::string& outline) {
    if (options.maxDepth < 0 || options.maxDepth > kMaxTreeDepth) {
        return E_INVALIDARG;
    }
    ComPtr<IUIAutomation> automation;
    HRESULT result = Traced(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&automation)),
                            L"CoCreateInstance(CUIAutomation)");
    ComPtr<IUIAutomationCacheRequest> request;
    if (SUCCEEDED(result)) {
        result = BuildCacheRequest(*automation.Get(), request);
    }
    ComPtr<IUIAutomationTreeWalker> walker;
    if (SUCCEEDED(result)) {
        result = Traced(automation->get_ControlViewWalker(&walker), L"get_ControlViewWalker");
    }
    ComPtr<IUIAutomationElement> root;
    if (SUCCEEDED(result)) {
        result = GetRootElement(*automation.Get(), *request.Get(), options.root, root);
    }
    if (FAILED(result)) {
        return result;
    }
    OutlineWriter writer(*walker.Get(), *request.Get(), options.maxDepth);
    writer.Describe(*root.Get(), 0);
    outline = EncodeUtf8(writer.Finish());
    return S_OK;
}

}  // namespace agent
