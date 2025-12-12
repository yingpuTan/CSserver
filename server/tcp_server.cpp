#include "tcp_server.h"
#include <iostream>
#include <sstream>
#include <cstring>
#include <stdexcept>

TCPServer::TCPServer(const std::string& ip, uint16_t port)
    : bind_ip_(ip), bind_port_(port), server_socket_(-1), running_(false) {
    stats_.total_requests = 0;
    stats_.total_responses = 0;
    stats_.active_connections = 0;
    stats_.total_connections = 0;
    
    // 默认请求处理器
    request_handler_ = [](const Message& msg, const std::string& client_info) -> std::string {
        return "Echo: " + msg.body;
    };
}

TCPServer::~TCPServer() {
    stop();
    cleanupNetwork();
}

void TCPServer::initNetwork() {
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        throw std::runtime_error("WSAStartup failed");
    }
#endif
}

void TCPServer::cleanupNetwork() {
#ifdef _WIN32
    WSACleanup();
#endif
}

bool TCPServer::start() {
    initNetwork();
    
    // 创建socket
    server_socket_ = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket_ < 0) {
        std::cerr << "创建socket失败" << std::endl;
        return false;
    }
    
#ifdef _WIN32
    // Windows下设置socket选项
    int opt = 1;
    if (setsockopt(server_socket_, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt)) < 0) {
        std::cerr << "设置socket选项失败" << std::endl;
        closesocket(server_socket_);
        return false;
    }
#else
    // Linux下设置socket选项
    int opt = 1;
    if (setsockopt(server_socket_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        std::cerr << "设置socket选项失败" << std::endl;
        close(server_socket_);
        return false;
    }
#endif
    
    // 绑定地址
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(bind_port_);
    
    if (bind_ip_ == "0.0.0.0") {
        server_addr.sin_addr.s_addr = INADDR_ANY;
    } else {
        if (inet_pton(AF_INET, bind_ip_.c_str(), &server_addr.sin_addr) <= 0) {
            std::cerr << "无效的IP地址: " << bind_ip_ << std::endl;
#ifdef _WIN32
            closesocket(server_socket_);
#else
            close(server_socket_);
#endif
            return false;
        }
    }
    
    if (bind(server_socket_, (sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        std::cerr << "绑定地址失败" << std::endl;
#ifdef _WIN32
        closesocket(server_socket_);
#else
        close(server_socket_);
#endif
        return false;
    }
    
    // 监听
    if (listen(server_socket_, 10) < 0) {
        std::cerr << "监听失败" << std::endl;
#ifdef _WIN32
        closesocket(server_socket_);
#else
        close(server_socket_);
#endif
        return false;
    }
    
    std::cout << "服务器启动成功，监听 " << bind_ip_ << ":" << bind_port_ << std::endl;
    
    running_ = true;
    accept_thread_ = std::thread(&TCPServer::acceptLoop, this);
    
    return true;
}

void TCPServer::stop() {
    if (!running_) {
        return;
    }
    
    running_ = false;
    
    // 关闭服务器socket
    if (server_socket_ >= 0) {
#ifdef _WIN32
        closesocket(server_socket_);
#else
        close(server_socket_);
#endif
        server_socket_ = -1;
    }
    
    // 等待接受线程结束
    if (accept_thread_.joinable()) {
        accept_thread_.join();
    }
    
    // 关闭所有客户端连接
    {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        for (auto& pair : connections_) {
            auto& client = pair.second;
            client->running = false;
            if (client->handler_thread.joinable()) {
                client->handler_thread.join();
            }
#ifdef _WIN32
            closesocket(client->socket_fd);
#else
            close(client->socket_fd);
#endif
        }
        connections_.clear();
    }
    
    std::cout << "服务器已停止" << std::endl;
}

void TCPServer::acceptLoop() {
    while (running_) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        
        int client_socket = accept(server_socket_, (sockaddr*)&client_addr, &client_len);
        
        if (client_socket < 0) {
            if (running_) {
                std::cerr << "接受连接失败" << std::endl;
            }
            continue;
        }
        
        // 获取客户端IP和端口
        char client_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, INET_ADDRSTRLEN);
        uint16_t client_port = ntohs(client_addr.sin_port);
        
        std::cout << "新客户端连接: " << client_ip << ":" << client_port << std::endl;
        
        // 创建客户端连接对象
        auto client = std::make_shared<ClientConnection>(client_socket, client_ip, client_port);
        
        {
            std::lock_guard<std::mutex> lock(connections_mutex_);
            connections_[client_socket] = client;
            stats_.active_connections++;
            stats_.total_connections++;
        }
        
        // 启动处理线程
        client->handler_thread = std::thread(&TCPServer::handleClient, this, client);
    }
}

