# TCP长连接客户端和服务端

这是一个支持TCP长连接的异步客户端和服务端实现，具有完整的请求/响应时间记录、超时检测和断连原因记录功能。

## 功能特性

### 服务端
- ✅ 支持配置IP地址和端口
- ✅ 异步处理请求和响应
- ✅ 记录请求接收时间和响应发送时间
- ✅ 计算并记录处理耗时
- ✅ 支持多客户端并发连接
- ✅ 统计连接数和请求数

### 客户端
- ✅ 支持配置发送频率（每秒请求数）
- ✅ 异步发送请求和接收响应
- ✅ 记录请求发送时间和响应接收时间
- ✅ 计算并记录请求耗时
- ✅ 检测并记录请求超时
- ✅ 检测并记录断连原因
- ✅ 完整的统计信息

## 编译

### 使用CMake（推荐）

```bash
mkdir build
cd build
cmake ..
cmake --build .
```

### Windows (Visual Studio)

```bash
mkdir build
cd build
cmake .. -G "Visual Studio 16 2019"
cmake --build . --config Release
```

### Linux/Mac

```bash
mkdir build
cd build
cmake ..
make
```

编译完成后，可执行文件位于：
- `build/tcp_server` (Linux/Mac) 或 `build/Release/tcp_server.exe` (Windows)
- `build/tcp_client` (Linux/Mac) 或 `build/Release/tcp_client.exe` (Windows)

## 配置文件

项目使用配置文件来设置参数。配置文件采用简单的 `key=value` 格式，支持注释（以 `#` 或 `;` 开头）。

### 服务端配置文件 (server.conf)

```ini
# TCP服务器配置文件
# 格式: key=value
# 以#或;开头的行为注释

# 服务器绑定的IP地址
# 0.0.0.0 表示监听所有网络接口
# 127.0.0.1 表示只监听本地回环接口
ip=0.0.0.0

# 服务器监听端口
port=8888
```

### 客户端配置文件 (client.conf)

```ini
# TCP客户端配置文件
# 格式: key=value
# 以#或;开头的行为注释

# 服务器IP地址
server_ip=127.0.0.1

# 服务器端口
server_port=8888

# 发送频率（每秒请求数）
send_frequency=1.0

# 请求数量
request_count=10

# 请求超时时间（毫秒）
timeout_ms=5000
```

## 使用方法

### 启动服务端

```bash
# 使用默认配置文件 server.conf
./tcp_server

# 指定配置文件路径
./tcp_server /path/to/server.conf
```

配置文件参数说明：
- `ip`: 绑定的IP地址（默认：0.0.0.0，表示监听所有网络接口）
- `port`: 端口号（默认：8888）

### 启动客户端

```bash
# 使用默认配置文件 client.conf
./tcp_client

# 指定配置文件路径
./tcp_client /path/to/client.conf
```

配置文件参数说明：
- `server_ip`: 服务器IP地址（默认：127.0.0.1）
- `server_port`: 服务器端口（默认：8888）
- `send_frequency`: 发送频率，每秒请求数（默认：1.0）
- `request_count`: 请求数量（默认：10）
- `timeout_ms`: 请求超时时间，单位毫秒（默认：5000）

## 示例

### 示例1：基本使用

1. 编辑 `server.conf`，设置服务端配置：
```ini
ip=127.0.0.1
port=8888
```

2. 编辑 `client.conf`，设置客户端配置：
```ini
server_ip=127.0.0.1
server_port=8888
send_frequency=2.0
request_count=5
```

3. 终端1 - 启动服务端：
```bash
./tcp_server
```

4. 终端2 - 启动客户端：
```bash
./tcp_client
```

这将：
- 服务端监听 127.0.0.1:8888
- 客户端以每秒2个请求的频率发送5个请求

### 示例2：高频测试

编辑 `client.conf`：
```ini
server_ip=127.0.0.1
server_port=8888
send_frequency=10.0
request_count=100
```

然后运行：
```bash
./tcp_client
```

## 输出说明

### 服务端输出

- `[请求]` - 记录接收到的请求信息，包括客户端信息、序列号、接收时间、网络延迟和消息体
- `[响应]` - 记录发送的响应信息，包括客户端信息、序列号、发送时间、处理耗时和状态
- 每10秒输出一次统计信息

### 客户端输出

- `[发送请求]` - 记录发送的请求信息，包括序列号、发送时间和消息体
- `[收到响应]` - 记录接收到的响应信息，包括序列号、接收时间和消息体
- `[请求完成]` - 记录请求完成信息，包括序列号、耗时和错误信息（如果有）
- `[请求超时]` - 记录超时的请求信息
- 最后输出统计信息和所有请求的详细记录

## 技术实现

### 消息格式

- **消息头**：固定大小，包含魔数、消息类型、序列号、消息体长度和时间戳
- **消息体**：可变长度，包含实际数据

### 异步处理

- 服务端：每个客户端连接使用独立线程处理，请求处理在独立线程中异步执行
- 客户端：接收响应在独立线程中处理，超时检测在独立线程中执行

### 时间记录

- 使用 `std::chrono::steady_clock` 记录时间，确保时间戳的准确性
- 记录请求发送时间、接收时间、响应发送时间等
- 计算网络延迟和处理耗时

### 超时和错误处理

- 客户端支持请求超时检测（默认5秒）
- 记录连接断开原因（服务器断开、网络错误等）
- 记录发送失败、接收错误等异常情况

## 项目结构

```
.
├── CMakeLists.txt          # CMake构建文件
├── README.md               # 本文档
├── server.conf             # 服务端配置文件（示例）
├── client.conf             # 客户端配置文件（示例）
├── common/                 # 公共代码
│   ├── message.h          # 消息格式定义
│   ├── message.cpp        # 消息序列化/反序列化
│   ├── config.h           # 配置解析器头文件
│   └── config.cpp         # 配置解析器实现
├── server/                 # 服务端代码
│   ├── tcp_server.h       # 服务端头文件
│   ├── tcp_server.cpp     # 服务端实现
│   └── main.cpp           # 服务端主程序
└── client/                 # 客户端代码
    ├── tcp_client.h       # 客户端头文件
    ├── tcp_client.cpp     # 客户端实现
    └── main.cpp           # 客户端主程序
```

## 注意事项

1. **Windows平台**：需要链接 `ws2_32.lib` 库（已在CMakeLists.txt中配置）
2. **配置文件**：如果配置文件不存在，程序会使用默认值并继续运行
3. **配置文件路径**：可以通过命令行参数指定配置文件路径，如果不指定则使用默认文件名（server.conf 或 client.conf）
4. **端口占用**：确保配置文件中指定的端口未被其他程序占用
5. **防火墙**：如果跨机器测试，需要确保防火墙允许相应端口的通信
6. **超时设置**：客户端默认超时为5秒，可以在配置文件中调整
7. **发送频率**：过高的发送频率可能导致服务器处理不过来，建议根据实际情况在配置文件中调整

## 许可证

本项目仅供学习和参考使用。

