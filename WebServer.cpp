#include "WebServer.h"
#include "BlogPost.h" 
#include <algorithm>
#include <iostream>
#include <sqlite3.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#include <cstring>
#include <cctype>
#include <sstream>



WebServer::WebServer(const std::string& ip, int port, size_t threadCount)
    : ip_(ip), port_(port), pool_(threadCount), listenFd_(-1), db_(nullptr) {
    initDatabase();
}

void WebServer::setupSocket() {
    // 只需要初始化一次 Winsock
    WSADATA wsaData;
    int wsaRet = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (wsaRet != 0) {
        std::cerr << "WSAStartup failed: " << wsaRet << std::endl;
        exit(1);
    }

    listenFd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd_ == INVALID_SOCKET) {
        std::cerr << "Socket creation failed, error: " << WSAGetLastError() << std::endl;
        WSACleanup();
        exit(1);
    }
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port_);
    if (bind(listenFd_, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "Bind failed, error: " << WSAGetLastError() << std::endl;
        WSACleanup();
        exit(1);
    }
    if (listen(listenFd_, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "Listen failed, error: " << WSAGetLastError() << std::endl;
        WSACleanup();
        exit(1);
    }
}

void WebServer::start() {
    setupSocket();
    std::cout << "Server started at " << ip_ << ":" << port_ << std::endl;
    while (true) {
        int clientFd = accept(listenFd_, nullptr, nullptr);
        if (clientFd == INVALID_SOCKET) continue;
        pool_.enqueue([this, clientFd] { handleClient(clientFd); });
    }
}

void WebServer::handleClient(int clientFd) {
    char buffer[4096] = { 0 };
    int len = recv(clientFd, buffer, sizeof(buffer), 0);
    if (len > 0) {
        std::string requestStr(buffer, len);
        auto req = HttpRequest::parse(requestStr);
        HttpResponse resp;
        handleBlogRequest(req, resp);
        std::string respStr = resp.toString();
        send(clientFd, respStr.c_str(), static_cast<int>(respStr.size()), 0);
    }
    closesocket(clientFd);
}

void WebServer::initDatabase() {
    std::lock_guard<std::mutex> lock(dbMutex_);
    if (sqlite3_open("blog.db", &db_) != SQLITE_OK) {
        std::cerr << "Cannot open database\n";
        exit(1);
    }
    const char* sql = "CREATE TABLE IF NOT EXISTS posts ("
                      "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                      "title TEXT NOT NULL,"
                      "content TEXT NOT NULL);";
    char* errMsg = nullptr;
    if (sqlite3_exec(db_, sql, nullptr, nullptr, &errMsg) != SQLITE_OK) {
        std::cerr << "Create table error: " << errMsg << std::endl;
        sqlite3_free(errMsg);
        exit(1);
    }
}

void WebServer::addPost(const std::string& title, const std::string& content) {
    std::lock_guard<std::mutex> lock(dbMutex_);
    const char* sql = "INSERT INTO posts (title, content) VALUES (?, ?);";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return;
    sqlite3_bind_text(stmt, 1, title.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, content.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

void WebServer::deletePost(int id) {
    std::lock_guard<std::mutex> lock(dbMutex_);
    const char* sql = "DELETE FROM posts WHERE id = ?;";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return;
    sqlite3_bind_int(stmt, 1, id);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

std::vector<BlogPost> WebServer::getAllPosts() {
    std::lock_guard<std::mutex> lock(dbMutex_);
    std::vector<BlogPost> posts;
    const char* sql = "SELECT id, title, content FROM posts ORDER BY id DESC;";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return posts;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        BlogPost post;
        post.id = sqlite3_column_int(stmt, 0);
        post.title = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        post.content = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        posts.push_back(post);
    }
    sqlite3_finalize(stmt);
    return posts;
}

BlogPost WebServer::getPostById(int id) {
    std::lock_guard<std::mutex> lock(dbMutex_);
    BlogPost post{ -1, "", "" };
    const char* sql = "SELECT id, title, content FROM posts WHERE id = ?;";
    sqlite3_stmt* stmt;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK) return post;
    sqlite3_bind_int(stmt, 1, id);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        post.id = sqlite3_column_int(stmt, 0);
        post.title = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        post.content = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
    }
    sqlite3_finalize(stmt);
    return post;
}

// URL 解码函数
std::string urlDecode(const std::string& str) {
    std::string result;
    size_t i = 0;
    while (i < str.length()) {
        if (str[i] == '%') {
            if (i + 2 < str.length()) {
                int value = 0;
                std::istringstream is(str.substr(i + 1, 2));
                if (is >> std::hex >> value) {
                    result += static_cast<char>(value);
                    i += 3;
                } else {
                    result += '%';
                    ++i;
                }
            } else {
                result += '%';
                ++i;
            }
        } else if (str[i] == '+') {
            result += ' ';
            ++i;
        } else {
            result += str[i];
            ++i;
        }
    }
    return result;
}

void WebServer::handleBlogRequest(const HttpRequest& req, HttpResponse& resp) {
    if (req.path == "/" || req.path == "/index") {
        auto posts = getAllPosts();
        std::string html = "<!DOCTYPE html><html><head><meta charset=\"utf-8\"></head><body>";
        html += "<h1>我的博客</h1><ul>";
        for (const auto& post : posts) {
            html += "<li><a href=\"/post/" + std::to_string(post.id) + "\">" + post.title + "</a> ";
            html += "<a href=\"/delete/" + std::to_string(post.id) + "\">[删除]</a></li>";
        }
        html += "</ul>";
        html += "<h2>新增文章</h2>"
                "<form method=\"POST\" action=\"/add\">"
                "标题:<input name=\"title\"><br>"
                "内容:<textarea name=\"content\"></textarea><br>"
                "<input type=\"submit\" value=\"提交\">"
                "</form>";
        html += "</body></html>";
        resp.body = html;
    } else if (req.path.find("/post/") == 0) {
        int id = std::stoi(req.path.substr(6));
        auto post = getPostById(id);
        if (post.id != -1) {
            resp.body = "<!DOCTYPE html><html><head><meta charset=\"utf-8\"></head><body>";
            resp.body += "<h1>" + post.title + "</h1><p>" + post.content + "</p><a href=\"/\">返回首页</a>";
            resp.body += "</body></html>";
        } else {
            resp.statusCode = 404;
            resp.statusText = "Not Found";
            resp.body = "<h1>404 Not Found</h1>";
        }
    } else if (req.path == "/add" && req.method == "POST") {
        auto pos1 = req.body.find("title=");
        auto pos2 = req.body.find("&content=");
        if (pos1 != std::string::npos && pos2 != std::string::npos) {
            std::string title = req.body.substr(pos1 + 6, pos2 - (pos1 + 6));
            std::string content = req.body.substr(pos2 + 9);
            title = urlDecode(title);
            content = urlDecode(content);
            addPost(title, content);
        }
        resp.statusCode = 302;
        resp.statusText = "Found";
        resp.version = "HTTP/1.1";
        resp.body = "<!DOCTYPE html><html><head><meta charset=\"utf-8\"></head><body>添加成功,<a href=\"/\">返回首页</a></body></html>";
    } else if (req.path.find("/delete/") == 0) {
        int id = std::stoi(req.path.substr(8));
        deletePost(id);
        resp.statusCode = 302;
        resp.statusText = "Found";
        resp.body = "<html><body>删除成功，<a href=\"/\">返回首页</a></body></html>";
    } else {
        resp.statusCode = 404;
        resp.statusText = "Not Found";
        resp.body = "<h1>404 Not Found</h1>";
    }
}