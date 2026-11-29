#include "game/scenes.hpp"

#include "core/build_info.hpp"
#include "core/version_label.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace smashset {

namespace {

constexpr Color32 kColorKeyBlack{0, 0, 0, 255};
constexpr std::size_t kTitleBgIndex = 2;
constexpr std::int32_t kFloorGridCols = 21;
constexpr std::int32_t kFloorGridRows = 11;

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

/// Width in pixels of UTF-8 text in the 16 px UI fonts: 8 px per ASCII glyph, 16 px otherwise.
[[nodiscard]] std::int32_t utf8_text_width(std::string_view utf8) noexcept {
    std::int32_t width = 0;
    for (const char ch : utf8) {
        const auto byte = static_cast<unsigned char>(ch);
        if (byte < 0x80U) {
            width += 8;
        } else if ((byte & 0xC0U) != 0x80U) {
            width += 16;  // lead byte of a multi-byte (full-width) code point
        }
    }
    return width;
}

void draw_key_item_count(Framebuffer& fb,
                         const BitmapFont& mini_font,
                         std::int32_t icon_x,
                         std::int32_t icon_y,
                         std::int32_t count) noexcept {
    if (!mini_font.valid() || count <= 0) {
        return;
    }
    const std::int32_t clamped = count % 100;
    const std::int32_t num_x = (count < 10) ? (icon_x + 28) : (icon_x + 20);
    mini_font.draw_text(fb, num_x, icon_y + 28, std::to_string(clamped), false);
}

void blit_optional_color_key(Framebuffer& fb,
                             const std::optional<BmpImage>& img,
                             std::int32_t x,
                             std::int32_t y) noexcept {
    if (!img.has_value()) {
        return;
    }
    fb.blit_image_color_key(*img, Rect{0, 0, img->width, img->height}, x, y, kColorKeyBlack);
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
    debug_mode_ = false;
    infinite_items_mode_ = false;
    debug_detector_.reset();
    infinite_items_detector_.reset();
    trial_.set_infinite_items(false);
    saved_window_rect_ = WindowRect{320, 240, 0, 0};
    active_music_.reset();
    option_cursor_ = 0;
    key_item_cursor_ = 0;
    key_item_repeat_timer_ = 0;
    key_item_cursor_anim_ = 0;
    key_conf_step_ = 0;
    key_conf_captured_.fill(0);
    key_conf_release_armed_ = false;
    vs_settings_ = {};
    vs_difficulty_ = VsDifficulty::Normal;
    vs_cpu_ = !vs_local_available_;
    fps_overlay_enabled_ = false;
    debug_spinner_enabled_ = false;
    displayed_fps_ = 60;
    debug_blink_frame_ = 0;
    rng_state_ = (rng_seed == 0U) ? 0x534D5348U : rng_seed;

    enter_title(assets, game_data, localization, audio_out);
}

void MenuSession::push_active_log(TextKey key, const Localization& localization) {
    if (scene_ == SceneId::Trial) {
        trial_.push_notice(key, localization, TextColor::White);
    } else if (scene_ == SceneId::VsGame) {
        vs_.push_notice(key, localization, TextColor::White);
    } else {
        log_.push_line(std::string(localization.get(key)), TextColor::White);
    }
}

void MenuSession::activate_debug_mode(KeyItemSet& key_items,
                                      const Localization& localization,
                                      std::vector<AudioCommand>& audio_out,
                                      bool play_sfx) {
    key_items.unlock_all_max();
    if (debug_mode_) {
        return;
    }
    debug_mode_ = true;
    debug_detector_.reset();
    last_action_ = MenuAction::EnableDebugMode;
    log_.push_line(std::string(localization.get(TextKey::NoticeDebugUnlocked)), TextColor::Yellow);
    if (play_sfx) {
        audio_out.push_back(AudioCommand::play_sfx(SfxId::GetKeyItem));
    }
}

void MenuSession::activate_infinite_items_mode(const KeyItemSet& key_items,
                                               const Localization& localization,
                                               std::vector<AudioCommand>& audio_out,
                                               bool play_sfx) {
    if (infinite_items_mode_) {
        return;
    }
    infinite_items_mode_ = true;
    infinite_items_detector_.reset();
    trial_.set_infinite_items(true);
    if (scene_ == SceneId::Trial) {
        trial_.refill_charges_for_infinite_items(key_items);
        trial_.push_notice(
            TextKey::NoticeInfiniteItemsEnabled, localization, TextColor::Yellow);
    } else {
        last_action_ = MenuAction::EnableInfiniteItems;
        log_.push_line(
            std::string(localization.get(TextKey::NoticeInfiniteItemsEnabled)), TextColor::Yellow);
    }
    if (play_sfx) {
        audio_out.push_back(AudioCommand::play_sfx(SfxId::GetKeyItem));
    }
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
    debug_detector_.reset();
    const auto dir = static_cast<std::uint8_t>(next_random() % 4U);
    bg_.reset(assets.resolve_bg_tile(kTitleBgIndex), dir);

    log_.clear();
    std::vector<MenuItem> items;
    items.push_back(MenuItem{"PLAY", 0, false});
    if (vs_mode_available_) {
        items.push_back(MenuItem{"VS", 0, false});
    }
    if (key_conf_available_) {
        items.push_back(MenuItem{"KEY CONF", 0, false});
    }
    items.push_back(MenuItem{"OPTION", 0, false});
    if (save_data_available_) {
        items.push_back(MenuItem{"SAVEDATA", 0, false});
    }
    items.push_back(MenuItem{"EXIT", 0, false});
    menu_.configure(320, 240, saved_window_rect_, std::move(items), 0U, true);
    push_title_description(menu_.cursor(), localization);
    ensure_music(MusicTrack::Title, game_data, audio_out);
}

void MenuSession::enter_play_mode_select(const MenuAssets& assets,
                                         const GameData& game_data,
                                         const RankingData& ranking,
                                         const Localization& localization,
                                         std::vector<AudioCommand>& audio_out) {
    scene_ = SceneId::PlayModeSelect;
    debug_detector_.reset();
    const std::size_t bg_idx = next_random() % kBackgroundTileCount;
    const auto dir = static_cast<std::uint8_t>(next_random() % 4U);
    bg_.reset(assets.resolve_bg_tile(bg_idx), dir);

    log_.clear();
    const bool speed_unlocked = ranking.trial.cleared || debug_mode_;
    const bool panic_unlocked = ranking.speed.cleared || debug_mode_;
    const bool gun_unlocked = ranking.panic.cleared || debug_mode_;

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

void MenuSession::enter_option(const MenuAssets& assets,
                               const GameData& game_data,
                               const Localization& localization,
                               std::vector<AudioCommand>& audio_out) {
    scene_ = SceneId::Option;
    debug_detector_.reset();
    const std::size_t bg_idx = next_random() % kBackgroundTileCount;
    const auto dir = static_cast<std::uint8_t>(next_random() % 4U);
    bg_.reset(assets.resolve_bg_tile(bg_idx), dir);

    option_cursor_ = 0;
    menu_.close_from(saved_window_rect_, 320, 240);
    log_.clear();
    push_option_description(option_cursor_, localization);
    ensure_music(MusicTrack::Select, game_data, audio_out);
}

void MenuSession::enter_key_item(const MenuAssets& assets,
                                 const GameData& game_data,
                                 const KeyItemSet& key_items,
                                 const Localization& localization,
                                 std::vector<AudioCommand>& audio_out) {
    scene_ = SceneId::KeyItem;
    debug_detector_.reset();
    const std::size_t bg_idx = next_random() % kBackgroundTileCount;
    const auto dir = static_cast<std::uint8_t>(next_random() % 4U);
    bg_.reset(assets.resolve_bg_tile(bg_idx), dir);

    menu_.close_from(saved_window_rect_, 320, 240);
    key_item_repeat_timer_ = 0;
    key_item_cursor_anim_ = 0;
    key_item_cursor_ = 0;
    for (std::size_t i = 0; i < kKeyItemCount; ++i) {
        if (key_items.is_owned(i)) {
            key_item_cursor_ = i;
            break;
        }
    }

    log_.clear();
    push_key_item_description(key_item_cursor_, key_items, localization);
    ensure_music(MusicTrack::Select, game_data, audio_out);
}

void MenuSession::enter_key_conf(const MenuAssets& assets,
                                 const GameData& game_data,
                                 const Localization& localization,
                                 std::vector<AudioCommand>& audio_out) {
    scene_ = SceneId::KeyConf;
    debug_detector_.reset();
    const std::size_t bg_idx = next_random() % kBackgroundTileCount;
    const auto dir = static_cast<std::uint8_t>(next_random() % 4U);
    bg_.reset(assets.resolve_bg_tile(bg_idx), dir);

    key_conf_step_ = 0;
    key_conf_captured_.fill(0);
    key_conf_release_armed_ = false;
    menu_.close_from(saved_window_rect_, 320, 240);
    log_.clear();
    push_key_conf_intro(localization);
    ensure_music(MusicTrack::Select, game_data, audio_out);
}

void MenuSession::enter_vs_menu(const MenuAssets& assets,
                                const GameData& game_data,
                                std::vector<AudioCommand>& audio_out) {
    scene_ = SceneId::VsMenu;
    debug_detector_.reset();
    const std::size_t bg_idx = next_random() % kBackgroundTileCount;
    const auto dir = static_cast<std::uint8_t>(next_random() % 4U);
    bg_.reset(assets.resolve_bg_tile(bg_idx), dir);

    log_.clear();
    std::vector<MenuItem> items;
    if (vs_local_available_) {
        items.emplace_back(MenuItem{"VS 2P", 0, false});
    }
    items.emplace_back(MenuItem{"VS CPU", 0, false});
    items.emplace_back(MenuItem{"EXIT", 0, false});
    menu_.configure(320, 240, saved_window_rect_, std::move(items),
                    vs_local_available_ && vs_cpu_ ? 1U : 0U);
    ensure_music(MusicTrack::Select, game_data, audio_out);
}

void MenuSession::enter_vs_setup(const GameData& game_data,
                                 const Localization& localization,
                                 std::vector<AudioCommand>& audio_out) {
    scene_ = SceneId::VsSetup;
    log_.clear();
    std::vector<MenuItem> items{{"START", 0, false}, {"RULE", 0, false}};
    if (vs_cpu_) {
        items.emplace_back(MenuItem{"DIFFICULTY", 0, false});
    }
    items.emplace_back(MenuItem{"EXIT", 0, false});
    menu_.configure(320, 240, saved_window_rect_, std::move(items));
    push_vs_menu_description(menu_.cursor(), localization);
    ensure_music(MusicTrack::Select, game_data, audio_out);
}

void MenuSession::enter_vs_difficulty() {
    scene_ = SceneId::VsDifficulty;
    log_.clear();
    menu_.configure(320, 240, saved_window_rect_,
                    {{"EASY", 0, false}, {"NORMAL", 0, false}, {"HARD", 0, false}},
                    static_cast<std::size_t>(vs_difficulty_));
}

void MenuSession::enter_vs_rule(const MenuAssets& assets,
                                const GameData& game_data,
                                const Localization& localization,
                                std::vector<AudioCommand>& audio_out) {
    scene_ = SceneId::VsRule;
    debug_detector_.reset();
    const std::size_t bg_idx = next_random() % kBackgroundTileCount;
    const auto dir = static_cast<std::uint8_t>(next_random() % 4U);
    bg_.reset(assets.resolve_bg_tile(bg_idx), dir);

    log_.clear();
    std::vector<MenuItem> items{
        MenuItem{"NORMAL", 0, false},
        MenuItem{"SPEED", 0, false},
        MenuItem{"PANIC", 0, false},
        MenuItem{"GUN", 0, false},
        MenuItem{"SURVIVAL", 0, false},
    };
    menu_.configure(
        320, 240, saved_window_rect_, std::move(items), static_cast<std::size_t>(vs_settings_[vs_cpu_].rule));
    push_vs_rule_description(menu_.cursor(), localization);
    ensure_music(MusicTrack::Select, game_data, audio_out);
}

void MenuSession::enter_vs_game(const MenuAssets& assets,
                                const GameplayAssets& gameplay_assets,
                                const std::vector<StageStyle>& stage_styles,
                                const StagePatterns& stage_patterns,
                                const GameData& game_data,
                                std::vector<AudioCommand>& audio_out) {
    scene_ = SceneId::VsGame;
    last_action_ = MenuAction::StartVsGame;
    debug_detector_.reset();
    menu_.close_from(saved_window_rect_, 320, 240);
    if (active_music_.has_value()) {
        audio_out.push_back(AudioCommand::stop_music());
        active_music_.reset();
    }
    vs_.init(vs_settings_[vs_cpu_].rule,
             assets,
             gameplay_assets,
             stage_styles,
             stage_patterns,
             game_data,
             next_random(),
             active_music_,
             audio_out,
             vs_cpu_ ? std::optional{vs_difficulty_} : std::nullopt);
}

MenuSession::TitleEntry MenuSession::title_entry_at(std::size_t cursor) const noexcept {
    std::size_t pos = 0;
    for (const TitleEntry entry : {TitleEntry::Play,
                                   TitleEntry::Vs,
                                   TitleEntry::KeyConf,
                                   TitleEntry::Option,
                                   TitleEntry::SaveData,
                                   TitleEntry::Exit}) {
        if ((entry == TitleEntry::Vs && !vs_mode_available_) ||
            (entry == TitleEntry::KeyConf && !key_conf_available_) ||
            (entry == TitleEntry::SaveData && !save_data_available_)) {
            continue;
        }
        if (pos == cursor) {
            return entry;
        }
        ++pos;
    }
    return TitleEntry::Exit;
}

std::size_t MenuSession::option_row_count() const noexcept {
    return 4U + (fullscreen_option_hidden_ ? 0U : 1U) + (backspace_back_enabled_ ? 1U : 0U);
}

MenuSession::OptionRow MenuSession::option_row_at(std::size_t cursor) const noexcept {
    std::size_t pos = 0;
    for (const OptionRow row : {OptionRow::Sight,
                                OptionRow::Bgm,
                                OptionRow::Draw,
                                OptionRow::Fullscreen,
                                OptionRow::Language,
                                OptionRow::Back}) {
        if ((row == OptionRow::Fullscreen && fullscreen_option_hidden_) ||
            (row == OptionRow::Back && !backspace_back_enabled_)) {
            continue;
        }
        if (pos == cursor) {
            return row;
        }
        ++pos;
    }
    return OptionRow::Sight;
}

void MenuSession::push_title_description(std::size_t cursor, const Localization& localization) {
    TextKey key = TextKey::DescTitleExit;
    switch (title_entry_at(cursor)) {
        case TitleEntry::Play:
            key = TextKey::DescTitlePlay;
            break;
        case TitleEntry::Vs:
            key = TextKey::DescTitleVs;
            break;
        case TitleEntry::KeyConf:
            key = TextKey::DescTitleKeyConf;
            break;
        case TitleEntry::Option:
            key = TextKey::DescTitleOption;
            break;
        case TitleEntry::SaveData:
            log_.push_blank_lines(3);
            log_.push_line("Send, receive, or reset savedata.", TextColor::White);
            log_.push_blank_lines(3);
            return;
        case TitleEntry::Exit:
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
            if (ranking.trial.cleared || debug_mode_) {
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
            if (ranking.speed.cleared || debug_mode_) {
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
            if (ranking.panic.cleared || debug_mode_) {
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

void MenuSession::push_option_description(std::size_t cursor, const Localization& localization) {
    TextKey line0 = TextKey::DescOptionSight0;
    TextKey line1 = TextKey::DescOptionSight1;
    TextKey line2 = TextKey::DescOptionSight2;
    switch (option_row_at(cursor)) {
        case OptionRow::Sight:
            break;
        case OptionRow::Bgm:
            line0 = TextKey::DescOptionBgm0;
            line1 = TextKey::DescOptionBgm1;
            line2 = TextKey::DescOptionBgm2;
            break;
        case OptionRow::Draw:
            line0 = TextKey::DescOptionDraw0;
            line1 = TextKey::DescOptionDraw1;
            line2 = TextKey::DescOptionDraw2;
            break;
        case OptionRow::Fullscreen:
            if (fullscreen_option_available_) {
                line0 = TextKey::DescOptionFullscreen0;
                line1 = TextKey::DescOptionFullscreen1;
                line2 = TextKey::DescOptionFullscreen2;
            } else {
                line0 = TextKey::DescOptionFullscreenUnavailable0;
                line1 = TextKey::DescOptionFullscreenUnavailable1;
                line2 = TextKey::DescOptionFullscreenUnavailable2;
            }
            break;
        case OptionRow::Language:
            line0 = TextKey::DescOptionLanguage0;
            line1 = TextKey::DescOptionLanguage1;
            line2 = TextKey::DescOptionLanguage2;
            break;
        case OptionRow::Back:
            line0 = TextKey::DescOptionBack0;
            line1 = TextKey::DescOptionBack1;
            line2 = TextKey::DescOptionBack2;
            break;
    }

    log_.push_blank_lines(1);
    log_.push_line(std::string(localization.get(line0)), TextColor::White);
    log_.push_blank_lines(1);
    log_.push_line(std::string(localization.get(line1)), TextColor::White);
    log_.push_line(std::string(localization.get(line2)), TextColor::White);
    log_.push_blank_lines(2);
}

void MenuSession::push_key_item_description(std::size_t item_index,
                                            const KeyItemSet& key_items,
                                            const Localization& localization) {
    if (item_index >= kKeyItemCount || !key_items.is_owned(item_index)) {
        return;
    }

    const KeyItemMetadata& meta = kKeyItemCatalog[item_index];
    const TextColor title_color = meta.is_passive ? TextColor::Magenta : TextColor::Cyan;

    log_.push_blank_lines(1);
    log_.push_line(std::string(localization.get(meta.title_key)), title_color);
    log_.push_line(std::string(localization.get(meta.desc_line1)), TextColor::White);
    if (meta.desc_line2.has_value()) {
        log_.push_line(std::string(localization.get(*meta.desc_line2)), TextColor::White);
    }
    if (meta.desc_line3.has_value()) {
        log_.push_line(std::string(localization.get(*meta.desc_line3)), TextColor::White);
    }
    log_.push_blank_lines(meta.blanks_after_desc);
    if (meta.note_key.has_value()) {
        log_.push_line(std::string(localization.get(*meta.note_key)), TextColor::Red);
    }

    if (key_items.owned_counts[item_index] < meta.max_count) {
        log_.push_blank_lines(1);
    } else {
        log_.push_line(std::string(localization.get(TextKey::KeyItemCompleteBadge)),
                       TextColor::Yellow);
    }
}

void MenuSession::push_key_conf_intro(const Localization& localization) {
    log_.push_blank_lines(1);
    log_.push_line(std::string(localization.get(TextKey::KeyConfIntro1)), TextColor::White);
    log_.push_blank_lines(1);
    log_.push_line(std::string(localization.get(TextKey::KeyConfIntro2)), TextColor::White);
    log_.push_line(std::string(localization.get(TextKey::KeyConfIntro3)), TextColor::White);
    if (backspace_back_enabled_) {
        log_.push_line(std::string(localization.get(TextKey::KeyConfIntroBackspace)), TextColor::White);
        log_.push_blank_lines(1);
    } else {
        log_.push_blank_lines(2);
    }
}

void MenuSession::push_key_conf_menu_description(std::size_t cursor,
                                                 const Localization& localization) {
    TextKey key = TextKey::DescKeyConfExit;
    if (cursor == 0U) {
        key = TextKey::DescKeyConfOk;
    } else if (cursor == 1U) {
        key = TextKey::DescKeyConfAgain;
    }
    log_.push_blank_lines(3);
    log_.push_line(std::string(localization.get(key)), TextColor::White);
    log_.push_blank_lines(3);
}

void MenuSession::push_vs_menu_description(std::size_t cursor, const Localization& localization) {
    TextKey key = TextKey::DescVsSetupExit;
    if (cursor == 0U) {
        key = TextKey::DescVsStart;
    } else if (cursor == 1U) {
        key = TextKey::DescVsRule;
    } else if (vs_cpu_ && cursor == 2U) {
        key = TextKey::DescVsDifficulty;
    }
    log_.push_blank_lines(3);
    log_.push_line(std::string(localization.get(key)), TextColor::White);
    log_.push_blank_lines(3);
}

void MenuSession::push_vs_rule_description(std::size_t cursor, const Localization& localization) {
    log_.push_blank_lines(2);
    switch (cursor) {
        case 0U:
            log_.push_line(std::string(localization.get(TextKey::DescVsRuleNormal)),
                           TextColor::White);
            log_.push_blank_lines(4);
            break;
        case 1U:
            log_.push_line(std::string(localization.get(TextKey::DescVsRuleSpeed)),
                           TextColor::White);
            log_.push_blank_lines(4);
            break;
        case 2U:
            log_.push_line(std::string(localization.get(TextKey::DescVsRulePanic)),
                           TextColor::White);
            log_.push_blank_lines(4);
            break;
        case 3U:
            log_.push_line(std::string(localization.get(TextKey::DescVsRuleGun)),
                           TextColor::White);
            log_.push_blank_lines(4);
            break;
        case 4U:
        default:
            log_.push_line(std::string(localization.get(TextKey::DescVsRuleSurvival1)),
                           TextColor::White);
            log_.push_blank_lines(1);
            log_.push_line(std::string(localization.get(TextKey::DescVsRuleSurvival2)),
                           TextColor::White);
            log_.push_blank_lines(2);
            break;
    }
}

void MenuSession::handle_title_confirm(std::size_t index,
                                       const MenuAssets& assets,
                                       const GameData& game_data,
                                       const RankingData& ranking,
                                       const Localization& localization,
                                       std::vector<AudioCommand>& audio_out) {
    switch (title_entry_at(index)) {
        case TitleEntry::Play:
            saved_window_rect_ = menu_.current_window_rect();
            last_action_ = MenuAction::OpenPlayModeSelect;
            enter_play_mode_select(assets, game_data, ranking, localization, audio_out);
            break;
        case TitleEntry::Vs:
            saved_window_rect_ = menu_.current_window_rect();
            last_action_ = MenuAction::OpenVsMenu;
            enter_vs_menu(assets, game_data, audio_out);
            break;
        case TitleEntry::KeyConf:
            saved_window_rect_ = menu_.current_window_rect();
            last_action_ = MenuAction::OpenKeyConf;
            enter_key_conf(assets, game_data, localization, audio_out);
            break;
        case TitleEntry::Option:
            saved_window_rect_ = menu_.current_window_rect();
            last_action_ = MenuAction::OpenOption;
            enter_option(assets, game_data, localization, audio_out);
            break;
        case TitleEntry::SaveData:
            last_action_ = MenuAction::OpenSaveData;
            break;
        case TitleEntry::Exit:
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
                                           const GameplayAssets& gameplay_assets,
                                           const std::vector<StageStyle>& stage_styles,
                                           const StagePatterns& stage_patterns,
                                           const GameData& game_data,
                                           const RankingData& ranking,
                                           const KeyItemSet& key_items,
                                           const Localization& localization,
                                           std::vector<AudioCommand>& audio_out) {
    switch (index) {
        case 0:
        case 1:
        case 2:
        case 3: {
            SinglePlayMode mode = SinglePlayMode::Trial;
            MenuAction action = MenuAction::StartTrial;
            if (index == 1U) {
                mode = SinglePlayMode::Speed;
                action = MenuAction::StartSpeed;
            } else if (index == 2U) {
                mode = SinglePlayMode::Panic;
                action = MenuAction::StartPanic;
            } else if (index == 3U) {
                mode = SinglePlayMode::Gun;
                action = MenuAction::StartGun;
            }
            saved_window_rect_ = menu_.current_window_rect();
            menu_.close_from(saved_window_rect_, 320, 200);
            scene_ = SceneId::Trial;
            last_action_ = action;
            trial_.set_infinite_items(infinite_items_mode_);
            trial_.init(assets,
                        gameplay_assets,
                        stage_styles,
                        stage_patterns,
                        ranking,
                        key_items,
                        game_data,
                        localization,
                        debug_mode_,
                        next_random(),
                        active_music_,
                        audio_out,
                        mode);
            break;
        }
        case 4:
            saved_window_rect_ = menu_.current_window_rect();
            last_action_ = MenuAction::OpenKeyItem;
            enter_key_item(assets, game_data, key_items, localization, audio_out);
            break;
        case 5:
        default:
            saved_window_rect_ = menu_.current_window_rect();
            last_action_ = MenuAction::ReturnToTitle;
            enter_title(assets, game_data, localization, audio_out);
            break;
    }
}

void MenuSession::tick_option(const KeyStateTracker& keys,
                              const KeyConfig& key_config,
                              const MenuAssets& assets,
                              GameData& game_data,
                              ForeverConfig& forever_config,
                              Localization& localization,
                              std::vector<AudioCommand>& audio_out,
                              SessionSaveRequests& save_requests) {
    (void)menu_.tick(keys, key_config, audio_out);

    const bool up_just =
        keys.just_pressed(key_config.p1.up) || keys.just_pressed(key_config.p2.up);
    if (up_just) {
        const std::size_t count = option_row_count();
        option_cursor_ = (option_cursor_ + count - 1U) % count;
        push_option_description(option_cursor_, localization);
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Select));
    }

    const bool down_just =
        keys.just_pressed(key_config.p1.down) || keys.just_pressed(key_config.p2.down);
    if (down_just) {
        const std::size_t count = option_row_count();
        option_cursor_ = (option_cursor_ + 1U) % count;
        push_option_description(option_cursor_, localization);
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Select));
    }

    const bool left_just =
        keys.just_pressed(key_config.p1.left) || keys.just_pressed(key_config.p2.left);
    const bool right_just =
        keys.just_pressed(key_config.p1.right) || keys.just_pressed(key_config.p2.right);
    const bool confirm = keys.just_pressed(key_config.p1.action[0]) ||
                         keys.just_pressed(key_config.p2.action[0]) ||
                         keys.just_pressed(dik::kReturn);
    const OptionRow row = option_row_at(option_cursor_);
    const bool fullscreen_locked = row == OptionRow::Fullscreen && !fullscreen_option_available_;
    const bool back_row_confirmed = confirm && row == OptionRow::Back;
    if (back_row_confirmed) {
        // Handled below together with ESC / BACKSPACE.
    } else if (confirm && fullscreen_locked) {
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Cat2));
    } else if (confirm || (row == OptionRow::Language && (left_just || right_just))) {
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Cat1));
        if (row == OptionRow::Sight) {
            game_data.toggle_sight_type();
        } else if (row == OptionRow::Bgm) {
            game_data.toggle_bgm();
        } else if (row == OptionRow::Draw) {
            game_data.toggle_simple_mode();
        } else if (row == OptionRow::Fullscreen) {
            forever_config.fullscreen = !forever_config.fullscreen;
            save_requests.save_forever_config = true;
        } else {
            localization.cycle_language(left_just && !right_just && !confirm ? -1 : 1);
            forever_config.set_language_from_code(localization.language_code());
            save_requests.save_forever_config = true;
            push_option_description(option_cursor_, localization);
        }
    }

