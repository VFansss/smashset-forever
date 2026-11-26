#include "game/scenes.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace smashset {

namespace {

constexpr Color32 kColorKeyBlack{0, 0, 0, 255};
constexpr std::size_t kTitleBgIndex = 2;

void push_mode_ranking_lines(MessageLog& log, const ModeRanking& stats) {
    char buf[64]{};
    std::snprintf(buf, sizeof(buf), "  MAX STAGE [%8d]", stats.max_stage);
    log.push_line(buf, TextColor::White);
    std::snprintf(buf, sizeof(buf), "  MAX SCORE [%8d]", stats.max_score);
    log.push_line(buf, TextColor::White);
    std::snprintf(buf, sizeof(buf), "  MAX SPEED [%8d]", stats.max_speed);
    log.push_line(buf, TextColor::White);
    if (stats.cleared) {
        log.push_line("  <CLEAR!>", TextColor::White);
    } else {
        log.push_blank_lines(1);
    }
}

}  // namespace

std::uint32_t MenuSession::next_random() noexcept {
    // Deterministic Xorshift32 PRNG for cross-platform replay reproducibility.
    std::uint32_t x = rng_state_;
    x ^= x << 13U;
    x ^= x >> 17U;
    x ^= x << 5U;
    rng_state_ = x;
    return x;
}

void MenuSession::init(const MenuAssets& assets,
                       const GameData& game_data,
                       std::uint32_t rng_seed,
                       std::vector<AudioCommand>& audio_out) {
    last_action_ = MenuAction::None;
    quit_requested_ = false;
    saved_window_rect_ = WindowRect{320, 240, 0, 0};
    active_music_.reset();
    rng_state_ = (rng_seed == 0U) ? 0x534D5348U : rng_seed;

    enter_title(assets, game_data, audio_out);
}

void MenuSession::ensure_music(MusicTrack track,
                               const GameData& game_data,
                               std::vector<AudioCommand>& audio_out) {
    if (!game_data.bgm_enabled) {
        if (active_music_.has_value()) {
            audio_out.push_back(AudioCommand::stop_music());
            active_music_.reset();
        }
        return;
    }
    if (active_music_ == track) {
        return;
    }
    if (active_music_.has_value()) {
        audio_out.push_back(AudioCommand::stop_music());
    }
    audio_out.push_back(AudioCommand::play_music(track, true));
    active_music_ = track;
}

void MenuSession::enter_title(const MenuAssets& assets,
                              const GameData& game_data,
                              std::vector<AudioCommand>& audio_out) {
    scene_ = SceneId::Title;
    const auto dir = static_cast<std::uint8_t>(next_random() % 4U);
    bg_.reset(assets.resolve_bg_tile(kTitleBgIndex), dir);

    log_.clear();
    std::vector<MenuItem> items{
        MenuItem{"PLAY", 0, false},
        MenuItem{"VS", 0, false},
        MenuItem{"KEY CONF", 0, false},
        MenuItem{"OPTION", 0, false},
        MenuItem{"EXIT", 0, false},
    };
    menu_.configure(320, 240, saved_window_rect_, std::move(items));
    push_title_description(menu_.cursor());
    ensure_music(MusicTrack::Title, game_data, audio_out);
}

void MenuSession::enter_play_mode_select(const MenuAssets& assets,
                                         const GameData& game_data,
                                         const RankingData& ranking,
                                         std::vector<AudioCommand>& audio_out) {
    scene_ = SceneId::PlayModeSelect;
    const std::size_t bg_idx = next_random() % kBackgroundTileCount;
    const auto dir = static_cast<std::uint8_t>(next_random() % 4U);
    bg_.reset(assets.resolve_bg_tile(bg_idx), dir);

    log_.clear();
    const bool speed_unlocked = ranking.trial.cleared;
    const bool panic_unlocked = ranking.speed.cleared;
    const bool gun_unlocked = ranking.panic.cleared;

    std::vector<MenuItem> items{
        MenuItem{"TRIAL", 0, false},
        MenuItem{"SPEED", static_cast<std::uint8_t>(speed_unlocked ? 0 : 3), !speed_unlocked},
        MenuItem{"PANIC", static_cast<std::uint8_t>(panic_unlocked ? 0 : 3), !panic_unlocked},
        MenuItem{"GUN", static_cast<std::uint8_t>(gun_unlocked ? 0 : 3), !gun_unlocked},
        MenuItem{"KEY-ITEM", 0, false},
        MenuItem{"EXIT", 0, false},
    };
    menu_.configure(320, 200, saved_window_rect_, std::move(items));
    push_play_mode_description(menu_.cursor(), ranking);
    ensure_music(MusicTrack::Select, game_data, audio_out);
}

