#include "KeyboardInjector.h"

#include <algorithm>
#include <array>
#include <cwctype>
#include <optional>
#include <string>
#include <vector>

#include "AgentConstants.h"
#include "ErrorText.h"

namespace agent {
namespace {

struct NamedKey {
    std::wstring_view name;
    WORD virtualKey;
    // 方向鍵、Home、End 等要帶延伸旗標，否則會被當成數字鍵盤上的同位置按鍵
    bool extended;
};

constexpr std::array kNamedKeys = {
    NamedKey{L"CTRL", VK_CONTROL, false}, NamedKey{L"ALT", VK_MENU, false},       NamedKey{L"SHIFT", VK_SHIFT, false},
    NamedKey{L"WIN", VK_LWIN, true},      NamedKey{L"ENTER", VK_RETURN, false},   NamedKey{L"ESC", VK_ESCAPE, false},
    NamedKey{L"TAB", VK_TAB, false},      NamedKey{L"SPACE", VK_SPACE, false},    NamedKey{L"BACKSPACE", VK_BACK, false},
    NamedKey{L"DELETE", VK_DELETE, true}, NamedKey{L"HOME", VK_HOME, true},       NamedKey{L"END", VK_END, true},
    NamedKey{L"PGUP", VK_PRIOR, true},    NamedKey{L"PGDN", VK_NEXT, true},       NamedKey{L"UP", VK_UP, true},
    NamedKey{L"DOWN", VK_DOWN, true},     NamedKey{L"LEFT", VK_LEFT, true},       NamedKey{L"RIGHT", VK_RIGHT, true},
};

// 兩個分隔符都刻意選鍵盤上沒有的字元，這樣 + 、, 之類的鍵才能直接寫成單一字元
constexpr wchar_t kChordSeparator = L'\u00B7';
constexpr wchar_t kStepArrow = L'\u2192';
constexpr std::wstring_view kStepSeparators = L" \t\u2192";

constexpr wchar_t kFunctionKeyPrefix = L'F';
constexpr int kFirstFunctionKey = 1;
constexpr int kLastFunctionKey = 12;
constexpr BYTE kShiftStateBit = 1;
constexpr int kVirtualKeyMask = 0xFF;
constexpr int kShiftStateShift = 8;

struct KeyPress {
    WORD virtualKey;
    bool extended;
    // 這個字元在目前鍵盤配置要按著 Shift 才打得出來（例如美式配置的 +）
    bool needsShift;
};

using Chord = std::vector<KeyPress>;

std::wstring ToUpper(std::wstring_view text) {
    std::wstring upper(text);
    std::transform(upper.begin(), upper.end(), upper.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towupper(c)); });
    return upper;
}

std::optional<KeyPress> FindFunctionKey(const std::wstring& name) {
    if (name.size() < 2 || name.front() != kFunctionKeyPrefix) {
        return std::nullopt;
    }
    const int number = _wtoi(name.c_str() + 1);
    if (number < kFirstFunctionKey || number > kLastFunctionKey) {
        return std::nullopt;
    }
    return KeyPress{static_cast<WORD>(VK_F1 + number - kFirstFunctionKey), false, false};
}

// 單一字元：英數字的虛擬鍵碼就是大寫字元；其餘符號請目前的鍵盤配置回答該按哪個鍵
std::optional<KeyPress> FindCharacterKey(wchar_t character) {
    if (std::iswalnum(character) && character < 0x80) {
        return KeyPress{static_cast<WORD>(std::towupper(character)), false, false};
    }
    const SHORT scan = VkKeyScanW(character);
    if (scan == -1) {
        return std::nullopt;
    }
    return KeyPress{static_cast<WORD>(scan & kVirtualKeyMask), false, ((scan >> kShiftStateShift) & kShiftStateBit) != 0};
}

std::optional<KeyPress> FindKey(std::wstring_view token) {
    const std::wstring name = ToUpper(token);
    for (const NamedKey& named : kNamedKeys) {
        if (named.name == name) {
            return KeyPress{named.virtualKey, named.extended, false};
        }
    }
    if (const std::optional<KeyPress> functionKey = FindFunctionKey(name)) {
        return functionKey;
    }
    if (token.size() == 1) {
        return FindCharacterKey(token.front());
    }
    return std::nullopt;
}

std::vector<std::wstring_view> SplitBy(std::wstring_view text, std::wstring_view separators) {
    std::vector<std::wstring_view> pieces;
    while (!text.empty()) {
        const std::size_t start = text.find_first_not_of(separators);
        if (start == std::wstring_view::npos) {
            break;
        }
        text.remove_prefix(start);
        const std::size_t end = text.find_first_of(separators);
        pieces.push_back(text.substr(0, end));
        text = end == std::wstring_view::npos ? std::wstring_view{} : text.substr(end);
    }
    return pieces;
}

