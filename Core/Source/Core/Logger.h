#ifndef LOGGER_H
#define LOGGER_H

#include <string>
#include <vector>
#include <mutex>
#include <sstream>
#include <fstream>

enum class LogLevel {
    Trace = 0, Info, Warn, Error, Fatal
};

struct LogMessage {
    LogLevel level;
    std::string message;
    std::string timeStr;
};

class Logger {
public:
    static void Init();
    static void Shutdown();
    static void Log(LogLevel level, const std::string& message);

    static std::vector<LogMessage> GetMessages();
    static void Clear();

private:
    static std::vector<LogMessage> s_Messages;
    static std::mutex s_Mutex;
    static std::ofstream s_LogFile;
};

// Stream helper class so we can use << operators just like std::cout!
class LogStream {
public:
    LogStream(LogLevel level) : m_Level(level) {}
    ~LogStream() {
        Logger::Log(m_Level, m_Stream.str());
    }

    template<typename T>
    LogStream& operator<<(const T& value) {
        m_Stream << value;
        return *this;
    }

private:
    LogLevel m_Level;
    std::stringstream m_Stream;
};

// Use these macros everywhere in your engine!
#define MANGO_CORE_TRACE LogStream(LogLevel::Trace)
#define MANGO_CORE_INFO  LogStream(LogLevel::Info)
#define MANGO_CORE_WARN  LogStream(LogLevel::Warn)
#define MANGO_CORE_ERROR LogStream(LogLevel::Error)
#define MANGO_CORE_FATAL LogStream(LogLevel::Fatal)

#endif // LOGGER_H