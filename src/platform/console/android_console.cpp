#include "platform/console/console.hpp"

#include <android/log.h>

#include <iostream>
#include <streambuf>
#include <string>

namespace smashset::platform {
namespace {

/// Line-buffered stream buffer that forwards each complete line to logcat (tag "SmashSet"), so the
/// engine's `[smashset] ...` std::cout diagnostics show up in `adb logcat -s SmashSet`.
class LogcatStreamBuf final : public std::streambuf {
public:
    explicit LogcatStreamBuf(android_LogPriority priority) noexcept : priority_(priority) {}

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof())) {
            return traits_type::not_eof(ch);
        }
        const char c = traits_type::to_char_type(ch);
        if (c == '\n') {
            flush_line();
        } else {
            line_.push_back(c);
            if (line_.size() >= kMaxLine) {
                flush_line();
            }
        }
        return ch;
    }

    int sync() override {
        if (!line_.empty()) {
            flush_line();
        }
        return 0;
    }

private:
    static constexpr std::size_t kMaxLine = 1000;

    void flush_line() {
        __android_log_write(priority_, "SmashSet", line_.c_str());
        line_.clear();
    }

    android_LogPriority priority_;
    std::string line_;
};

}  // namespace

void setup_console(bool /*force_new*/) noexcept {
    static LogcatStreamBuf out_buf(ANDROID_LOG_INFO);
    static LogcatStreamBuf err_buf(ANDROID_LOG_WARN);
    std::cout.rdbuf(&out_buf);
    std::cerr.rdbuf(&err_buf);
}

}  // namespace smashset::platform
