#pragma once

#include <map>
#include <string>
#include <vector>

namespace agent {

struct HttpRequest {
    std::string method;
    std::string path;
    std::map<std::string, std::string> query;
    std::string authorization;
    std::string body;
};

struct HttpResponse {
    int status = 200;
    std::string contentType;
    std::vector<char> body;
};

}  // namespace agent
