#include "Logger.h"
#include <iostream>
#include <chrono>
#include <iomanip>

std::vector<LogMessage> Logger::s_Messages;
std::mutex Logger::s_Mutex;
std::ofstream Logger::s_LogFile;

void Logger::Init() {
    s_LogFile.open("mango.log", std::ios::out | std::ios::trunc);
    if (!s_LogFile.is_open()) {
        std::cerr << "Failed to open mango.log for writing!" << std::endl;
    }
}

void Logger::Shutdown() {
    if (s_LogFile.is_open()) {
        s_LogFile.close();
    }
}

void Logger::Log(LogLevel level, const std::string& message) {
    std::lock_guard<std::mutex> lock(s_Mutex);

    // Get current time
    auto now = std::chrono::system_clock::now();
    std::time_t now_c = std::chrono::system_clock::to_time_t(now);
    std::tm now_tm;
#if defined(_WIN32)
    localtime_s(&now_tm, &now_c);
#else
    localtime_r(&now_c, &now_tm);
#endif

    std::stringstream timeStr;
    timeStr << std::put_time(&now_tm, "%H:%M:%S");

    LogMessage logMsg = { level, message, timeStr.str() };

    // 1. Save to UI buffer (limit to 1000 messages to save memory)
    s_Messages.push_back(logMsg);
    if (s_Messages.size() > 1000) {
        s_Messages.erase(s_Messages.begin());
    }

    // 2. Format for Console/File
    std::string levelStr = "[INFO] ";
    switch (level) {
        case LogLevel::Trace: levelStr = "[TRACE] "; break;
        case LogLevel::Warn:  levelStr = "[WARN] ";  break;
        case LogLevel::Error: levelStr = "[ERROR] "; break;
        case LogLevel::Fatal: levelStr = "[FATAL] "; break;
        default: break;
    }

    std::string finalOutput = "[" + logMsg.timeStr + "] " + levelStr + message;

    // 3. Print to Standard Console
    std::cout << finalOutput << std::endl;

    // 4. Print to Log File
    if (s_LogFile.is_open()) {
        s_LogFile << finalOutput << "\n";
        s_LogFile.flush();
    }
}

std::vector<LogMessage> Logger::GetMessages() {
    std::lock_guard<std::mutex> lock(s_Mutex);
    return s_Messages; // Return a copy to avoid threading UI bugs
}

void Logger::Clear() {
    std::lock_guard<std::mutex> lock(s_Mutex);
    s_Messages.clear();
}