    ensure_music(MusicTrack::Select, game_data, audio_out);

    if (keys.just_pressed(dik::kEscape) || back_row_confirmed ||
        (backspace_back_enabled_ && keys.just_pressed(dik::kBackspace))) {
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Cat2));
        save_requests.save_game_data = true;
        saved_window_rect_ = menu_.current_window_rect();
        last_action_ = MenuAction::ReturnToTitle;
        enter_title(assets, game_data, localization, audio_out);
    }
}

void MenuSession::tick_key_item(const KeyStateTracker& keys,
                                const KeyConfig& key_config,
                                const MenuAssets& assets,
                                const GameData& game_data,
                                const RankingData& ranking,
                                KeyItemSet& key_items,
                                const Localization& localization,
                                std::vector<AudioCommand>& audio_out,
                                SessionSaveRequests& save_requests) {
    (void)menu_.tick(keys, key_config, audio_out);
    ++key_item_cursor_anim_;

    const bool up_just =
        keys.just_pressed(key_config.p1.up) || keys.just_pressed(key_config.p2.up);
    const bool down_just =
        keys.just_pressed(key_config.p1.down) || keys.just_pressed(key_config.p2.down);
    const bool up_held = keys.phase(key_config.p1.up) == KeyPhase::Held ||
                         keys.phase(key_config.p2.up) == KeyPhase::Held;
    const bool down_held = keys.phase(key_config.p1.down) == KeyPhase::Held ||
                           keys.phase(key_config.p2.down) == KeyPhase::Held;

    if (up_held || down_held) {
        if (key_item_repeat_timer_ < 19) {
            ++key_item_repeat_timer_;
        } else {
            key_item_repeat_timer_ -= 4;
        }
    } else {
        key_item_repeat_timer_ = 0;
    }

    const bool move_up = up_just || (up_held && key_item_repeat_timer_ > 18);
    const bool move_down = down_just || (down_held && key_item_repeat_timer_ > 18);

    if (move_up) {
        for (std::size_t step = 0; step < kKeyItemCount; ++step) {
            key_item_cursor_ = (key_item_cursor_ + kKeyItemCount - 1U) % kKeyItemCount;
            if (key_items.is_owned(key_item_cursor_)) {
                break;
            }
        }
        push_key_item_description(key_item_cursor_, key_items, localization);
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Select));
    }

    if (move_down) {
        for (std::size_t step = 0; step < kKeyItemCount; ++step) {
            key_item_cursor_ = (key_item_cursor_ + 1U) % kKeyItemCount;
            if (key_items.is_owned(key_item_cursor_)) {
                break;
            }
        }
        push_key_item_description(key_item_cursor_, key_items, localization);
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Select));
    }

    // SmashSet Forever intentionally binds slot assignment to number keys 1-8 (not F1-F8).
    static_assert(dik::k8 == dik::k1 + kKeyItemSlotCount - 1U);
    for (std::size_t slot = 0; slot < kKeyItemSlotCount; ++slot) {
        const auto scancode = static_cast<std::uint8_t>(dik::k1 + slot);
        if (keys.just_pressed(scancode)) {
            if (key_items.assign_to_slot(slot, key_item_cursor_)) {
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Poko));
            } else {
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Baw));
            }
        }
    }

    ensure_music(MusicTrack::Select, game_data, audio_out);

    if (keys.just_pressed(dik::kEscape)) {
        save_requests.save_key_items = true;
        saved_window_rect_ = menu_.current_window_rect();
        last_action_ = MenuAction::ReturnToPlayModeSelect;
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Cat2));
        enter_play_mode_select(assets, game_data, ranking, localization, audio_out);
    }
}

