#ifndef MESSAGE_H
#define MESSAGE_H

#include <cstdint>
#include <string>
#include <chrono>

// 消息类型
enum class MessageType : uint8_t {
    REQUEST = 0x01,
    RESPONSE = 0x02
};

// 消息头结构（固定大小）
struct MessageHeader {
    uint32_t magic;          // 魔数，用于验证消息
    MessageType type;        // 消息类型
    uint32_t sequence;       // 序列号，用于匹配请求和响应
    uint32_t length;         // 消息体长度
    uint64_t timestamp;      // 时间戳（微秒）
};

// 消息结构
struct Message {
    MessageHeader header;
    std::string body;
    
    // 序列化
    std::string serialize() const;
    
    // 反序列化
    static Message deserialize(const char* data, size_t size);
};

// 请求记录
struct RequestRecord {
    uint32_t sequence;
    std::chrono::steady_clock::time_point send_time;
    std::chrono::steady_clock::time_point recv_time;
    bool completed;
    int64_t duration_ms;  // 耗时（毫秒）
    std::string error_reason;  // 错误原因（超时、断连等）
};

// 连接状态
enum class ConnectionStatus {
    CONNECTED,
    DISCONNECTED,
    TIMEOUT,
    ERROR
};

// 常量定义
constexpr uint32_t MESSAGE_MAGIC = 0xABCDEF00;
constexpr size_t HEADER_SIZE = sizeof(MessageHeader);
constexpr int DEFAULT_TIMEOUT_MS = 5000;  // 默认超时5秒

#endif // MESSAGE_H

