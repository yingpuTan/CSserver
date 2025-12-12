#include "tcp_client.h"
#include <iostream>
#include <cstring>
#include <stdexcept>
#ifndef _WIN32
#include <errno.h>
#endif

TCPClient::TCPClient(const std::string& server_ip, uint16_t server_port)
    : server_ip_(server_ip), server_port_(server_port), socket_fd_(-1),
      connected_(false), running_(false), next_sequence_(1), send_frequency_(1.0) {
    stats_.total_requests = 0;
    stats_.total_responses = 0;
    stats_.timeout_requests = 0;
    stats_.failed_requests = 0;
    stats_.connection_errors = 0;
    
    setSendFrequency(1.0);  // 默认每秒1个请求
}

TCPClient::~TCPClient() {
    disconnect();
    cleanupNetwork();
}

void TCPClient::initNetwork() {
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        throw std::runtime_error("WSAStartup failed");
    }
#endif
}

void TCPClient::cleanupNetwork() {
#ifdef _WIN32
    WSACleanup();
#endif
}

bool TCPClient::connect() {
    if (connected_) {
        return true;
    }
    
    initNetwork();
    
    // 创建socket
    socket_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd_ < 0) {
        std::cerr << "创建socket失败" << std::endl;
        return false;
    }
    
    // 设置非阻塞模式（用于超时控制）
#ifdef _WIN32
    u_long mode = 1;
    ioctlsocket(socket_fd_, FIONBIO, &mode);
#else
    int flags = fcntl(socket_fd_, F_GETFL, 0);
    fcntl(socket_fd_, F_SETFL, flags | O_NONBLOCK);
#endif
    
    // 连接服务器
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(server_port_);
    
    if (inet_pton(AF_INET, server_ip_.c_str(), &server_addr.sin_addr) <= 0) {
        std::cerr << "无效的服务器IP地址: " << server_ip_ << std::endl;
#ifdef _WIN32
        closesocket(socket_fd_);
#else
        close(socket_fd_);
#endif
        return false;
    }
    
    int result = ::connect(socket_fd_, (sockaddr*)&server_addr, sizeof(server_addr));
    
#ifdef _WIN32
    if (result == SOCKET_ERROR) {
        int error = WSAGetLastError();
        if (error != WSAEWOULDBLOCK) {
            std::cerr << "连接失败，错误码: " << error << std::endl;
            closesocket(socket_fd_);
            socket_fd_ = -1;
            {
                std::lock_guard<std::mutex> lock(stats_mutex_);
                stats_.connection_errors++;
            }
            return false;
        }
        
        // 使用select等待连接完成
        fd_set writeSet;
        FD_ZERO(&writeSet);
        FD_SET(socket_fd_, &writeSet);
        timeval timeout;
        timeout.tv_sec = 5;
        timeout.tv_usec = 0;
        
        if (select(0, nullptr, &writeSet, nullptr, &timeout) <= 0) {
            std::cerr << "连接超时" << std::endl;
            closesocket(socket_fd_);
            socket_fd_ = -1;
            {
                std::lock_guard<std::mutex> lock(stats_mutex_);
                stats_.connection_errors++;
            }
            return false;
        }
    }
    
    // 恢复阻塞模式
    mode = 0;
    ioctlsocket(socket_fd_, FIONBIO, &mode);
#else
    if (result < 0) {
        if (errno != EINPROGRESS) {
            std::cerr << "连接失败: " << strerror(errno) << std::endl;
            close(socket_fd_);
            socket_fd_ = -1;
            {
                std::lock_guard<std::mutex> lock(stats_mutex_);
                stats_.connection_errors++;
            }
            return false;
        }
        
        // 使用select等待连接完成
        fd_set writeSet;
        FD_ZERO(&writeSet);
        FD_SET(socket_fd_, &writeSet);
        timeval timeout;
        timeout.tv_sec = 5;
        timeout.tv_usec = 0;
        
        if (select(socket_fd_ + 1, nullptr, &writeSet, nullptr, &timeout) <= 0) {
            std::cerr << "连接超时" << std::endl;
            close(socket_fd_);
            socket_fd_ = -1;
            {
                std::lock_guard<std::mutex> lock(stats_mutex_);
                stats_.connection_errors++;
            }
            return false;
        }
    }
    
    // 恢复阻塞模式
    int flags = fcntl(socket_fd_, F_GETFL, 0);
    fcntl(socket_fd_, F_SETFL, flags & ~O_NONBLOCK);