void MenuSession::tick_key_conf(const KeyStateTracker& keys,
                                KeyConfig& key_config,
                                const MenuAssets& assets,
                                const GameData& game_data,
                                const Localization& localization,
                                std::vector<AudioCommand>& audio_out,
                                SessionSaveRequests& save_requests) {
    ensure_music(MusicTrack::Select, game_data, audio_out);

    if (key_conf_step_ < 6U) {
        const KeyStateTracker empty_keys;
        (void)menu_.tick(empty_keys, key_config, audio_out);

        if (keys.just_pressed(dik::kEscape) ||
            (backspace_back_enabled_ && keys.just_pressed(dik::kBackspace))) {
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Cat2));
            saved_window_rect_ = menu_.current_window_rect();
            last_action_ = MenuAction::ReturnToTitle;
            enter_title(assets, game_data, localization, audio_out);
            return;
        }

        std::int32_t first_key = -1;
        for (std::size_t sc = 0; sc < kKeyboardKeyCount; ++sc) {
            if (keys.is_down(static_cast<std::uint8_t>(sc))) {
                first_key = static_cast<std::int32_t>(sc);
                break;
            }
        }

        if (first_key < 0) {
            key_conf_release_armed_ = true;
            return;
        }

        if (!key_conf_release_armed_) {
            return;
        }
        key_conf_release_armed_ = false;

        constexpr std::array<std::uint8_t, 23> kForbiddenKeys{{
            dik::kEscape, dik::k1,   dik::k2,   dik::k3,  dik::k4,  dik::k5,
            dik::k6,      dik::k7,   dik::k8,   dik::kReturn,
            dik::kF1,     dik::kF2,  dik::kF3,  dik::kF4, dik::kF5, dik::kF6,
            dik::kF7,     dik::kF8,  dik::kF9,  dik::kF10,
            dik::kF11,    dik::kF12, dik::kNumpadEnter,
        }};
        const bool any_forbidden =
            std::any_of(kForbiddenKeys.begin(),
                        kForbiddenKeys.end(),
                        [&](std::uint8_t fk) { return keys.phase(fk) != KeyPhase::Up; }) ||
            (backspace_back_enabled_ && keys.phase(dik::kBackspace) != KeyPhase::Up);
        if (any_forbidden) {
            if (keys.phase(dik::kEscape) == KeyPhase::Up &&
                keys.phase(dik::kF2) == KeyPhase::Up) {
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Baw));
            }
            return;
        }

        const auto candidate = static_cast<std::uint8_t>(first_key);
        for (std::size_t i = 0; i < key_conf_step_; ++i) {
            if (key_conf_captured_[i] == candidate) {
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Baw));
                return;
            }
        }

        key_conf_captured_[key_conf_step_] = candidate;
        ++key_conf_step_;
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Cat1));

        if (key_conf_step_ == 6U) {
            saved_window_rect_ = menu_.current_window_rect();
            std::vector<MenuItem> items{
                MenuItem{"OK", 0, false},
                MenuItem{"AGAIN", 0, false},
                MenuItem{"EXIT", 0, false},
            };
            menu_.configure(320, 240, saved_window_rect_, std::move(items));
            push_key_conf_menu_description(0U, localization);
        }
        return;
    }

    const MenuUpdateResult res = menu_.tick(keys, key_config, audio_out);
    if (!menu_.is_open() &&
        (keys.just_pressed(dik::kEscape) ||
         (backspace_back_enabled_ && keys.just_pressed(dik::kBackspace)))) {
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Cat2));
        saved_window_rect_ = menu_.current_window_rect();
        last_action_ = MenuAction::ReturnToTitle;
        enter_title(assets, game_data, localization, audio_out);
        return;
    }
    if (res.cursor_changed) {
        push_key_conf_menu_description(menu_.cursor(), localization);
    }
    if (res.cancelled) {
        saved_window_rect_ = menu_.current_window_rect();
        last_action_ = MenuAction::ReturnToTitle;
        enter_title(assets, game_data, localization, audio_out);
        return;
    }
    if (res.confirmed_index.has_value()) {
        saved_window_rect_ = menu_.current_window_rect();
        if (*res.confirmed_index == 0U) {
            // Update ONLY the 6 captured slots; preserve Left/Right & Action1..3 (0x00401506).
            key_config.p1.up = key_conf_captured_[0];
            key_config.p1.down = key_conf_captured_[1];
            key_config.p1.action[0] = key_conf_captured_[2];
            key_config.p2.up = key_conf_captured_[3];
            key_config.p2.down = key_conf_captured_[4];
            key_config.p2.action[0] = key_conf_captured_[5];
            save_requests.save_key_config = true;
            last_action_ = MenuAction::ReturnToTitle;
            enter_title(assets, game_data, localization, audio_out);
        } else if (*res.confirmed_index == 1U) {
            enter_key_conf(assets, game_data, localization, audio_out);
        } else {
            last_action_ = MenuAction::ReturnToTitle;
            enter_title(assets, game_data, localization, audio_out);
        }
    }
}

