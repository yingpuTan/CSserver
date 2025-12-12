#include "tcp_server.h"
#include "../common/config.h"
#include <iostream>
#include <string>
#include <thread>
#include <chrono>

int main(int argc, char* argv[]) {
    // 配置文件路径（可通过命令行参数指定）
    std::string config_file = "server.conf";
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
    std::string ip = config.getString("ip", "0.0.0.0");
    uint16_t port = config.getUInt16("port", 8888);
    
    std::cout << "启动TCP服务器..." << std::endl;
    std::cout << "配置文件: " << config_file << std::endl;
    std::cout << "IP: " << ip << ", 端口: " << port << std::endl;
    
    TCPServer server(ip, port);
    
    // 设置自定义请求处理器
    server.setRequestHandler([](const Message& msg, const std::string& client_info) -> std::string {
        // 模拟处理时间
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        return "服务器响应: " + msg.body;
    });
    
    if (!server.start()) {
        std::cerr << "服务器启动失败" << std::endl;
        return 1;
    }
    
    // 运行服务器，直到用户按Ctrl+C
    std::cout << "服务器运行中，按Ctrl+C停止..." << std::endl;
    
    while (true) {
        std::this_thread::sleep_for(std::chrono::seconds(10));
        
        // 每10秒打印一次统计信息
        auto stats = server.getStatistics();
        std::cout << "\n=== 服务器统计信息 ===" << std::endl;
        std::cout << "总请求数: " << stats.total_requests << std::endl;
        std::cout << "总响应数: " << stats.total_responses << std::endl;
        std::cout << "活跃连接数: " << stats.active_connections << std::endl;
        std::cout << "总连接数: " << stats.total_connections << std::endl;
        std::cout << "====================\n" << std::endl;
    }
    
    server.stop();
    return 0;
}

