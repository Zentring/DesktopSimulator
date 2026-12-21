#include "AuthToken.h"

#include <bcrypt.h>

#include <array>

#include "AgentConstants.h"
#include "AgentProtocol.h"
#include "ErrorText.h"

namespace agent {

HRESULT GenerateToken(std::string& token) {
    std::array<unsigned char, kTokenByteCount> random{};
    const NTSTATUS status = BCryptGenRandom(nullptr, random.data(), static_cast<ULONG>(random.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (status < 0) {
        return simulator::Traced(HRESULT_FROM_NT(status), L"BCryptGenRandom");
    }
    constexpr char kHexDigits[] = "0123456789abcdef";
    token.clear();
    for (const unsigned char byte : random) {
        token.push_back(kHexDigits[byte >> 4]);
        token.push_back(kHexDigits[byte & 0x0F]);
    }
    return S_OK;
}

bool IsAuthorized(std::string_view authorizationHeader, std::string_view expectedToken) {
    const std::string_view prefix = agent_protocol::kBearerPrefix;
    if (authorizationHeader.size() != prefix.size() + expectedToken.size() ||
        authorizationHeader.substr(0, prefix.size()) != prefix) {
        return false;
    }
    const std::string_view presented = authorizationHeader.substr(prefix.size());
    unsigned char difference = 0;
    for (std::size_t index = 0; index < expectedToken.size(); ++index) {
        difference |= static_cast<unsigned char>(presented[index] ^ expectedToken[index]);
    }
    return difference == 0;
}

}  // namespace agent
