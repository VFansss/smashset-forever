#include "game/scenes.hpp"

#include <string>
#include <vector>

namespace smashset {

namespace {

constexpr Color32 kColorKeyBlack{0, 0, 0, 255};
constexpr std::size_t kTitleBgIndex = 2;

void push_mode_details(MessageLog& log,
                       const ModeRanking& stats,
                       TextKey cleared_desc,
                       TextKey default_desc,
                       const Localization& localization) {
    const TextColor header_color = stats.cleared ? TextColor::Yellow : TextColor::White;
    log.push_blank_lines(1);
    log.push_line(
        std::string(localization.get(stats.cleared ? cleared_desc : default_desc)),
        header_color);
    log.push_blank_lines(1);
    log.push_line(localization.format_stat(TextKey::StatMaxStage, stats.max_stage),
                  TextColor::White);
    log.push_line(localization.format_stat(TextKey::StatMaxScore, stats.max_score),
                  TextColor::White);
    log.push_line(localization.format_stat(TextKey::StatMaxSpeed, stats.max_speed),
                  TextColor::White);
    if (stats.cleared) {
        log.push_line(std::string(localization.get(TextKey::StatClearBadge)), TextColor::Yellow);
    } else {
        log.push_blank_lines(1);
    }
}

void push_locked_mode_hint(MessageLog& log,
                           TextKey line1,
                           TextKey line2,
                           const Localization& localization) {
    log.push_blank_lines(1);
    log.push_line(std::string(localization.get(line1)), TextColor::White);
    log.push_line(std::string(localization.get(line2)), TextColor::White);
    log.push_blank_lines(4);
}

void draw_ui_text(Framebuffer& fb,
                  const BitmapFont& fallback_font,
                  ITextRenderer* text_renderer,
                  std::int32_t x,
                  std::int32_t y,
                  std::string_view utf8_text,
                  TextColor color) noexcept {
    const Color32 rgb = text_color_rgb(color);
    if (text_renderer != nullptr) {
        text_renderer->draw_outlined_text(fb, x, y, utf8_text, rgb);
    } else if (fallback_font.valid()) {
        fallback_font.draw_text_tinted(fb, x, y, utf8_text, rgb, false);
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
                       const Localization& localization,
                       std::uint32_t rng_seed,
                       std::vector<AudioCommand>& audio_out) {
    last_action_ = MenuAction::None;
    quit_requested_ = false;
    saved_window_rect_ = WindowRect{320, 240, 0, 0};
    active_music_.reset();
    rng_state_ = (rng_seed == 0U) ? 0x534D5348U : rng_seed;

    enter_title(assets, game_data, localization, audio_out);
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
                              const Localization& localization,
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
    push_title_description(menu_.cursor(), localization);
    ensure_music(MusicTrack::Title, game_data, audio_out);
}

void MenuSession::enter_play_mode_select(const MenuAssets& assets,
                                         const GameData& game_data,
                                         const RankingData& ranking,
                                         const Localization& localization,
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
    push_play_mode_description(menu_.cursor(), ranking, localization);
    ensure_music(MusicTrack::Select, game_data, audio_out);
}

void MenuSession::push_title_description(std::size_t cursor, const Localization& localization) {
    TextKey key = TextKey::DescTitleExit;
    switch (cursor) {
        case 0:
            key = TextKey::DescTitlePlay;
            break;
        case 1:
            key = TextKey::DescTitleVs;
            break;
        case 2:
            key = TextKey::DescTitleKeyConf;
            break;
        case 3:
            key = TextKey::DescTitleOption;
            break;
        case 4:
        default:
            key = TextKey::DescTitleExit;
            break;
    }

    log_.push_blank_lines(3);
    log_.push_line(std::string(localization.get(key)), TextColor::White);
    log_.push_blank_lines(3);
}

void MenuSession::push_play_mode_description(std::size_t cursor,
                                             const RankingData& ranking,
                                             const Localization& localization) {
    switch (cursor) {
        case 0:
            push_mode_details(log_,
                              ranking.trial,
                              TextKey::DescTrialCleared,
                              TextKey::DescTrialDefault,
                              localization);
            break;
        case 1:
            if (ranking.trial.cleared) {
                push_mode_details(log_,
                                  ranking.speed,
                                  TextKey::DescSpeedCleared,
                                  TextKey::DescSpeedDefault,
                                  localization);
            } else {
                push_locked_mode_hint(log_,
                                      TextKey::DescSpeedLocked1,
                                      TextKey::DescSpeedLocked2,
                                      localization);
            }
            break;
        case 2:
            if (ranking.speed.cleared) {
                push_mode_details(log_,
                                  ranking.panic,
                                  TextKey::DescPanicCleared,
                                  TextKey::DescPanicDefault,
                                  localization);
            } else {
                push_locked_mode_hint(log_,
                                      TextKey::DescPanicLocked1,
                                      TextKey::DescPanicLocked2,
                                      localization);
            }
            break;
        case 3:
            if (ranking.panic.cleared) {
                push_mode_details(log_,
                                  ranking.gun,
                                  TextKey::DescGunCleared,
                                  TextKey::DescGunDefault,
                                  localization);
            } else {
                push_locked_mode_hint(
                    log_, TextKey::DescGunLocked1, TextKey::DescGunLocked2, localization);
            }
            break;
        case 4:
            log_.push_blank_lines(1);
            log_.push_line(std::string(localization.get(TextKey::DescKeyItem)), TextColor::White);
            log_.push_blank_lines(5);
            break;
        case 5:
        default:
            log_.push_blank_lines(3);
            log_.push_line(std::string(localization.get(TextKey::DescPlayExit)), TextColor::White);
            log_.push_blank_lines(3);
            break;
    }
}

void MenuSession::handle_title_confirm(std::size_t index,
                                       const MenuAssets& assets,
                                       const GameData& game_data,
                                       const RankingData& ranking,
                                       const Localization& localization,
                                       std::vector<AudioCommand>& audio_out) {
    switch (index) {
        case 0:
            saved_window_rect_ = menu_.current_window_rect();
            last_action_ = MenuAction::OpenPlayModeSelect;
            enter_play_mode_select(assets, game_data, ranking, localization, audio_out);
            break;
        case 1:
            last_action_ = MenuAction::OpenVsStub;
            log_.push_line(std::string(localization.get(TextKey::NoticeVsStub)), TextColor::Yellow);
            break;
        case 2:
            last_action_ = MenuAction::OpenKeyConfStub;
            log_.push_line(std::string(localization.get(TextKey::NoticeKeyConfStub)),
                           TextColor::Yellow);
            break;
        case 3:
            last_action_ = MenuAction::OpenOptionStub;
            log_.push_line(std::string(localization.get(TextKey::NoticeOptionStub)),
                           TextColor::Yellow);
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
                                           const Localization& localization,
                                           std::vector<AudioCommand>& audio_out) {
    switch (index) {
        case 0:
            last_action_ = MenuAction::StartTrialStub;
            log_.push_line(std::string(localization.get(TextKey::NoticeTrialStub)),
                           TextColor::Green);
            break;
        case 1:
            last_action_ = MenuAction::StartSpeedStub;
            log_.push_line(std::string(localization.get(TextKey::NoticeSpeedStub)),
                           TextColor::Green);
            break;
        case 2:
            last_action_ = MenuAction::StartPanicStub;
            log_.push_line(std::string(localization.get(TextKey::NoticePanicStub)),
                           TextColor::Green);
            break;
        case 3:
            last_action_ = MenuAction::StartGunStub;
            log_.push_line(std::string(localization.get(TextKey::NoticeGunStub)), TextColor::Green);
            break;
        case 4:
            last_action_ = MenuAction::OpenKeyItemStub;
            log_.push_line(std::string(localization.get(TextKey::NoticeKeyItemStub)),
                           TextColor::Green);
            break;
        case 5:
        default:
            saved_window_rect_ = menu_.current_window_rect();
            last_action_ = MenuAction::ReturnToTitle;
            enter_title(assets, game_data, localization, audio_out);
            break;
    }
}

void MenuSession::refresh_description(const RankingData& ranking,
                                      const Localization& localization) {
    log_.clear();
    if (scene_ == SceneId::Title) {
        push_title_description(menu_.cursor(), localization);
    } else {
        push_play_mode_description(menu_.cursor(), ranking, localization);
    }
}

void MenuSession::tick(const KeyStateTracker& keys,
                       const KeyConfig& key_config,
                       const MenuAssets& assets,
                       const GameData& game_data,
                       const RankingData& ranking,
                       Localization& localization,
                       std::vector<AudioCommand>& audio_out) {
    bg_.tick();
    log_.tick();

    if (keys.just_pressed(dik::kF2)) {
        localization.toggle_language();
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
        refresh_description(ranking, localization);
    }

    const MenuUpdateResult res = menu_.tick(keys, key_config, audio_out);
    if (scene_ == SceneId::Title) {
        if (res.cursor_changed) {
            push_title_description(menu_.cursor(), localization);
        }
        if (res.confirmed_index.has_value()) {
            handle_title_confirm(
                *res.confirmed_index, assets, game_data, ranking, localization, audio_out);
        }
    } else {
        if (res.cursor_changed) {
            push_play_mode_description(menu_.cursor(), ranking, localization);
        }
        if (res.confirmed_index.has_value()) {
            handle_play_mode_confirm(
                *res.confirmed_index, assets, game_data, localization, audio_out);
        }
    }
}

void MenuSession::render(Framebuffer& fb,
                         const MenuAssets& assets,
                         const GameData& game_data,
                         const Localization& localization,
                         ITextRenderer* text_renderer) const noexcept {
    fb.clear(Color32{0, 0, 0, 255});

    const bool simple_mode = game_data.is_simple_mode();
    bg_.render(fb, assets, true, simple_mode);
    log_.render(fb, assets.mini_font, text_renderer);
    menu_.render(fb, assets);

    if (scene_ == SceneId::Title) {
        if (!simple_mode && assets.title_logo.has_value()) {
            fb.blit_image_color_key(*assets.title_logo,
                                    Rect{0, 0, assets.title_logo->width, assets.title_logo->height},
                                    240,
                                    0,
                                    kColorKeyBlack);
        } else {
            draw_ui_text(fb,
                         assets.mini_font,
                         text_renderer,
                         450,
                         40,
                         localization.get(TextKey::TitleSimpleHeader),
                         TextColor::White);
        }

        draw_ui_text(fb,
                     assets.mini_font,
                     text_renderer,
                     565,
                     455,
                     localization.get(TextKey::TitleVersion),
                     TextColor::White);
        draw_ui_text(fb,
                     assets.mini_font,
                     text_renderer,
                     450,
                     90,
                     localization.get(TextKey::HintMove),
                     TextColor::Yellow);
        draw_ui_text(fb,
                     assets.mini_font,
                     text_renderer,
                     450,
                     110,
                     localization.get(TextKey::HintSelect),
                     TextColor::Yellow);
        draw_ui_text(fb,
                     assets.mini_font,
                     text_renderer,
                     450,
                     130,
                     localization.get(TextKey::HintBack),
                     TextColor::Yellow);
        draw_ui_text(fb,
                     assets.mini_font,
                     text_renderer,
                     450,
                     150,
                     localization.get(TextKey::HintLangToggle),
                     TextColor::Cyan);
    }
}

}  // namespace smashset