void MenuSession::push_title_description(std::size_t cursor) {
    log_.push_blank_lines(3);
    switch (cursor) {
        case 0:
            log_.push_line("[PLAY] Block Breaker (1P)", TextColor::White);
            break;
        case 1:
            log_.push_line("[VS] 2P Versus Battle", TextColor::White);
            break;
        case 2:
            log_.push_line("[KEY CONF] Configure Keys", TextColor::White);
            break;
        case 3:
            log_.push_line("[OPTION] Sight & Music Settings", TextColor::White);
            break;
        case 4:
        default:
            log_.push_line("[EXIT] Quit Game", TextColor::White);
            break;
    }
    log_.push_blank_lines(3);
}

void MenuSession::push_play_mode_description(std::size_t cursor, const RankingData& ranking) {
    switch (cursor) {
        case 0:
            log_.push_blank_lines(1);
            log_.push_line(
                ranking.trial.cleared ? "[TRIAL] Standard 30 Stages" : "[TRIAL] Standard 15 Stages",
                TextColor::White);
            log_.push_blank_lines(1);
            push_mode_ranking_lines(log_, ranking.trial);
            break;
        case 1:
            if (ranking.trial.cleared) {
                log_.push_blank_lines(1);
                log_.push_line(
                    ranking.speed.cleared ? "[SPEED] High Speed 20 Stages" : "[SPEED] High Speed 10 Stages",
                    TextColor::White);
                log_.push_blank_lines(1);
                push_mode_ranking_lines(log_, ranking.speed);
            } else {
                log_.push_blank_lines(1);
                log_.push_line("[SPEED] Clear TRIAL first", TextColor::White);
                log_.push_line("  to unlock this mode.", TextColor::White);
                log_.push_blank_lines(4);
            }
            break;
        case 2:
            if (ranking.speed.cleared) {
                log_.push_blank_lines(1);
                log_.push_line(
                    ranking.panic.cleared ? "[PANIC] Heavy Items 20 Stages" : "[PANIC] Heavy Items 10 Stages",
                    TextColor::White);
                log_.push_blank_lines(1);
                push_mode_ranking_lines(log_, ranking.panic);
            } else {
                log_.push_blank_lines(1);
                log_.push_line("[PANIC] Clear SPEED first", TextColor::White);
                log_.push_line("  to unlock this mode.", TextColor::White);
                log_.push_blank_lines(4);
            }
            break;
        case 3:
            if (ranking.panic.cleared) {
                log_.push_blank_lines(1);
                log_.push_line(
                    ranking.gun.cleared ? "[GUN] Always MachineGun (INF)" : "[GUN] Always MachineGun 30 Stages",
                    TextColor::White);
                log_.push_blank_lines(1);
                push_mode_ranking_lines(log_, ranking.gun);
            } else {
                log_.push_blank_lines(1);
                log_.push_line("[GUN] Clear PANIC first", TextColor::White);
                log_.push_line("  to unlock this mode.", TextColor::White);
                log_.push_blank_lines(4);
            }
            break;
        case 4:
            log_.push_blank_lines(1);
            log_.push_line("[KEY-ITEM] Equip Key Items", TextColor::White);
            log_.push_blank_lines(5);
            break;
        case 5:
        default:
            log_.push_blank_lines(3);
            log_.push_line("[EXIT] Return to Title Menu", TextColor::White);
            log_.push_blank_lines(3);
            break;
    }
}

