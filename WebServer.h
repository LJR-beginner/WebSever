#pragma once
#include <string>
#include <vector>
#include <mutex>
#include "BlogPost.h" // 必须加在前面
#include "ThreadPool.h"
#include "HttpRequest.h"
#include "HttpResponse.h"
#include <sqlite3.h>

class WebServer {
public:
    WebServer(const std::string& ip, int port, size_t threadCount);
    void start();

private:
    void setupSocket();
    void handleClient(int clientFd);
    void initDatabase();
    void addPost(const std::string& title, const std::string& content);
    void deletePost(int id);
    std::vector<BlogPost> getAllPosts();
    BlogPost getPostById(int id);
    void handleBlogRequest(const HttpRequest& req, HttpResponse& resp);

    std::string ip_;
    int port_;
    ThreadPool pool_;
    int listenFd_;
    sqlite3* db_;
    std::mutex dbMutex_;
};