#pragma once

#include <deque>
#include <mutex>
#include <string>

// 线程安全的日志队列：工作线程写入，UI 线程每帧取出。
class LogSink
{
public:
    void Push(const std::string& line);
    bool Pop(std::string& line);

private:
    std::mutex mtx;
    std::deque<std::string> queue;
};
