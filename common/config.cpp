#include "config.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

Config::Config() {
}

Config::~Config() {
}

std::string Config::trim(const std::string& str) const {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return "";
    }
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}

void Config::parseLine(const std::string& line) {
    std::string trimmed = trim(line);
    
    // 跳过空行和注释
    if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';') {
        return;
    }
    
    // 查找等号
    size_t pos = trimmed.find('=');
    if (pos == std::string::npos) {
        return;  // 无效的配置行
    }
    
    std::string key = trim(trimmed.substr(0, pos));
    std::string value = trim(trimmed.substr(pos + 1));
    
    if (!key.empty()) {
        config_map_[key] = value;
    }
}

bool Config::loadFromFile(const std::string& filename) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        return false;
    }
    
    config_map_.clear();
    
    std::string line;
    while (std::getline(file, line)) {
        parseLine(line);
    }
    
    file.close();
    return true;
}

std::string Config::getString(const std::string& key, const std::string& defaultValue) const {
    auto it = config_map_.find(key);
    if (it != config_map_.end()) {
        return it->second;
    }
    return defaultValue;
}

int Config::getInt(const std::string& key, int defaultValue) const {
    auto it = config_map_.find(key);
    if (it != config_map_.end()) {
        try {
            return std::stoi(it->second);
        } catch (const std::exception&) {
            return defaultValue;
        }
    }
    return defaultValue;
}

uint16_t Config::getUInt16(const std::string& key, uint16_t defaultValue) const {
    auto it = config_map_.find(key);
    if (it != config_map_.end()) {
        try {
            int value = std::stoi(it->second);
            if (value >= 0 && value <= 65535) {
                return static_cast<uint16_t>(value);
            }
        } catch (const std::exception&) {
            return defaultValue;
        }
    }
    return defaultValue;
}

double Config::getDouble(const std::string& key, double defaultValue) const {
    auto it = config_map_.find(key);
    if (it != config_map_.end()) {
        try {
            return std::stod(it->second);
        } catch (const std::exception&) {
            return defaultValue;
        }
    }
    return defaultValue;
}

bool Config::getBool(const std::string& key, bool defaultValue) const {
    auto it = config_map_.find(key);
    if (it != config_map_.end()) {
        std::string value = it->second;
        std::transform(value.begin(), value.end(), value.begin(), ::tolower);
        if (value == "true" || value == "1" || value == "yes" || value == "on") {
            return true;
        } else if (value == "false" || value == "0" || value == "no" || value == "off") {
            return false;
        }
    }
    return defaultValue;
}

bool Config::hasKey(const std::string& key) const {
    return config_map_.find(key) != config_map_.end();
}

void Config::setString(const std::string& key, const std::string& value) {
    config_map_[key] = value;
}

bool Config::saveToFile(const std::string& filename) const {
    std::ofstream file(filename);
    if (!file.is_open()) {
        return false;
    }
    
    for (const auto& pair : config_map_) {
        file << pair.first << "=" << pair.second << std::endl;
    }
    
    file.close();
    return true;
}

