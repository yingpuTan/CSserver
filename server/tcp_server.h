#ifndef TCP_SERVER_H
#define TCP_SERVER_H

#include <string>
#include <thread>
#include <atomic>
#include <memory>
#include <map>
#include <mutex>
#include <functional>
#include <chrono>
#include "../common/message.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
typedef int ssize_t;
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#endif

// 客户端连接信息
struct ClientConnection {
    int socket_fd;
    std::string client_ip;
    uint16_t client_port;
    std::chrono::steady_clock::time_point connect_time;
    std::thread handler_thread;
    std::atomic<bool> running;
    
    ClientConnection(int fd, const std::string& ip, uint16_t port)
        : socket_fd(fd), client_ip(ip), client_port(port), 
          connect_time(std::chrono::steady_clock::now()), running(true) {}
};

// TCP服务器
class TCPServer {
public:
    TCPServer(const std::string& ip = "0.0.0.0", uint16_t port = 8888);
    ~TCPServer();
    
    // 启动服务器
    bool start();
    
    // 停止服务器
    void stop();
    
    // 设置请求处理回调
    void setRequestHandler(std::function<std::string(const Message&, const std::string&)> handler);
    
    // 获取统计信息
    struct Statistics {
        size_t total_requests;
        size_t total_responses;
        size_t active_connections;
        size_t total_connections;
    };
    Statistics getStatistics() const;
    
private:
    std::string bind_ip_;
    uint16_t bind_port_;
    int server_socket_;
    std::atomic<bool> running_;
    std::thread accept_thread_;
    
    std::mutex connections_mutex_;
    std::map<int, std::shared_ptr<ClientConnection>> connections_;
    
    std::function<std::string(const Message&, const std::string&)> request_handler_;
    
    // 统计信息
    mutable std::mutex stats_mutex_;
    Statistics stats_;
    
    // 初始化网络库
    void initNetwork();
    
    // 清理网络库
    void cleanupNetwork();
    
    // 接受连接线程
    void acceptLoop();
    
    // 处理客户端连接
    void handleClient(std::shared_ptr<ClientConnection> client);
    
    // 发送响应
    bool sendResponse(int socket_fd, uint32_t sequence, const std::string& response_body);
    
    // 记录请求和响应时间
    void logRequest(const Message& msg, const std::string& client_info, 
                   std::chrono::steady_clock::time_point recv_time);
    void logResponse(uint32_t sequence, const std::string& client_info,
                    std::chrono::steady_clock::time_point send_time, bool success);
};

#endif // TCP_SERVER_H