void MenuSession::handle_title_confirm(std::size_t index,
                                       const MenuAssets& assets,
                                       const GameData& game_data,
                                       const RankingData& ranking,
                                       std::vector<AudioCommand>& audio_out) {
    switch (index) {
        case 0:
            saved_window_rect_ = menu_.current_window_rect();
            last_action_ = MenuAction::OpenPlayModeSelect;
            enter_play_mode_select(assets, game_data, ranking, audio_out);
            break;
        case 1:
            last_action_ = MenuAction::OpenVsStub;
            log_.push_line("[VS] Coming in Phase 3.", TextColor::Yellow);
            break;
        case 2:
            last_action_ = MenuAction::OpenKeyConfStub;
            log_.push_line("[KEY CONF] Coming in Phase 2.", TextColor::Yellow);
            break;
        case 3:
            last_action_ = MenuAction::OpenOptionStub;
            log_.push_line("[OPTION] Coming in Phase 2.", TextColor::Yellow);
            break;
        case 4:
        default:
            saved_window_rect_ = menu_.current_window_rect();
            last_action_ = MenuAction::ExitGame;
            quit_requested_ = true;
            if (active_music_.has_value()) {
                audio_out.push_back(AudioCommand::stop_music());
                active_music_.reset();
            }
            break;
    }
}

void MenuSession::handle_play_mode_confirm(std::size_t index,
                                           const MenuAssets& assets,
                                           const GameData& game_data,
                                           std::vector<AudioCommand>& audio_out) {
    switch (index) {
        case 0:
            last_action_ = MenuAction::StartTrialStub;
            log_.push_line("[TRIAL] Gameplay coming in Phase 3.", TextColor::Green);
            break;
        case 1:
            last_action_ = MenuAction::StartSpeedStub;
            log_.push_line("[SPEED] Gameplay coming in Phase 3.", TextColor::Green);
            break;
        case 2:
            last_action_ = MenuAction::StartPanicStub;
            log_.push_line("[PANIC] Gameplay coming in Phase 3.", TextColor::Green);
            break;
        case 3:
            last_action_ = MenuAction::StartGunStub;
            log_.push_line("[GUN] Gameplay coming in Phase 3.", TextColor::Green);
            break;
        case 4:
            last_action_ = MenuAction::OpenKeyItemStub;
            log_.push_line("[KEY-ITEM] Coming in Phase 2.", TextColor::Green);
            break;
        case 5:
        default:
            saved_window_rect_ = menu_.current_window_rect();
            last_action_ = MenuAction::ReturnToTitle;
            enter_title(assets, game_data, audio_out);
            break;
    }
}

void MenuSession::tick(const KeyStateTracker& keys,
                       const KeyConfig& key_config,
                       const MenuAssets& assets,
                       const GameData& game_data,
                       const RankingData& ranking,
                       std::vector<AudioCommand>& audio_out) {
    bg_.tick();
    log_.tick();

    const MenuUpdateResult res = menu_.tick(keys, key_config, audio_out);
    if (scene_ == SceneId::Title) {
        if (res.cursor_changed) {
            push_title_description(menu_.cursor());
        }
        if (res.confirmed_index.has_value()) {
            handle_title_confirm(*res.confirmed_index, assets, game_data, ranking, audio_out);
        }
    } else {
        if (res.cursor_changed) {
            push_play_mode_description(menu_.cursor(), ranking);
        }
        if (res.confirmed_index.has_value()) {
            handle_play_mode_confirm(*res.confirmed_index, assets, game_data, audio_out);
        }
    }
}

void MenuSession::render(Framebuffer& fb,
                         const MenuAssets& assets,
                         const GameData& game_data) const noexcept {
    fb.clear(Color32{0, 0, 0, 255});

    const bool simple_mode = game_data.is_simple_mode();
    bg_.render(fb, assets, true, simple_mode);
    log_.render(fb, assets.mini_font);
    menu_.render(fb, assets);

    if (scene_ == SceneId::Title) {
        if (!simple_mode && assets.title_logo.has_value()) {
            fb.blit_image_color_key(*assets.title_logo,
                                    Rect{0, 0, assets.title_logo->width, assets.title_logo->height},
                                    240,
                                    0,
                                    kColorKeyBlack);
        } else {
            assets.mini_font.draw_text_tinted(
                fb, 450, 40, "SMASH SET!", text_color_rgb(TextColor::White), false);
        }

        const Color32 white = text_color_rgb(TextColor::White);
        const Color32 yellow = text_color_rgb(TextColor::Yellow);
        assets.mini_font.draw_text_tinted(fb, 565, 455, "ver.2.3", white, false);
        assets.mini_font.draw_text_tinted(fb, 450, 90, "MOVE: UP/DOWN", yellow, false);
        assets.mini_font.draw_text_tinted(fb, 450, 110, "SELECT: ENTER", yellow, false);
        assets.mini_font.draw_text_tinted(fb, 450, 130, "BACK: ESC", yellow, false);
    }
}

}  // namespace smashset
