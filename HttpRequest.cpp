#include "HttpRequest.h"
#include <sstream>

HttpRequest HttpRequest::parse(const std::string& raw) {
    HttpRequest req;
    std::istringstream iss(raw);
    std::string line;
    if (std::getline(iss, line)) {
        std::istringstream lineStream(line);
        lineStream >> req.method >> req.path >> req.version;
    }
    auto pos = raw.find("\r\n\r\n");
    if (pos != std::string::npos)
        req.body = raw.substr(pos + 4);
    else
        req.body = "";
    return req;
}