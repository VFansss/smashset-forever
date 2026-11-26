#include "platform/audio/music_player.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>

#include <string>
#include <system_error>

namespace smashset::platform {

namespace {

constexpr wchar_t kMciAlias[] = L"smashset_bgm";

class Win32MidiMusicPlayer final : public IMusicPlayer {
public:
    ~Win32MidiMusicPlayer() override { stop(); }

    bool play(const std::filesystem::path& path, bool loop) override {
        stop();

        std::error_code ec;
        std::filesystem::path abs_path = std::filesystem::weakly_canonical(path, ec);
        if (ec || abs_path.empty()) {
            abs_path = std::filesystem::absolute(path, ec);
        }
        if (ec || abs_path.empty()) {
            return false;
        }

        const std::wstring open_cmd =
            L"open \"" + abs_path.wstring() + L"\" type sequencer alias " + kMciAlias;
        if (mciSendStringW(open_cmd.c_str(), nullptr, 0, nullptr) != 0) {
            return false;
        }

        opened_ = true;
        loop_ = loop;

        const std::wstring play_cmd = std::wstring(L"play ") + kMciAlias;
        if (mciSendStringW(play_cmd.c_str(), nullptr, 0, nullptr) != 0) {
            stop();
            return false;
        }

        playing_ = true;
        paused_ = false;
        return true;
    }

    void stop() override {
        if (opened_) {
            const std::wstring stop_cmd = std::wstring(L"stop ") + kMciAlias;
            const std::wstring close_cmd = std::wstring(L"close ") + kMciAlias;
            mciSendStringW(stop_cmd.c_str(), nullptr, 0, nullptr);
            mciSendStringW(close_cmd.c_str(), nullptr, 0, nullptr);
            opened_ = false;
        }
        playing_ = false;
        paused_ = false;
        loop_ = false;
    }

    void pause() override {
        if (opened_ && playing_ && !paused_) {
            const std::wstring pause_cmd = std::wstring(L"pause ") + kMciAlias;
            if (mciSendStringW(pause_cmd.c_str(), nullptr, 0, nullptr) == 0) {
                paused_ = true;
            }
        }
    }

    void resume() override {
        if (opened_ && playing_ && paused_) {
            const std::wstring resume_cmd = std::wstring(L"resume ") + kMciAlias;
            if (mciSendStringW(resume_cmd.c_str(), nullptr, 0, nullptr) == 0) {
                paused_ = false;
            }
        }
    }

    void update() override {
        if (!opened_ || !playing_ || paused_ || !loop_) {
            return;
        }

        wchar_t mode_buf[64] = {};
        const std::wstring status_cmd = std::wstring(L"status ") + kMciAlias + L" mode";
        if (mciSendStringW(status_cmd.c_str(), mode_buf, 64, nullptr) != 0) {
            return;
        }

        if (std::wstring_view(mode_buf) == L"stopped") {
            const std::wstring replay_cmd = std::wstring(L"play ") + kMciAlias + L" from 0";
            if (mciSendStringW(replay_cmd.c_str(), nullptr, 0, nullptr) != 0) {
                playing_ = false;
            }
        }
    }

    [[nodiscard]] bool is_playing() const noexcept override { return playing_; }
    [[nodiscard]] std::string_view name() const noexcept override { return "Win32MidiMusicPlayer"; }

private:
    bool opened_ = false;
    bool playing_ = false;
    bool paused_ = false;
    bool loop_ = false;
};

}  // namespace

std::unique_ptr<IMusicPlayer> create_platform_music_player() {
    return std::make_unique<Win32MidiMusicPlayer>();
}

}  // namespace smashset::platform