void MenuSession::tick_vs_menu(const KeyStateTracker& keys,
                               const KeyConfig& key_config,
                               const MenuAssets& assets,
                               const GameplayAssets& gameplay_assets,
                               const std::vector<StageStyle>& stage_styles,
                               const StagePatterns& stage_patterns,
                               const GameData& game_data,
                               const Localization& localization,
                               std::vector<AudioCommand>& audio_out) {
    ensure_music(MusicTrack::Select, game_data, audio_out);
    const MenuUpdateResult res = menu_.tick(keys, key_config, audio_out);
    const bool setup = scene_ == SceneId::VsSetup;
    if (res.cursor_changed && setup) {
        push_vs_menu_description(menu_.cursor(), localization);
    }
    const bool opening_escape = !menu_.is_open() && keys.just_pressed(dik::kEscape);
    if (opening_escape) {
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Cat2));
    }
    const bool exit_vs = !setup && res.confirmed_index &&
                         *res.confirmed_index == (vs_local_available_ ? 2U : 1U);
    if (res.cancelled || opening_escape || exit_vs) {
        saved_window_rect_ = menu_.current_window_rect();
        if (setup) {
            enter_vs_menu(assets, game_data, audio_out);
        } else {
            last_action_ = MenuAction::ReturnToTitle;
            enter_title(assets, game_data, localization, audio_out);
        }
        return;
    }
    if (res.confirmed_index) {
        saved_window_rect_ = menu_.current_window_rect();
        const auto index = *res.confirmed_index;
        if (!setup) {
            vs_cpu_ = !vs_local_available_ || index == 1U;
            enter_vs_setup(game_data, localization, audio_out);
        } else if (index == 0U) {
            enter_vs_game(
                assets, gameplay_assets, stage_styles, stage_patterns, game_data, audio_out);
        } else if (index == 1U) {
            last_action_ = MenuAction::OpenVsRule;
            enter_vs_rule(assets, game_data, localization, audio_out);
        } else if (vs_cpu_ && index == 2U) {
            enter_vs_difficulty();
        } else {
            enter_vs_menu(assets, game_data, audio_out);
        }
    }
}

