#include "LogSink.h"

void LogSink::Push(const std::string& line)
{
    std::lock_guard<std::mutex> lk(mtx);
    queue.push_back(line);
    if (queue.size() > 1000) queue.pop_front();
}

bool LogSink::Pop(std::string& line)
{
    std::lock_guard<std::mutex> lk(mtx);
    if (queue.empty()) return false;
    line = queue.front();
    queue.pop_front();
    return true;
}
