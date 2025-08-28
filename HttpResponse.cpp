#include "HttpResponse.h"
#include <sstream>

std::string HttpResponse::toString() const {
    std::ostringstream oss;
    oss << version << " " << statusCode << " " << statusText << "\r\n";
    oss << "Content-Type: text/html; charset=utf-8\r\n";
    oss << "Content-Length: " << body.size() << "\r\n";
    oss << "Connection: close\r\n";
    oss << "\r\n";
    oss << body;
    return oss.str();
}