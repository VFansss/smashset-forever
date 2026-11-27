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
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <system_error>
#include <thread>
#include <unordered_map>
#include <vector>

namespace smashset::platform {

namespace {

[[nodiscard]] std::optional<std::filesystem::path> canonicalize_existing(
    const std::filesystem::path& path) {
    std::error_code ec;
    std::filesystem::path abs_path = std::filesystem::weakly_canonical(path, ec);
    if (ec || abs_path.empty()) {
        ec.clear();
        abs_path = std::filesystem::absolute(path, ec);
    }
    if (ec || abs_path.empty() || !std::filesystem::exists(abs_path, ec)) {
        return std::nullopt;
    }
    return abs_path;
}

class Win32MidiMusicPlayer final : public IMusicPlayer {
public:
    Win32MidiMusicPlayer() : worker_(&Win32MidiMusicPlayer::worker_main, this) {}

    ~Win32MidiMusicPlayer() override {
        {
            std::lock_guard lock(mutex_);
            shutdown_ = true;
            pending_.reset();
            preload_queue_.clear();
        }
        cv_.notify_one();
        if (worker_.joinable()) {
            worker_.join();
        }
    }

    void preload(const std::filesystem::path& path) override {
        auto abs_path = canonicalize_existing(path);
        if (!abs_path.has_value()) {
            return;
        }
        {
            std::lock_guard lock(mutex_);
            preload_queue_.push_back(std::move(*abs_path));
        }
        cv_.notify_one();
    }

    bool play(const std::filesystem::path& path, bool loop) override {
        auto abs_path = canonicalize_existing(path);
        if (!abs_path.has_value()) {
            return false;
        }

        {
            std::lock_guard lock(mutex_);
            pending_ = Command{CommandType::Play, std::move(*abs_path), loop};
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
            std::optional<std::filesystem::path> preload_path;
            bool poll_loop = false;
            {
                std::unique_lock lock(mutex_);
                if (!pending_.has_value() && preload_queue_.empty() && !shutdown_) {
                    if (!active_alias_.empty() && worker_playing_ && !worker_paused_ && loop_) {
                        cv_.wait_for(lock, std::chrono::milliseconds(250), [&] {
                            return shutdown_ || pending_.has_value() || !preload_queue_.empty();
                        });
                    } else {
                        cv_.wait(lock, [&] {
                            return shutdown_ || pending_.has_value() || !preload_queue_.empty();
                        });
                    }
                }

                if (shutdown_) {
                    close_all_mci();
                    return;
                }

                if (pending_.has_value()) {
                    cmd = std::move(pending_);
                    pending_.reset();
                } else if (!preload_queue_.empty()) {
                    preload_path = std::move(preload_queue_.front());
                    preload_queue_.pop_front();
                } else {
                    poll_loop = (!active_alias_.empty() && worker_playing_ && !worker_paused_ &&
                                 loop_);
                }
            }

            if (cmd.has_value()) {
                execute_command(*cmd);
            } else if (preload_path.has_value()) {
                (void)ensure_opened(*preload_path);
            } else if (poll_loop) {
                poll_loop_status();
            }
        }
    }

    void stop_active() noexcept {
        if (!active_alias_.empty()) {
            const std::wstring stop_cmd = L"stop " + active_alias_;
            mciSendStringW(stop_cmd.c_str(), nullptr, 0, nullptr);
            active_alias_.clear();
        }
        worker_playing_ = false;
        worker_paused_ = false;
        loop_ = false;
    }

    void close_inactive_aliases() noexcept {
        std::vector<std::wstring> to_erase;
        for (const auto& [key, alias] : cached_aliases_) {
            if (alias == active_alias_) {
                continue;
            }
            const std::wstring stop_cmd = L"stop " + alias;
            const std::wstring close_cmd = L"close " + alias;
            mciSendStringW(stop_cmd.c_str(), nullptr, 0, nullptr);
            mciSendStringW(close_cmd.c_str(), nullptr, 0, nullptr);
            to_erase.push_back(key);
        }
        for (const auto& key : to_erase) {
            cached_aliases_.erase(key);
        }
    }

    void close_all_mci() noexcept {
        stop_active();
        for (const auto& [key, alias] : cached_aliases_) {
            (void)key;
            const std::wstring stop_cmd = L"stop " + alias;
            const std::wstring close_cmd = L"close " + alias;
            mciSendStringW(stop_cmd.c_str(), nullptr, 0, nullptr);
            mciSendStringW(close_cmd.c_str(), nullptr, 0, nullptr);
        }
        cached_aliases_.clear();
    }