void MenuSession::tick_vs_rule(const KeyStateTracker& keys,
                               const KeyConfig& key_config,
                               const GameData& game_data,
                               const Localization& localization,
                               std::vector<AudioCommand>& audio_out) {
    ensure_music(MusicTrack::Select, game_data, audio_out);
    const MenuUpdateResult res = menu_.tick(keys, key_config, audio_out);
    if (!menu_.is_open() && keys.just_pressed(dik::kEscape)) {
        vs_settings_[vs_cpu_].rule = static_cast<VsRule>(menu_.cursor());
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Cat2));
        saved_window_rect_ = menu_.current_window_rect();
        last_action_ = MenuAction::ReturnToVsMenu;
        enter_vs_setup(game_data, localization, audio_out);
        return;
    }
    if (res.cursor_changed) {
        push_vs_rule_description(menu_.cursor(), localization);
    }
    if (res.cancelled) {
        // CVsRuleMenu dtor (0x00446437) saves current cursor on ESC as well as Confirm.
        vs_settings_[vs_cpu_].rule = static_cast<VsRule>(menu_.cursor());
        saved_window_rect_ = menu_.current_window_rect();
        last_action_ = MenuAction::ReturnToVsMenu;
        enter_vs_setup(game_data, localization, audio_out);
        return;
    }
    if (res.confirmed_index.has_value()) {
        vs_settings_[vs_cpu_].rule = static_cast<VsRule>(*res.confirmed_index);
        saved_window_rect_ = menu_.current_window_rect();
        last_action_ = MenuAction::ReturnToVsMenu;
        enter_vs_setup(game_data, localization, audio_out);
    }
}

