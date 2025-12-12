#ifndef TCP_CLIENT_H
#define TCP_CLIENT_H

#include <string>
#include <thread>
#include <atomic>
#include <memory>
#include <map>
#include <mutex>
#include <chrono>
#include <condition_variable>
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
#include <fcntl.h>
#endif

// TCP客户端
class TCPClient {
public:
    TCPClient(const std::string& server_ip, uint16_t server_port);
    ~TCPClient();
    
    // 连接到服务器
    bool connect();
    
    // 断开连接
    void disconnect();
    
    // 发送请求（异步）
    bool sendRequest(const std::string& body, int timeout_ms = DEFAULT_TIMEOUT_MS);
    
    // 设置发送频率（每秒请求数）
    void setSendFrequency(double frequency);
    
    // 获取请求记录
    std::map<uint32_t, RequestRecord> getRequestRecords() const;
    
    // 获取统计信息
    struct Statistics {
        size_t total_requests;
        size_t total_responses;
        size_t timeout_requests;
        size_t failed_requests;
        size_t connection_errors;
    };
    Statistics getStatistics() const;
    
    // 是否已连接
    bool isConnected() const;
    
private:
    std::string server_ip_;
    uint16_t server_port_;
    int socket_fd_;
    std::atomic<bool> connected_;
    std::atomic<bool> running_;
    
    std::thread recv_thread_;
    
    // 请求记录
    mutable std::mutex records_mutex_;
    std::map<uint32_t, RequestRecord> request_records_;
    uint32_t next_sequence_;
    
    // 统计信息
    mutable std::mutex stats_mutex_;
    Statistics stats_;
    
    // 发送频率控制
    double send_frequency_;  // 每秒请求数
    std::chrono::milliseconds send_interval_;
    std::mutex send_mutex_;
    std::chrono::steady_clock::time_point last_send_time_;
    
    // 初始化网络库
    void initNetwork();
    
    // 清理网络库
    void cleanupNetwork();
    
    // 接收响应线程
    void recvLoop();
    
    // 记录请求
    void recordRequest(uint32_t sequence, const std::string& error = "");
    
    // 记录响应
    void recordResponse(uint32_t sequence, bool timeout = false, const std::string& error = "");
    
    // 等待发送间隔
    void waitForSendInterval();
};

#endif // TCP_CLIENT_H