void TCPServer::handleClient(std::shared_ptr<ClientConnection> client) {
    char buffer[4096];
    
    while (client->running) {
        // 接收消息头
        ssize_t received = recv(client->socket_fd, buffer, HEADER_SIZE, 0);
        
        if (received <= 0) {
            if (received == 0) {
                std::cout << "客户端断开连接: " << client->client_ip << ":" << client->client_port << std::endl;
            } else {
                std::cerr << "接收数据错误: " << client->client_ip << ":" << client->client_port << std::endl;
            }
            break;
        }
        
        if (received < static_cast<ssize_t>(HEADER_SIZE)) {
            // 继续接收剩余的消息头
            ssize_t remaining = HEADER_SIZE - received;
            ssize_t more = recv(client->socket_fd, buffer + received, remaining, 0);
            if (more <= 0) {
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
            
            // 接收消息体
            std::string body;
            if (header.length > 0) {
                body.resize(header.length);
                ssize_t body_received = 0;
                while (body_received < static_cast<ssize_t>(header.length)) {
                    ssize_t n = recv(client->socket_fd, &body[body_received], 
                                   header.length - body_received, 0);
                    if (n <= 0) {
                        break;
                    }
                    body_received += n;
                }
                
                if (body_received < static_cast<ssize_t>(header.length)) {
                    std::cerr << "消息体接收不完整" << std::endl;
                    continue;
                }
            }
            
            // 构建消息
            Message msg;
            msg.header = header;
            msg.body = body;
            
            auto recv_time = std::chrono::steady_clock::now();
            std::string client_info = client->client_ip + ":" + std::to_string(client->client_port);
            
            // 记录请求
            logRequest(msg, client_info, recv_time);
            
            {
                std::lock_guard<std::mutex> lock(stats_mutex_);
                stats_.total_requests++;
            }
            
            // 处理请求（异步）
            std::thread([this, msg, client_info, client]() {
                auto send_time = std::chrono::steady_clock::now();
                
                // 调用请求处理器
                std::string response_body = request_handler_(msg, client_info);
                
                // 发送响应
                bool success = sendResponse(client->socket_fd, msg.header.sequence, response_body);
                
                // 记录响应
                logResponse(msg.header.sequence, client_info, send_time, success);
                
                if (success) {
                    std::lock_guard<std::mutex> lock(stats_mutex_);
                    stats_.total_responses++;
                }
            }).detach();
            
        } catch (const std::exception& e) {
            std::cerr << "处理消息异常: " << e.what() << std::endl;
        }
    }
    
    // 清理连接
    {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        connections_.erase(client->socket_fd);
        stats_.active_connections--;
    }
    
#ifdef _WIN32
    closesocket(client->socket_fd);
#else
    close(client->socket_fd);
#endif
}

bool TCPServer::sendResponse(int socket_fd, uint32_t sequence, const std::string& response_body) {
    Message response;
    response.header.magic = MESSAGE_MAGIC;
    response.header.type = MessageType::RESPONSE;
    response.header.sequence = sequence;
    response.header.length = response_body.size();
    response.header.timestamp = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    response.body = response_body;
    
    std::string data = response.serialize();
    
    ssize_t sent = send(socket_fd, data.data(), data.size(), 0);
    return sent == static_cast<ssize_t>(data.size());
}

void TCPServer::logRequest(const Message& msg, const std::string& client_info, 
                          std::chrono::steady_clock::time_point recv_time) {
    auto now = std::chrono::steady_clock::now();
    auto request_time = std::chrono::time_point<std::chrono::steady_clock>(
        std::chrono::microseconds(msg.header.timestamp));
    auto latency = std::chrono::duration_cast<std::chrono::milliseconds>(recv_time - request_time);
    
    std::cout << "[请求] 客户端: " << client_info 
              << " | 序列号: " << msg.header.sequence
              << " | 接收时间: " << std::chrono::duration_cast<std::chrono::milliseconds>(
                  recv_time.time_since_epoch()).count() << "ms"
              << " | 网络延迟: " << latency.count() << "ms"
              << " | 消息体: " << msg.body << std::endl;
}

void TCPServer::logResponse(uint32_t sequence, const std::string& client_info,
                           std::chrono::steady_clock::time_point send_time, bool success) {
    auto now = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(now - send_time);
    
    std::cout << "[响应] 客户端: " << client_info
              << " | 序列号: " << sequence
              << " | 发送时间: " << std::chrono::duration_cast<std::chrono::milliseconds>(
                  send_time.time_since_epoch()).count() << "ms"
              << " | 处理耗时: " << duration.count() << "ms"
              << " | 状态: " << (success ? "成功" : "失败") << std::endl;
}

void TCPServer::setRequestHandler(std::function<std::string(const Message&, const std::string&)> handler) {
    request_handler_ = handler;
}

TCPServer::Statistics TCPServer::getStatistics() const {
    std::lock_guard<std::mutex> lock(stats_mutex_);
    return stats_;
}