#endif
    
    connected_ = true;
    running_ = true;
    last_send_time_ = std::chrono::steady_clock::now();
    
    // 启动接收线程
    recv_thread_ = std::thread(&TCPClient::recvLoop, this);
    
    std::cout << "已连接到服务器 " << server_ip_ << ":" << server_port_ << std::endl;
    return true;
}

void TCPClient::disconnect() {
    if (!connected_) {
        return;
    }
    
    running_ = false;
    connected_ = false;
    
    if (socket_fd_ >= 0) {
#ifdef _WIN32
        closesocket(socket_fd_);
#else
        close(socket_fd_);
#endif
        socket_fd_ = -1;
    }
    
    if (recv_thread_.joinable()) {
        recv_thread_.join();
    }
    
    std::cout << "已断开连接" << std::endl;
}

void TCPClient::setSendFrequency(double frequency) {
    if (frequency <= 0) {
        frequency = 1.0;
    }
    send_frequency_ = frequency;
    send_interval_ = std::chrono::milliseconds(static_cast<int>(1000.0 / frequency));
}

bool TCPClient::sendRequest(const std::string& body, int timeout_ms) {
    if (!connected_) {
        std::cerr << "未连接到服务器" << std::endl;
        return false;
    }
    
    // 等待发送间隔
    waitForSendInterval();
    
    // 生成序列号
    uint32_t sequence = next_sequence_++;
    
    // 创建请求消息
    Message request;
    request.header.magic = MESSAGE_MAGIC;
    request.header.type = MessageType::REQUEST;
    request.header.sequence = sequence;
    request.header.length = body.size();
    request.header.timestamp = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    request.body = body;
    
    // 序列化消息
    std::string data = request.serialize();
    
    // 记录请求
    auto send_time = std::chrono::steady_clock::now();
    recordRequest(sequence);
    
    {
        std::lock_guard<std::mutex> lock(stats_mutex_);
        stats_.total_requests++;
    }
    
    // 发送消息
    ssize_t sent = send(socket_fd_, data.data(), data.size(), 0);
    if (sent != static_cast<ssize_t>(data.size())) {
        std::cerr << "发送请求失败，序列号: " << sequence << std::endl;
        recordResponse(sequence, false, "发送失败");
        {
            std::lock_guard<std::mutex> lock(stats_mutex_);
            stats_.failed_requests++;
        }
        return false;
    }
    
    std::cout << "[发送请求] 序列号: " << sequence 
              << " | 时间: " << std::chrono::duration_cast<std::chrono::milliseconds>(
                  send_time.time_since_epoch()).count() << "ms"
              << " | 消息体: " << body << std::endl;
    
    // 启动超时检测线程
    std::thread([this, sequence, timeout_ms, send_time]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(timeout_ms));
        
        std::lock_guard<std::mutex> lock(records_mutex_);
        auto it = request_records_.find(sequence);
        if (it != request_records_.end() && !it->second.completed) {
            // 请求超时
            it->second.completed = true;
            it->second.error_reason = "请求超时";
            auto now = std::chrono::steady_clock::now();
            it->second.recv_time = now;
            it->second.duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                now - it->second.send_time).count();
            
            std::cout << "[请求超时] 序列号: " << sequence 
                      << " | 耗时: " << it->second.duration_ms << "ms" << std::endl;
            
            {
                std::lock_guard<std::mutex> lock(stats_mutex_);
                stats_.timeout_requests++;
            }
        }
    }).detach();
    
    return true;
}

void TCPClient::waitForSendInterval() {
    std::lock_guard<std::mutex> lock(send_mutex_);
    auto now = std::chrono::steady_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - last_send_time_);
    
    if (elapsed < send_interval_) {
        std::this_thread::sleep_for(send_interval_ - elapsed);
    }
    
    last_send_time_ = std::chrono::steady_clock::now();
}

