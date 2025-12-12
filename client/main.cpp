#include "tcp_client.h"
#include "../common/config.h"
#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <ctime>

int main(int argc, char* argv[]) {
    // 配置文件路径（可通过命令行参数指定）
    std::string config_file = "client.conf";
    if (argc >= 2) {
        config_file = argv[1];
    }
    
    // 加载配置文件
    Config config;
    if (!config.loadFromFile(config_file)) {
        std::cerr << "无法加载配置文件: " << config_file << std::endl;
        std::cerr << "使用默认配置..." << std::endl;
    }
    
    // 从配置文件读取参数
    std::string server_ip = config.getString("server_ip", "127.0.0.1");
    uint16_t server_port = config.getUInt16("server_port", 8888);
    double send_frequency = config.getDouble("send_frequency", 1.0);  // 默认每秒1个请求
    int request_count = config.getInt("request_count", 10);  // 默认发送10个请求
    int timeout_ms = config.getInt("timeout_ms", 5000);  // 默认超时5秒
    
    std::cout << "启动TCP客户端..." << std::endl;
    std::cout << "配置文件: " << config_file << std::endl;
    std::cout << "服务器: " << server_ip << ":" << server_port << std::endl;
    std::cout << "发送频率: " << send_frequency << " 请求/秒" << std::endl;
    std::cout << "请求数量: " << request_count << std::endl;
    std::cout << "超时时间: " << timeout_ms << " 毫秒" << std::endl;
    
    TCPClient client(server_ip, server_port);
    client.setSendFrequency(send_frequency);
    
    if (!client.connect()) {
        std::cerr << "连接服务器失败" << std::endl;
        return 1;
    }
    
    // 发送请求
    std::cout << "\n开始发送请求..." << std::endl;
    for (int i = 0; i < request_count; ++i) {
        std::stringstream ss;
        ss << "请求 #" << (i + 1) << " - " << std::put_time(
            std::localtime(&std::time(nullptr)), "%Y-%m-%d %H:%M:%S");
        
        client.sendRequest(ss.str(), timeout_ms);
        
        // 等待发送间隔（sendRequest内部已经处理，这里只是给一点缓冲）
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    
    // 等待所有响应
    std::cout << "\n等待响应..." << std::endl;
    std::this_thread::sleep_for(std::chrono::seconds(10));
    
    // 打印统计信息
    auto stats = client.getStatistics();
    std::cout << "\n=== 客户端统计信息 ===" << std::endl;
    std::cout << "总请求数: " << stats.total_requests << std::endl;
    std::cout << "总响应数: " << stats.total_responses << std::endl;
    std::cout << "超时请求数: " << stats.timeout_requests << std::endl;
    std::cout << "失败请求数: " << stats.failed_requests << std::endl;
    std::cout << "连接错误数: " << stats.connection_errors << std::endl;
    std::cout << "====================\n" << std::endl;
    
    // 打印请求记录详情
    auto records = client.getRequestRecords();
    std::cout << "\n=== 请求记录详情 ===" << std::endl;
    for (const auto& pair : records) {
        const auto& record = pair.second;
        std::cout << "序列号: " << record.sequence
                  << " | 耗时: " << record.duration_ms << "ms"
                  << " | 状态: " << (record.completed ? "完成" : "未完成");
        if (!record.error_reason.empty()) {
            std::cout << " | 错误: " << record.error_reason;
        }
        std::cout << std::endl;
    }
    std::cout << "====================\n" << std::endl;
    
    client.disconnect();
    return 0;
}