    [[nodiscard]] std::wstring ensure_opened(const std::filesystem::path& path) {
        const std::wstring key = path.wstring();
        if (const auto it = cached_aliases_.find(key); it != cached_aliases_.end()) {
            return it->second;
        }

        const std::wstring alias = L"smashset_bgm_" + std::to_wstring(next_alias_id_++);
        const std::wstring open_cmd = L"open \"" + key + L"\" type sequencer alias " + alias;
        if (mciSendStringW(open_cmd.c_str(), nullptr, 0, nullptr) != 0) {
            // Fallback in case the system sequencer driver caps concurrent open aliases.
            if (!cached_aliases_.empty()) {
                close_inactive_aliases();
                if (mciSendStringW(open_cmd.c_str(), nullptr, 0, nullptr) == 0) {
                    cached_aliases_.emplace(key, alias);
                    return alias;
                }
            }
            return {};
        }
        cached_aliases_.emplace(key, alias);
        return alias;
    }

    void execute_command(const Command& cmd) {
        switch (cmd.type) {
            case CommandType::Stop:
                stop_active();
                playing_.store(false, std::memory_order_relaxed);
                break;

            case CommandType::Play: {
                stop_active();
                const std::wstring alias = ensure_opened(cmd.path);
                if (alias.empty()) {
                    playing_.store(false, std::memory_order_relaxed);
                    break;
                }
                const std::wstring play_cmd = L"play " + alias + L" from 0";
                if (mciSendStringW(play_cmd.c_str(), nullptr, 0, nullptr) != 0) {
                    // Retry once with a fresh open in case the cached device was invalidated.
                    const std::wstring close_cmd = L"close " + alias;
                    mciSendStringW(close_cmd.c_str(), nullptr, 0, nullptr);
                    cached_aliases_.erase(cmd.path.wstring());
                    const std::wstring fresh_alias = ensure_opened(cmd.path);
                    const std::wstring retry_cmd = L"play " + fresh_alias + L" from 0";
                    if (fresh_alias.empty() ||
                        mciSendStringW(retry_cmd.c_str(), nullptr, 0, nullptr) != 0) {
                        playing_.store(false, std::memory_order_relaxed);
                        break;
                    }
                    active_alias_ = fresh_alias;
                } else {
                    active_alias_ = alias;
                }
                loop_ = cmd.loop;
                worker_playing_ = true;
                worker_paused_ = false;
                playing_.store(true, std::memory_order_relaxed);
                break;
            }

            case CommandType::Pause:
                if (!active_alias_.empty() && worker_playing_ && !worker_paused_) {
                    const std::wstring pause_cmd = L"pause " + active_alias_;
                    if (mciSendStringW(pause_cmd.c_str(), nullptr, 0, nullptr) == 0) {
                        worker_paused_ = true;
                    }
                }
                break;

            case CommandType::Resume:
                if (!active_alias_.empty() && worker_playing_ && worker_paused_) {
                    const std::wstring resume_cmd = L"resume " + active_alias_;
                    if (mciSendStringW(resume_cmd.c_str(), nullptr, 0, nullptr) == 0) {
                        worker_paused_ = false;
                    }
                }
                break;
        }
    }

    void poll_loop_status() {
        if (active_alias_.empty()) {
            return;
        }
        wchar_t mode_buf[64] = {};
        const std::wstring status_cmd = L"status " + active_alias_ + L" mode";
        if (mciSendStringW(status_cmd.c_str(), mode_buf, 64, nullptr) != 0) {
            return;
        }
        if (std::wstring_view(mode_buf) == L"stopped") {
            const std::wstring replay_cmd = L"play " + active_alias_ + L" from 0";
            if (mciSendStringW(replay_cmd.c_str(), nullptr, 0, nullptr) != 0) {
                worker_playing_ = false;
                playing_.store(false, std::memory_order_relaxed);
            }
        }
    }

    // Worker-thread-only MCI state:
    std::unordered_map<std::wstring, std::wstring> cached_aliases_;
    std::wstring active_alias_;
    std::size_t next_alias_id_ = 0;
    bool worker_playing_ = false;
    bool worker_paused_ = false;
    bool loop_ = false;

    // Shared synchronization state:
    std::mutex mutex_;
    std::condition_variable cv_;
    std::optional<Command> pending_;
    std::deque<std::filesystem::path> preload_queue_;
    bool shutdown_ = false;
    std::atomic<bool> playing_{false};
    std::thread worker_;
};

}  // namespace

std::unique_ptr<IMusicPlayer> create_platform_music_player() {
    return std::make_unique<Win32MidiMusicPlayer>();
}

}  // namespace smashset::platform