void TCPClient::recvLoop() {
    char buffer[4096];
    
    while (running_ && connected_) {
        // 接收消息头
        ssize_t received = recv(socket_fd_, buffer, HEADER_SIZE, 0);
        
        if (received <= 0) {
            if (received == 0) {
                std::cout << "服务器断开连接" << std::endl;
                recordResponse(0, false, "服务器断开连接");
            } else {
                std::cerr << "接收数据错误" << std::endl;
                recordResponse(0, false, "接收错误");
            }
            connected_ = false;
            {
                std::lock_guard<std::mutex> lock(stats_mutex_);
                stats_.connection_errors++;
            }
            break;
        }
        
        if (received < static_cast<ssize_t>(HEADER_SIZE)) {
            // 继续接收剩余的消息头
            ssize_t remaining = HEADER_SIZE - received;
            ssize_t more = recv(socket_fd_, buffer + received, remaining, 0);
            if (more <= 0) {
                connected_ = false;
                break;
            }
            received += more;
        }
        
        try {
            // 解析消息头
            MessageHeader header;
            std::memcpy(&header, buffer, HEADER_SIZE);
            
            if (header.magic != MESSAGE_MAGIC) {
                std::cerr << "无效的消息魔数" << std::endl;
                continue;
            }
            
            if (header.type != MessageType::RESPONSE) {
                std::cerr << "收到非响应消息" << std::endl;
                continue;
            }
            
            // 接收消息体
            std::string body;
            if (header.length > 0) {
                body.resize(header.length);
                ssize_t body_received = 0;
                while (body_received < static_cast<ssize_t>(header.length)) {
                    ssize_t n = recv(socket_fd_, &body[body_received], 
                                   header.length - body_received, 0);
                    if (n <= 0) {
                        connected_ = false;
                        break;
                    }
                    body_received += n;
                }
                
                if (body_received < static_cast<ssize_t>(header.length)) {
                    std::cerr << "消息体接收不完整" << std::endl;
                    continue;
                }
            }
            
            // 记录响应
            auto recv_time = std::chrono::steady_clock::now();
            recordResponse(header.sequence, false, "");
            
            {
                std::lock_guard<std::mutex> lock(stats_mutex_);
                stats_.total_responses++;
            }
            
            std::cout << "[收到响应] 序列号: " << header.sequence
                      << " | 接收时间: " << std::chrono::duration_cast<std::chrono::milliseconds>(
                          recv_time.time_since_epoch()).count() << "ms"
                      << " | 消息体: " << body << std::endl;
            
        } catch (const std::exception& e) {
            std::cerr << "处理响应异常: " << e.what() << std::endl;
        }
    }
}

void TCPClient::recordRequest(uint32_t sequence, const std::string& error) {
    std::lock_guard<std::mutex> lock(records_mutex_);
    RequestRecord record;
    record.sequence = sequence;
    record.send_time = std::chrono::steady_clock::now();
    record.completed = false;
    record.duration_ms = 0;
    record.error_reason = error;
    request_records_[sequence] = record;
}

void TCPClient::recordResponse(uint32_t sequence, bool timeout, const std::string& error) {
    std::lock_guard<std::mutex> lock(records_mutex_);
    auto it = request_records_.find(sequence);
    if (it != request_records_.end()) {
        auto recv_time = std::chrono::steady_clock::now();
        it->second.recv_time = recv_time;
        it->second.completed = true;
        it->second.duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            recv_time - it->second.send_time).count();
        
        if (timeout || !error.empty()) {
            it->second.error_reason = error.empty() ? "超时" : error;
        }
        
        std::cout << "[请求完成] 序列号: " << sequence
                  << " | 耗时: " << it->second.duration_ms << "ms"
                  << (it->second.error_reason.empty() ? "" : " | 错误: " + it->second.error_reason)
                  << std::endl;
    }
}

std::map<uint32_t, RequestRecord> TCPClient::getRequestRecords() const {
    std::lock_guard<std::mutex> lock(records_mutex_);
    return request_records_;
}

TCPClient::Statistics TCPClient::getStatistics() const {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    return stats_;
}

bool TCPClient::isConnected() const {
    return connected_;
}

