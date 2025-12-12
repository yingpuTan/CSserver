#ifndef CONFIG_H
#define CONFIG_H

#include <string>
#include <map>
#include <stdexcept>

// 配置解析器
class Config {
public:
    Config();
    ~Config();
    
    // 从文件加载配置
    bool loadFromFile(const std::string& filename);
    
    // 获取字符串值
    std::string getString(const std::string& key, const std::string& defaultValue = "") const;
    
    // 获取整数值
    int getInt(const std::string& key, int defaultValue = 0) const;
    
    // 获取无符号短整数值（用于端口）
    uint16_t getUInt16(const std::string& key, uint16_t defaultValue = 0) const;
    
    // 获取双精度浮点数值
    double getDouble(const std::string& key, double defaultValue = 0.0) const;
    
    // 获取布尔值
    bool getBool(const std::string& key, bool defaultValue = false) const;
    
    // 检查键是否存在
    bool hasKey(const std::string& key) const;
    
    // 设置值
    void setString(const std::string& key, const std::string& value);
    
    // 保存到文件
    bool saveToFile(const std::string& filename) const;
    
private:
    std::map<std::string, std::string> config_map_;
    
    // 去除字符串首尾空白
    std::string trim(const std::string& str) const;
    
    // 解析配置行
    void parseLine(const std::string& line);
};

#endif // CONFIG_H

