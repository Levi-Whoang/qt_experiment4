# 实验4：基于 Qt 多线程/线程池的多用户聊天室

- **姓名**：李伟煌
- **学号**：2024414290417
- **班级**：软件工程4班

## 项目结构

```text
experiment4/
├── CMakeLists.txt          # 顶层多子项目（ChatServer + ChatClient + tests）
├── ChatServer/             # 服务器端（QTcpServer + QThreadPool + QSemaphore）
│   ├── chatserver.h/.cpp   # 连接调度、信号量并发限流、JSON 路由、群聊广播与私聊中转
│   ├── serverworker.h/.cpp # 工作线程会话处理（QTcpSocket 所属工作线程、防粘包拆包）
│   └── mainwindow.*        # 服务器状态监控、在线用户列表、时间戳日志界面
├── ChatClient/             # 客户端（QTcpSocket + 堆栈双页 UI）
│   ├── chatclient.h/.cpp   # 异步 TCP 收发、5 秒连接超时检测、断线与异常提示
│   └── mainwindow.*        # 登录页/聊天页、在线成员列表（* 标记自己）、双击私聊
└── tests/
    └── main.cpp            # 6 类多客户端并发与异常场景自动化测试
```

## 多线程与同步设计说明

1. **对象线程归属**：
   - `MainWindow` 与 `ChatServer` 归属主线程（GUI 线程），负责监听连接、维护用户路由表和更新界面。
   - `ChatServer::incomingConnection()` 接管 `socketDescriptor` 后，提交 `ClientSessionTask`（继承 `QRunnable`）至 `QThreadPool` 线程池。
   - 每个 `ServerWorker` 及其内部的 `QTcpSocket` 均在线程池工作线程栈上创建，归属该工作线程，运行独立 `QEventLoop`，避免主线程阻塞或跨线程直接操作 Socket。
2. **线程同步与并发控制**：
   - 使用 `QSemaphore`（上限 32）控制最大并发客户端数量，防止连接风暴耗尽资源。
   - 使用 `QMutex` 保护在线会话表 `m_clients`，确保并发登录、广播、私聊、断线清理无竞态与悬空指针。
   - 所有跨线程数据交互均通过 `Qt::QueuedConnection` 信号槽与 `QMetaObject::invokeMethod` 完成。
3. **TCP 防粘包与拆包**：
   - 双方采用换行符 `\n` 分隔的紧凑 UTF-8 JSON 帧，通过接收缓冲区逐行解析，确保高频连续发送不丢包、不粘包。

## 自动化测试覆盖

运行 `ChatRoomTest` 验证了以下 6 类场景：
1. 3 个客户端同时并发在线，在线用户列表完全一致（本人带 `*` 标记）。
2. 重复昵称登录被服务端安全拒绝，不影响已在线用户。
3. 连续快速发送 20 条群聊广播，所有客户端完整有序接收，无重复无遗漏。
4. 选做私聊功能通过服务器精准中转，仅发送方与目标方可见，离线目标返回错误提示。
5. 客户端主动退出与异常断开（TCP RST）均不导致服务器崩溃，其余客户端列表同步更新。
6. 服务器停止后自动断开所有客户端并回收工作线程，重启后可正常重连通信。