void MenuSession::refresh_description(const RankingData& ranking,
                                      const KeyItemSet& key_items,
                                      const Localization& localization) {
    log_.clear();
    switch (scene_) {
        case SceneId::Title:
            push_title_description(menu_.cursor(), localization);
            break;
        case SceneId::PlayModeSelect:
            push_play_mode_description(menu_.cursor(), ranking, localization);
            break;
        case SceneId::Option:
            push_option_description(option_cursor_, localization);
            break;
        case SceneId::KeyItem:
            push_key_item_description(key_item_cursor_, key_items, localization);
            break;
        case SceneId::KeyConf:
            if (key_conf_step_ < 6U) {
                push_key_conf_intro(localization);
            } else {
                push_key_conf_menu_description(menu_.cursor(), localization);
            }
            break;
        case SceneId::VsSetup:
            push_vs_menu_description(menu_.cursor(), localization);
            break;
        case SceneId::VsRule:
            push_vs_rule_description(menu_.cursor(), localization);
            break;
        case SceneId::VsMenu:
        case SceneId::VsDifficulty:
        case SceneId::Trial:
        case SceneId::VsGame:
            break;
    }
}

void MenuSession::tick(const KeyStateTracker& keys,
                       KeyConfig& key_config,
                       const MenuAssets& assets,
                       const GameplayAssets& gameplay_assets,
                       const std::vector<StageStyle>& stage_styles,
                       const StagePatterns& stage_patterns,
                       GameData& game_data,
                       ForeverConfig& forever_config,
                       RankingData& ranking,
                       KeyItemSet& key_items,
                       Localization& localization,
                       std::vector<AudioCommand>& audio_out,
                       SessionSaveRequests& save_requests,
                       const OverlayTickInput& overlay_input) {
    ++debug_blink_frame_;
    displayed_fps_ = overlay_input.measured_fps;

    // Verified global overlays & mouse easter egg (0x0044291e, 0x00442a52).
    if (keys.just_pressed(dik::kNumpad1) && keys.is_down(dik::kRAlt)) {
        fps_overlay_enabled_ = !fps_overlay_enabled_;
    }
    if (keys.just_pressed(dik::kF11) && keys.is_down(dik::kRAlt)) {
        debug_spinner_enabled_ = !debug_spinner_enabled_;
    }
    if (overlay_input.mouse_left_clicked) {
        const TextKey egg_key = (next_random() % 100U == 0U) ? TextKey::EasterEggMouseRareLeft
                                                             : TextKey::EasterEggMouseCommon;
        push_active_log(egg_key, localization);
    }
    if (overlay_input.mouse_right_clicked) {
        const TextKey egg_key = (next_random() % 100U == 0U) ? TextKey::EasterEggMouseRareRight
                                                             : TextKey::EasterEggMouseCommon;
        push_active_log(egg_key, localization);
    }

    if (keys.just_pressed(dik::kF2)) {
        localization.toggle_language();
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
        save_requests.save_forever_config = true;
        refresh_description(ranking, key_items, localization);
    }

    const bool capturing_key_conf = (scene_ == SceneId::KeyConf && key_conf_step_ < 6U);
    if (!capturing_key_conf && !infinite_items_mode_ &&
        infinite_items_detector_.feed_keyboard(keys)) {
        activate_infinite_items_mode(key_items, localization, audio_out, true);
    }

    // Web/Android: BACKSPACE also opens the pause menu / leaves KEY-ITEM (ESC may be kept by the browser).
    const bool vs_scene = scene_ == SceneId::VsMenu || scene_ == SceneId::VsSetup ||
                          scene_ == SceneId::VsRule || scene_ == SceneId::VsDifficulty ||
                          scene_ == SceneId::VsGame;
    const KeyStateTracker escape_keys = (backspace_back_enabled_ || vs_scene)
        ? keys.with_alias(dik::kBackspace, dik::kEscape)
        : keys;

    if (scene_ == SceneId::Trial) {
        TrialUpdateResult trial_res;
        trial_.tick(escape_keys,
                    key_config,
                    assets,
                    gameplay_assets,
                    stage_styles,
                    stage_patterns,
                    game_data,
                    ranking,
                    key_items,
                    localization,
                    debug_mode_,
                    active_music_,
                    audio_out,
                    trial_res);
        save_requests.save_ranking = save_requests.save_ranking || trial_res.save_ranking;
        save_requests.save_key_items = save_requests.save_key_items || trial_res.save_key_items;
        if (trial_res.request_exit) {
            last_action_ = MenuAction::ReturnToPlayModeSelect;
            enter_play_mode_select(assets, game_data, ranking, localization, audio_out);
        }
        return;
    }

    if (scene_ == SceneId::VsGame) {
        VsUpdateResult vs_res;
        vs_.tick(escape_keys,
                 key_config,
                 assets,
                 gameplay_assets,
                 stage_styles,
                 stage_patterns,
                 game_data,
                 localization,
                 vs_settings_[vs_cpu_].p1_wins,
                 vs_settings_[vs_cpu_].p2_wins,
                 active_music_,
                 audio_out,
                 vs_res);
        if (vs_res.request_exit) {
            last_action_ = MenuAction::ReturnToVsMenu;
            enter_vs_setup(game_data, localization, audio_out);
        }
        return;
    }

    bg_.tick();
    log_.tick();

    if (scene_ == SceneId::Title && !debug_mode_) {
        if (debug_detector_.feed_keyboard(keys)) {
            activate_debug_mode(key_items, localization, audio_out, true);
        }
    }

    if (scene_ == SceneId::Option) {
        tick_option(keys,
                    key_config,
                    assets,
                    game_data,
                    forever_config,
                    localization,
                    audio_out,
                    save_requests);
        return;
    }

    if (scene_ == SceneId::KeyItem) {
        tick_key_item(escape_keys,
                      key_config,
                      assets,
                      game_data,
                      ranking,
                      key_items,
                      localization,
                      audio_out,
                      save_requests);
        return;
    }

    if (scene_ == SceneId::KeyConf) {
        tick_key_conf(keys, key_config, assets, game_data, localization, audio_out, save_requests);
        return;
    }

    if (scene_ == SceneId::VsMenu || scene_ == SceneId::VsSetup) {
        tick_vs_menu(escape_keys,
                     key_config,
                     assets,
                     gameplay_assets,
                     stage_styles,
                     stage_patterns,
                     game_data,
                     localization,
                     audio_out);
        return;
    }

    if (scene_ == SceneId::VsDifficulty) {
        const auto res = menu_.tick(escape_keys, key_config, audio_out);
        if (res.confirmed_index) {
            vs_difficulty_ = static_cast<VsDifficulty>(*res.confirmed_index);
        }
        if (res.confirmed_index || res.cancelled ||
            (!menu_.is_open() && escape_keys.just_pressed(dik::kEscape))) {
            saved_window_rect_ = menu_.current_window_rect();
            enter_vs_setup(game_data, localization, audio_out);
        }
        return;
    }

    if (scene_ == SceneId::VsRule) {
        tick_vs_rule(escape_keys, key_config, game_data, localization, audio_out);
        return;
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
            handle_play_mode_confirm(*res.confirmed_index,
                                     assets,
                                     gameplay_assets,
                                     stage_styles,
                                     stage_patterns,
                                     game_data,
                                     ranking,
                                     key_items,
                                     localization,
                                     audio_out);
        }
    }
}

