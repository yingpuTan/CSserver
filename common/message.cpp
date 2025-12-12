#include "message.h"
#include <cstring>
#include <sstream>
#include <stdexcept>

std::string Message::serialize() const {
    std::string result;
    result.resize(HEADER_SIZE + header.length);
    
    // 复制消息头
    std::memcpy(&result[0], &header, HEADER_SIZE);
    
    // 复制消息体
    if (header.length > 0 && !body.empty()) {
        std::memcpy(&result[HEADER_SIZE], body.data(), header.length);
    }
    
    return result;
}

Message Message::deserialize(const char* data, size_t size) {
    Message msg;
    
    if (size < HEADER_SIZE) {
        throw std::runtime_error("消息数据太小，无法解析消息头");
    }
    
    // 解析消息头
    std::memcpy(&msg.header, data, HEADER_SIZE);
    
    // 验证魔数
    if (msg.header.magic != MESSAGE_MAGIC) {
        throw std::runtime_error("消息魔数不匹配");
    }
    
    // 验证消息体长度
    if (size < HEADER_SIZE + msg.header.length) {
        throw std::runtime_error("消息数据不完整");
    }
    
    // 解析消息体
    if (msg.header.length > 0) {
        msg.body.assign(data + HEADER_SIZE, msg.header.length);
    }
    
    return msg;
}

