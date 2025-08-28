#pragma once
#include <string>

struct HttpResponse {
    std::string version = "HTTP/1.1";
    int statusCode = 200;
    std::string statusText = "OK";
    std::string body;

    std::string toString() const;
};