void MenuSession::render_option(Framebuffer& fb,
                                const MenuAssets& assets,
                                const GameData& game_data,
                                const ForeverConfig& forever_config,
                                const Localization& localization,
                                ITextRenderer* text_renderer) const noexcept {
    const bool simple_mode = game_data.is_simple_mode();
    bg_.render(fb, assets, true, simple_mode);
    log_.render(fb, assets.mini_font, text_renderer);

    // Matches 0x00402e85: rows positioned relative to origin (340, 5) at y +15, +35, +55 (+75 Full Screen).
    constexpr std::int32_t kOriginX = 340;
    constexpr std::int32_t kOriginY = 5;
    // Rows are laid out 20 px apart in display order; a row hidden by the platform leaves no gap.
    for (std::size_t pos = 0; pos < option_row_count(); ++pos) {
        const OptionRow row = option_row_at(pos);
        const std::int32_t y = kOriginY + 15 + static_cast<std::int32_t>(pos) * 20;
        const bool selected = option_cursor_ == pos;
        TextKey label = TextKey::OptionLabelSight;
        std::string value;
        TextColor label_color = selected ? TextColor::Red : TextColor::White;
        TextColor value_color = TextColor::White;
        switch (row) {
            case OptionRow::Sight:
                value = localization.get(game_data.is_sight_type_b() ? TextKey::OptionSightB
                                                                     : TextKey::OptionSightA);
                break;
            case OptionRow::Bgm:
                label = TextKey::OptionLabelBgm;
                value = localization.get(game_data.bgm_enabled ? TextKey::OptionBgmOn
                                                               : TextKey::OptionBgmOff);
                break;
            case OptionRow::Draw:
                label = TextKey::OptionLabelDraw;
                value = localization.get(simple_mode ? TextKey::OptionDrawB : TextKey::OptionDrawA);
                break;
            case OptionRow::Fullscreen:
                label = TextKey::OptionLabelFullscreen;
                value = localization.get(!fullscreen_option_available_ ? TextKey::OptionFullscreenUnavailable
                                         : forever_config.fullscreen   ? TextKey::OptionFullscreenOn
                                                                       : TextKey::OptionFullscreenOff);
                if (!fullscreen_option_available_) {
                    value_color = TextColor::Gray;
                    if (!selected) {
                        label_color = TextColor::Gray;
                    }
                }
                break;
            case OptionRow::Language:
                label = TextKey::OptionLabelLanguage;
                value = "[ " + std::string(localization.language_display_name()) + " ]";
                break;
            case OptionRow::Back:
                label = TextKey::OptionLabelBack;
                break;
        }
        draw_ui_text(fb, assets.mini_font, text_renderer, kOriginX, y, localization.get(label), label_color);
        if (!value.empty()) {
            draw_ui_text(fb, assets.mini_font, text_renderer, kOriginX + 100, y, value, value_color);
        }
    }

    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 450,
                 130,
                 localization.get(TextKey::OptionHintMove),
                 TextColor::Yellow);
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 450,
                 150,
                 localization.get(TextKey::OptionHintSelect),
                 TextColor::Yellow);
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 450,
                 170,
                 localization.get(backspace_back_enabled_ ? TextKey::OptionHintBackBackspace
                                                          : TextKey::OptionHintBack),
                 TextColor::Yellow);
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 450,
                 190,
                 localization.get(TextKey::HintLangToggle),
                 TextColor::Cyan);

    menu_.render(fb, assets);
}

void MenuSession::render_key_item(Framebuffer& fb,
                                  const MenuAssets& assets,
                                  const GameData& game_data,
                                  const KeyItemSet& key_items,
                                  const Localization& localization,
                                  ITextRenderer* text_renderer,
                                  std::optional<std::size_t> highlighted_hotbar_slot) const noexcept {
    // Scene ID 6 omits Panel2 (0x0043ebc8).
    bg_.render(fb, assets, false, game_data.is_simple_mode());
    log_.render(fb, assets.mini_font, text_renderer);

    // Top 8-slot bar at (330, 16) matching CKeyItemManager::DrawSlots (0x00424b17).
    for (std::size_t slot = 0; slot < kKeyItemSlotCount; ++slot) {
        const std::int32_t gap = (slot >= 4U) ? 15 : 0;
        const std::int32_t slot_x = 330 + gap + static_cast<std::int32_t>(slot) * 36;
        constexpr std::int32_t kSlotY = 16;

        const std::int32_t item_idx = key_items.equipped_slots[slot];
        if (item_idx < 0 || static_cast<std::size_t>(item_idx) >= kKeyItemCount) {
            blit_optional_color_key(fb, assets.key_item_null_slot, slot_x, kSlotY);
        } else {
            const auto u_idx = static_cast<std::size_t>(item_idx);
            blit_optional_color_key(fb, assets.key_item_icons[u_idx], slot_x, kSlotY);
            draw_key_item_count(
                fb, assets.mini_font, slot_x, kSlotY, key_items.owned_counts[u_idx]);
        }
    }
    draw_hotbar_slot_highlight(fb, highlighted_hotbar_slot);

    // Isometric felt floor grid (21 cols x 11 rows) matching CField::Draw (0x0041377c, 0x004346c2).
    for (std::int32_t col = 0; col < kFloorGridCols; ++col) {
        for (std::int32_t row = 0; row < kFloorGridRows; ++row) {
            // The KEY-ITEM field has no wall rows: rows 0 and 10 stay empty (no gray bars).
            if (row < 1 || row > 9) {
                continue;
            }
            const std::int32_t tile_x = col * 24 - row * 12 + 122;
            const std::int32_t tile_y = col * 12 + row * 24 - 18;
            const std::optional<BmpImage>* tile = &assets.floor_default;
            if (col == 0 || col == kFloorGridCols - 1) {
                tile = assets.floor_normal00.has_value() ? &assets.floor_normal00 : &assets.floor_default;
            } else {
                tile = assets.floor_keyitem_tile.has_value() ? &assets.floor_keyitem_tile
                                                             : &assets.floor_default;
            }
            blit_optional_color_key(fb, *tile, tile_x, tile_y);
        }
    }

    // 30-item isometric catalog grid at origin (134, -18) matching 0x00424be0.
    constexpr std::int32_t kGridOriginX = 134;
    constexpr std::int32_t kGridOriginY = -18;
    const auto bob_offset = static_cast<std::int32_t>((key_item_cursor_anim_ / 6U) % 4U);
    for (std::size_t i = 0; i < kKeyItemCount; ++i) {
        const auto col_pos = static_cast<std::int32_t>(i % 9U) + 1;
        const auto row_pos = static_cast<std::int32_t>(i / 9U) + 1;
        const std::int32_t base_x = kGridOriginX + col_pos * 48 - row_pos * 24;
        const std::int32_t base_y = kGridOriginY + col_pos * 24 + row_pos * 48;
        const std::int32_t icon_x = base_x - 12;

        if (!key_items.is_owned(i)) {
            blit_optional_color_key(fb, assets.key_item_null_slot, icon_x, base_y);
        } else if (key_items.is_equipped(i)) {
            blit_optional_color_key(fb, assets.key_item_equipped_icons[i], icon_x, base_y);
        } else {
            blit_optional_color_key(fb, assets.key_item_icons[i], icon_x, base_y);
            draw_key_item_count(fb, assets.mini_font, icon_x, base_y, key_items.owned_counts[i]);
        }

        if (i == key_item_cursor_) {
            blit_optional_color_key(fb, assets.key_item_cursor, base_x - 2, base_y - bob_offset);
        }
    }

    menu_.render(fb, assets);

    // Controls legend matching 0x004028be with SmashSet Forever 1-8 and F2 bindings.
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 430,
                 70,
                 localization.get(TextKey::KeyItemHintSelect),
                 TextColor::Yellow);
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 430,
                 90,
                 localization.get(TextKey::KeyItemHintAssign),
                 TextColor::Yellow);
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 430,
                 110,
                 localization.get(TextKey::HintLangToggle),
                 TextColor::Cyan);
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 430,
                 130,
                 localization.get(backspace_back_enabled_ ? TextKey::KeyItemHintSaveBackspace
                                                          : TextKey::KeyItemHintSave),
                 TextColor::Yellow);
}

