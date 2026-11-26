#include "platform/audio/music_player.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <string>
#include <system_error>
#include <thread>

namespace smashset::platform {

namespace {

constexpr wchar_t kMciAlias[] = L"smashset_bgm";

class Win32MidiMusicPlayer final : public IMusicPlayer {
public:
    Win32MidiMusicPlayer() : worker_(&Win32MidiMusicPlayer::worker_main, this) {}

    ~Win32MidiMusicPlayer() override {
        {
            std::lock_guard lock(mutex_);
            shutdown_ = true;
            pending_.reset();
        }
        cv_.notify_one();
        if (worker_.joinable()) {
            worker_.join();
        }
    }

    bool play(const std::filesystem::path& path, bool loop) override {
        std::error_code ec;
        std::filesystem::path abs_path = std::filesystem::weakly_canonical(path, ec);
        if (ec || abs_path.empty()) {
            abs_path = std::filesystem::absolute(path, ec);
        }
        if (ec || abs_path.empty() || !std::filesystem::exists(abs_path, ec)) {
            return false;
        }

        {
            std::lock_guard lock(mutex_);
            pending_ = Command{CommandType::Play, std::move(abs_path), loop};
        }
        playing_.store(true, std::memory_order_relaxed);
        cv_.notify_one();
        return true;
    }

    void stop() override {
        {
            std::lock_guard lock(mutex_);
            pending_ = Command{CommandType::Stop, {}, false};
        }
        playing_.store(false, std::memory_order_relaxed);
        cv_.notify_one();
    }

    void pause() override {
        {
            std::lock_guard lock(mutex_);
            pending_ = Command{CommandType::Pause, {}, false};
        }
        cv_.notify_one();
    }

    void resume() override {
        {
            std::lock_guard lock(mutex_);
            pending_ = Command{CommandType::Resume, {}, false};
        }
        cv_.notify_one();
    }

    void update() override {
        // Loop checks run off-thread inside worker_main so main rendering never stalls on MCI.
    }

    [[nodiscard]] bool is_playing() const noexcept override {
        return playing_.load(std::memory_order_relaxed);
    }

    [[nodiscard]] std::string_view name() const noexcept override { return "Win32MidiMusicPlayer"; }

private:
    enum class CommandType : std::uint8_t {
        Play,
        Stop,
        Pause,
        Resume,
    };

    struct Command {
        CommandType type = CommandType::Stop;
        std::filesystem::path path;
        bool loop = false;
    };

    void worker_main() {
        while (true) {
            std::optional<Command> cmd;
            bool poll_loop = false;
            {
                std::unique_lock lock(mutex_);
                if (!pending_.has_value() && !shutdown_) {
                    if (opened_ && worker_playing_ && !worker_paused_ && loop_) {
                        cv_.wait_for(lock, std::chrono::milliseconds(250), [&] {
                            return shutdown_ || pending_.has_value();
                        });
                    } else {
                        cv_.wait(lock, [&] { return shutdown_ || pending_.has_value(); });
                    }
                }

                if (shutdown_) {
                    close_mci();
                    return;
                }

                if (pending_.has_value()) {
                    cmd = std::move(pending_);
                    pending_.reset();
                } else {
                    poll_loop = (opened_ && worker_playing_ && !worker_paused_ && loop_);
                }
            }

            if (cmd.has_value()) {
                execute_command(*cmd);
            } else if (poll_loop) {
                poll_loop_status();
            }
        }
    }

    void close_mci() noexcept {
        if (opened_) {
            const std::wstring stop_cmd = std::wstring(L"stop ") + kMciAlias;
            const std::wstring close_cmd = std::wstring(L"close ") + kMciAlias;
            mciSendStringW(stop_cmd.c_str(), nullptr, 0, nullptr);
            mciSendStringW(close_cmd.c_str(), nullptr, 0, nullptr);
            opened_ = false;
        }
        worker_playing_ = false;
        worker_paused_ = false;
        loop_ = false;
    }

    void execute_command(const Command& cmd) {
        switch (cmd.type) {
            case CommandType::Stop:
                close_mci();
                playing_.store(false, std::memory_order_relaxed);
                break;

            case CommandType::Play: {
                close_mci();
                const std::wstring open_cmd =
                    L"open \"" + cmd.path.wstring() + L"\" type sequencer alias " + kMciAlias;
                if (mciSendStringW(open_cmd.c_str(), nullptr, 0, nullptr) != 0) {
                    playing_.store(false, std::memory_order_relaxed);
                    break;
                }
                opened_ = true;
                loop_ = cmd.loop;

                const std::wstring play_cmd = std::wstring(L"play ") + kMciAlias;
                if (mciSendStringW(play_cmd.c_str(), nullptr, 0, nullptr) != 0) {
                    close_mci();
                    playing_.store(false, std::memory_order_relaxed);
                    break;
                }
                worker_playing_ = true;
                worker_paused_ = false;
                playing_.store(true, std::memory_order_relaxed);
                break;
            }

            case CommandType::Pause:
                if (opened_ && worker_playing_ && !worker_paused_) {
                    const std::wstring pause_cmd = std::wstring(L"pause ") + kMciAlias;
                    if (mciSendStringW(pause_cmd.c_str(), nullptr, 0, nullptr) == 0) {
                        worker_paused_ = true;
                    }
                }
                break;

            case CommandType::Resume:
                if (opened_ && worker_playing_ && worker_paused_) {
                    const std::wstring resume_cmd = std::wstring(L"resume ") + kMciAlias;
                    if (mciSendStringW(resume_cmd.c_str(), nullptr, 0, nullptr) == 0) {
                        worker_paused_ = false;
                    }
                }
                break;
        }
    }

    void poll_loop_status() {
        wchar_t mode_buf[64] = {};
        const std::wstring status_cmd = std::wstring(L"status ") + kMciAlias + L" mode";
        if (mciSendStringW(status_cmd.c_str(), mode_buf, 64, nullptr) != 0) {
            return;
        }
        if (std::wstring_view(mode_buf) == L"stopped") {
            const std::wstring replay_cmd = std::wstring(L"play ") + kMciAlias + L" from 0";
            if (mciSendStringW(replay_cmd.c_str(), nullptr, 0, nullptr) != 0) {
                worker_playing_ = false;
                playing_.store(false, std::memory_order_relaxed);
            }
        }
    }

    // Worker-thread-only MCI state:
    bool opened_ = false;
    bool worker_playing_ = false;
    bool worker_paused_ = false;
    bool loop_ = false;

    // Shared synchronization state:
    std::mutex mutex_;
    std::condition_variable cv_;
    std::optional<Command> pending_;
    bool shutdown_ = false;
    std::atomic<bool> playing_{false};
    std::thread worker_;
};

}  // namespace

std::unique_ptr<IMusicPlayer> create_platform_music_player() {
    return std::make_unique<Win32MidiMusicPlayer>();
}

}  // namespace smashset::platform
