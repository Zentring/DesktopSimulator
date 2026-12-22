#include "EmbeddedTools.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "AgentProtocol.h"
#include "ContentHash.h"
#include "DataFolder.h"
#include "ErrorText.h"
#include "ExecutablePath.h"
#include "Resource.h"

namespace simulator {
namespace {

constexpr wchar_t kToolsFolderName[] = L"bin";
constexpr wchar_t kControlExecutableName[] = L"sessionctl.exe";
constexpr wchar_t kStagingSuffix[] = L".new";
constexpr wchar_t kReplacedSuffix[] = L".old";

struct EmbeddedFile {
    int resourceId;
    const wchar_t* fileName;
};

constexpr EmbeddedFile kEmbeddedFiles[] = {
    {IDR_SESSION_AGENT, agent_protocol::kAgentExecutableName},
    {IDR_SESSION_CTL, kControlExecutableName},
};

struct ResourceBytes {
    const void* data = nullptr;
    DWORD size = 0;
};

HRESULT LoadEmbeddedBytes(int resourceId, ResourceBytes& bytes) {
    const HRSRC resource = FindResourceW(nullptr, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
    if (resource == nullptr) {
        return Traced(LastErrorAsHResult(), L"FindResource");
    }
    const HGLOBAL loaded = LoadResource(nullptr, resource);
    if (loaded == nullptr) {
        return Traced(LastErrorAsHResult(), L"LoadResource");
    }
    bytes.data = LockResource(loaded);
    bytes.size = SizeofResource(nullptr, resource);
    return bytes.data != nullptr ? S_OK : Traced(E_FAIL, L"LockResource");
}

bool FileHasContent(const std::filesystem::path& path, const ResourceBytes& expected) {
    std::error_code error;
    if (std::filesystem::file_size(path, error) != expected.size || error) {
        return false;
    }
    std::ifstream stream(path, std::ios::binary);
    std::string actual(expected.size, '\0');
    return stream.read(actual.data(), static_cast<std::streamsize>(actual.size())) &&
           std::memcmp(actual.data(), expected.data, expected.size) == 0;
}

HRESULT WriteFile(const std::filesystem::path& path, const ResourceBytes& bytes) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream.write(static_cast<const char*>(bytes.data), bytes.size);
    stream.close();
    return stream ? S_OK : Traced(HRESULT_FROM_WIN32(ERROR_WRITE_FAULT), L"write extracted tool");
}

// 執行中的 exe 不能覆寫也不能刪，但可以改名：先把舊檔挪開，新檔才放得進原本的名字
HRESULT ReplaceFile(const std::filesystem::path& target, const ResourceBytes& bytes) {
    std::filesystem::path staging = target;
    staging += kStagingSuffix;
    std::filesystem::path replaced = target;
    replaced += kReplacedSuffix;

    HRESULT result = WriteFile(staging, bytes);
    if (FAILED(result)) {
        return result;
    }
    std::error_code ignored;
    std::filesystem::remove(replaced, ignored);  // 上次留下的，仍被佔用時刪不掉也無妨，下面改名會失敗並回報
    if (std::filesystem::exists(target) && !MoveFileExW(target.c_str(), replaced.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        return Traced(LastErrorAsHResult(), L"set aside old tool");
    }
    if (!MoveFileExW(staging.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        return Traced(LastErrorAsHResult(), L"place new tool");
    }
    return S_OK;
}

HRESULT ExtractOne(const std::filesystem::path& folder, const EmbeddedFile& file) {
    ResourceBytes bytes;
    HRESULT result = LoadEmbeddedBytes(file.resourceId, bytes);
    if (FAILED(result)) {
        return result;
    }
    const std::filesystem::path target = folder / file.fileName;
    return FileHasContent(target, bytes) ? S_OK : ReplaceFile(target, bytes);
}

// 把正在執行的這份模擬器複製成工具資料夾裡的那份。使用者用哪一版、放在哪都無所謂：
// 每次啟動（已安裝時）都會對齊，所以 AI 叫起來的永遠是最近一次跑過的那一版
HRESULT CopyOwnExecutable(const std::filesystem::path& folder) {
    const std::filesystem::path source = GetOwnExecutablePath();
    if (source.empty()) {
        return Traced(LastErrorAsHResult(), L"GetOwnExecutablePath");
    }
    const std::filesystem::path target = folder / agent_protocol::kSimulatorExecutableName;
    std::error_code error;
    if (std::filesystem::equivalent(source, target, error)) {
        return S_OK;  // 現在跑的就是工具資料夾裡那份
    }
    std::ifstream stream(source, std::ios::binary);
    const std::string content((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    // 讀到的長度要等於檔案大小，才表示整份都讀進來了
    const std::uintmax_t expectedSize = std::filesystem::file_size(source, error);
    if (!stream.is_open() || error || content.empty() || content.size() != expectedSize) {
        return Traced(HRESULT_FROM_WIN32(ERROR_READ_FAULT), L"read own executable");
    }
    const ResourceBytes bytes{content.data(), static_cast<DWORD>(content.size())};
    return FileHasContent(target, bytes) ? S_OK : ReplaceFile(target, bytes);
}

HRESULT ResolveToolsFolder(std::wstring& folder) {
    std::wstring dataFolder;
    const HRESULT result = Traced(app_data::ResolveDataFolder(dataFolder, false), L"ResolveDataFolder");
    if (SUCCEEDED(result)) {
        folder = (std::filesystem::path(dataFolder) / kToolsFolderName).wstring();
    }
    return result;
}

}  // namespace

HRESULT ResolveToolPaths(ExtractedTools& tools) {
    std::wstring folder;
    const HRESULT result = ResolveToolsFolder(folder);
    if (FAILED(result)) {
        return result;
    }
    tools.agentPath = (std::filesystem::path(folder) / agent_protocol::kAgentExecutableName).wstring();
    tools.controlPath = (std::filesystem::path(folder) / kControlExecutableName).wstring();
    return S_OK;
}

HRESULT ExtractEmbeddedTools(ExtractedTools& tools) {
    HRESULT result = ResolveToolPaths(tools);
    if (FAILED(result)) {
        return result;
    }
    const std::filesystem::path folder = std::filesystem::path(tools.agentPath).parent_path();
    std::error_code error;
    std::filesystem::create_directories(folder, error);
    if (error) {
        return Traced(HRESULT_FROM_WIN32(static_cast<DWORD>(error.value())), L"create tools folder");
    }
    for (const EmbeddedFile& file : kEmbeddedFiles) {
        result = ExtractOne(folder, file);
        if (FAILED(result)) {
            return result;
        }
    }
    return CopyOwnExecutable(folder);
}

std::string EmbeddedAgentBuildId() {
    ResourceBytes bytes;
    if (FAILED(LoadEmbeddedBytes(IDR_SESSION_AGENT, bytes))) {
        return {};
    }
    return ContentFingerprint(bytes.data, bytes.size);
}

bool RemoveExtractedTools() {
    ExtractedTools tools;
    if (FAILED(ResolveToolPaths(tools))) {
        return false;
    }
    const std::filesystem::path folder = std::filesystem::path(tools.agentPath).parent_path();
    bool allRemoved = true;
    const wchar_t* const fileNames[] = {agent_protocol::kAgentExecutableName, kControlExecutableName, agent_protocol::kSimulatorExecutableName};
    for (const wchar_t* fileName : fileNames) {
        for (const wchar_t* suffix : {L"", kStagingSuffix, kReplacedSuffix}) {
            const std::filesystem::path path = folder / (std::wstring(fileName) + suffix);
            std::error_code error;
            std::filesystem::remove(path, error);
            allRemoved = allRemoved && !error;
        }
    }
    return allRemoved;
}

}  // namespace simulator