void MenuSession::render_key_conf(Framebuffer& fb,
                                  const MenuAssets& assets,
                                  const GameData& game_data,
                                  const Localization& localization,
                                  ITextRenderer* text_renderer) const noexcept {
    const bool simple_mode = game_data.is_simple_mode();
    bg_.render(fb, assets, true, simple_mode);
    log_.render(fb, assets.mini_font, text_renderer);

    // Matches 0x004017d6: rows at origin (430, 5), local Y = 20..120 (screen Y = 25..125).
    constexpr std::array<TextKey, 6> kRowLabels{{
        TextKey::KeyConfLabelP1Up,
        TextKey::KeyConfLabelP1Down,
        TextKey::KeyConfLabelP1Action,
        TextKey::KeyConfLabelP2Up,
        TextKey::KeyConfLabelP2Down,
        TextKey::KeyConfLabelP2Action,
    }};
    for (std::size_t i = 0; i < kRowLabels.size(); ++i) {
        const std::int32_t row_y = 25 + static_cast<std::int32_t>(i) * 20;
        const TextColor color = (i == key_conf_step_) ? TextColor::Red : TextColor::White;
        draw_ui_text(fb,
                     assets.mini_font,
                     text_renderer,
                     430,
                     row_y,
                     localization.get(kRowLabels[i]),
                     color);
        const TextKey status_key = (i < key_conf_step_) ? TextKey::KeyConfStatusOk
                                                        : TextKey::KeyConfStatusPending;
        draw_ui_text(fb,
                     assets.mini_font,
                     text_renderer,
                     550,
                     row_y,
                     localization.get(status_key),
                     color);
    }

    menu_.render(fb, assets);
}

void MenuSession::render(Framebuffer& fb,
                         const MenuAssets& assets,
                         const GameplayAssets& gameplay_assets,
                         const GameData& game_data,
                         const ForeverConfig& forever_config,
                         const KeyItemSet& key_items,
                         const Localization& localization,
                         ITextRenderer* text_renderer,
                         std::optional<std::size_t> highlighted_hotbar_slot) const noexcept {
    fb.clear(Color32{0, 0, 0, 255});

    switch (scene_) {
        case SceneId::Option:
            render_option(fb, assets, game_data, forever_config, localization, text_renderer);
            break;
        case SceneId::KeyItem:
            render_key_item(fb,
                            assets,
                            game_data,
                            key_items,
                            localization,
                            text_renderer,
                            highlighted_hotbar_slot);
            break;
        case SceneId::KeyConf:
            render_key_conf(fb, assets, game_data, localization, text_renderer);
            break;
        case SceneId::Trial:
            trial_.render(fb,
                          assets,
                          gameplay_assets,
                          game_data,
                          key_items,
                          text_renderer,
                          highlighted_hotbar_slot);
            break;
        case SceneId::VsGame: {
            const auto& settings = vs_settings_[vs_cpu_];
            vs_.render(fb, assets, gameplay_assets, game_data, settings.p1_wins,
                       settings.p2_wins, text_renderer);
            break;
        }
        case SceneId::VsMenu:
        case SceneId::VsSetup:
        case SceneId::VsDifficulty:
        case SceneId::VsRule: {
            const bool simple_mode = game_data.is_simple_mode();
            bg_.render(fb, assets, true, simple_mode);
            log_.render(fb, assets.mini_font, text_renderer);
            const BitmapFont& hud_font =
                assets.font_m1.valid() ? assets.font_m1 : gameplay_assets.font_m1;
            const auto& settings = vs_settings_[vs_cpu_];
            if (scene_ != SceneId::VsMenu) {
                draw_vs_hud(fb, hud_font, settings.rule, settings.p1_wins, settings.p2_wins, vs_cpu_);
            }
            menu_.render(fb, assets);
            break;
        }
        case SceneId::Title:
        case SceneId::PlayModeSelect:
        default: {
            const bool simple_mode = game_data.is_simple_mode();
            bg_.render(fb, assets, true, simple_mode);
            log_.render(fb, assets.mini_font, text_renderer);
            menu_.render(fb, assets);

            if (scene_ == SceneId::Title) {
                if (!simple_mode && assets.title_logo.has_value()) {
                    fb.blit_image_color_key(
                        *assets.title_logo,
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

                {
                    // Original version label (e.g. "ver.2.3") + our engine version, right-aligned to the
                    // original label's right edge (565 + 7 glyphs * 8 px).
                    const std::string label = std::string(localization.get(TextKey::TitleVersion)) +
                                              " forever " + std::string(build_info::kAppVersionLabel);
                    constexpr std::int32_t kRightEdge = 565 + 7 * 8;
                    draw_ui_text(fb,
                                 assets.mini_font,
                                 text_renderer,
                                 kRightEdge - utf8_text_width(label),
                                 455,
                                 label,
                                 TextColor::White);
                }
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
            break;
        }
    }

    if (fps_overlay_enabled_) {
        const std::string fps_text = "FPS : " + std::to_string(displayed_fps_);
        draw_ui_text(
            fb, assets.mini_font, text_renderer, 550, 20, fps_text, TextColor::White);
    }

    // Flashing corner indicator at (624, 464) matching 0x00442a52 (debug unlock or RAlt+F11).
    if (debug_mode_ || debug_spinner_enabled_) {
        constexpr std::array<TextColor, 4> kBlinkColors{{
            TextColor::Yellow,
            TextColor::Red,
            TextColor::LightBlue,
            TextColor::Green,
        }};
        const Color32 dot_color = text_color_rgb(kBlinkColors[debug_blink_frame_ % 4U]);
        fb.fill_rect(Rect{623, 463, 10, 10}, kColorKeyBlack);
        fb.fill_rect(Rect{624, 464, 8, 8}, dot_color);
    }

    if (infinite_items_mode_) {
        constexpr std::array<TextColor, 2> kCheatColors{{
            TextColor::Cyan,
            TextColor::Green,
        }};
        const Color32 dot_color = text_color_rgb(kCheatColors[(debug_blink_frame_ / 8U) % 2U]);
        fb.fill_rect(Rect{611, 463, 10, 10}, kColorKeyBlack);
        fb.fill_rect(Rect{612, 464, 8, 8}, dot_color);
    }
}

}  // namespace smashset