std::optional<Chord> ParseChord(std::wstring_view step) {
    Chord chord;
    for (const std::wstring_view token : SplitBy(step, std::wstring_view(&kChordSeparator, 1))) {
        const std::optional<KeyPress> key = FindKey(token);
        if (!key) {
            return std::nullopt;
        }
        chord.push_back(*key);
    }
    return chord.empty() ? std::nullopt : std::optional<Chord>(chord);
}

std::optional<std::vector<Chord>> ParseSequence(std::wstring_view sequence) {
    std::vector<Chord> chords;
    for (const std::wstring_view step : SplitBy(sequence, kStepSeparators)) {
        const std::optional<Chord> chord = ParseChord(step);
        if (!chord) {
            return std::nullopt;
        }
        chords.push_back(*chord);
    }
    return chords.empty() ? std::nullopt : std::optional<std::vector<Chord>>(chords);
}

INPUT KeyEvent(const KeyPress& key, bool release) {
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = key.virtualKey;
    input.ki.dwFlags = (key.extended ? KEYEVENTF_EXTENDEDKEY : 0) | (release ? KEYEVENTF_KEYUP : 0);
    return input;
}

INPUT UnicodeEvent(wchar_t character, bool release) {
    INPUT input{};
    input.type = INPUT_KEYBOARD;
    input.ki.wScan = character;
    input.ki.dwFlags = KEYEVENTF_UNICODE | (release ? KEYEVENTF_KEYUP : 0);
    return input;
}

HRESULT Send(const std::vector<INPUT>& events, std::wstring_view operation) {
    const UINT sent = SendInput(static_cast<UINT>(events.size()), const_cast<INPUT*>(events.data()), sizeof(INPUT));
    if (sent != events.size()) {
        return simulator::Traced(simulator::LastErrorAsHResult(), operation);
    }
    return S_OK;
}

// 同一步內若有字元要靠 Shift 打出來，而使用者沒有自己寫 SHIFT，就在最前面補上
Chord WithImpliedShift(const Chord& chord) {
    const bool shiftWritten = std::any_of(chord.begin(), chord.end(), [](const KeyPress& key) { return key.virtualKey == VK_SHIFT; });
    const bool shiftNeeded = std::any_of(chord.begin(), chord.end(), [](const KeyPress& key) { return key.needsShift; });
    if (shiftWritten || !shiftNeeded) {
        return chord;
    }
    Chord withShift{KeyPress{VK_SHIFT, false, false}};
    withShift.insert(withShift.end(), chord.begin(), chord.end());
    return withShift;
}

std::vector<INPUT> PressEvents(const Chord& chord) {
    std::vector<INPUT> events;
    for (const KeyPress& key : chord) {
        events.push_back(KeyEvent(key, false));
    }
    return events;
}

// 放開要和按下反序，這樣修飾鍵才是最後放開
std::vector<INPUT> ReleaseEvents(const Chord& chord) {
    std::vector<INPUT> events;
    for (auto key = chord.rbegin(); key != chord.rend(); ++key) {
        events.push_back(KeyEvent(*key, true));
    }
    return events;
}

HRESULT PressChord(const Chord& chord, DWORD holdMilliseconds) {
    HRESULT result = Send(PressEvents(chord), L"SendInput(key down)");
    if (SUCCEEDED(result)) {
        if (holdMilliseconds > 0) {
            Sleep(holdMilliseconds);
        }
        result = Send(ReleaseEvents(chord), L"SendInput(key up)");
    }
    return result;
}

}  // namespace

HRESULT TypeText(std::wstring_view text) {
    std::vector<INPUT> events;
    events.reserve(text.size() * 2);
    for (const wchar_t character : text) {
        events.push_back(UnicodeEvent(character, false));
        events.push_back(UnicodeEvent(character, true));
    }
    return events.empty() ? S_OK : Send(events, L"SendInput(text)");
}

HRESULT PressKeys(std::wstring_view sequence, const KeyOptions& options) {
    const std::optional<std::vector<Chord>> chords = ParseSequence(sequence);
    if (!chords || options.holdMilliseconds > kMaxHoldMilliseconds) {
        return E_INVALIDARG;
    }
    // 手動按下或放開只能針對一組鍵；多步序列沒有「按下一半」的意義
    if (options.action != KeyAction::Press && chords->size() != 1) {
        return E_INVALIDARG;
    }

    for (std::size_t index = 0; index < chords->size(); ++index) {
        const Chord chord = WithImpliedShift((*chords)[index]);
        HRESULT result = S_OK;
        switch (options.action) {
            case KeyAction::Press:
                result = PressChord(chord, options.holdMilliseconds);
                break;
            case KeyAction::Down:
                result = Send(PressEvents(chord), L"SendInput(key down)");
                break;
            case KeyAction::Up:
                result = Send(ReleaseEvents(chord), L"SendInput(key up)");
                break;
        }
        if (FAILED(result)) {
            return result;
        }
        if (index + 1 < chords->size()) {
            Sleep(kStepDelayMilliseconds);
        }
    }
    return S_OK;
}

}  // namespace agent
