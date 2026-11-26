#include "game/scenes.hpp"

#include <string>
#include <vector>

namespace smashset {

namespace {

constexpr Color32 kColorKeyBlack{0, 0, 0, 255};
constexpr std::size_t kTitleBgIndex = 2;
constexpr std::size_t kOptionItemCount = 3;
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
    debug_blink_frame_ = 0;
    rng_state_ = (rng_seed == 0U) ? 0x534D5348U : rng_seed;

    enter_title(assets, game_data, localization, audio_out);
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
    if (cursor == 1U) {
        line0 = TextKey::DescOptionBgm0;
        line1 = TextKey::DescOptionBgm1;
        line2 = TextKey::DescOptionBgm2;
    } else if (cursor == 2U) {
        line0 = TextKey::DescOptionDraw0;
        line1 = TextKey::DescOptionDraw1;
        line2 = TextKey::DescOptionDraw2;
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
            saved_window_rect_ = menu_.current_window_rect();
            last_action_ = MenuAction::OpenOption;
            enter_option(assets, game_data, localization, audio_out);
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
            saved_window_rect_ = menu_.current_window_rect();
            menu_.close_from(saved_window_rect_, 320, 200);
            scene_ = SceneId::Trial;
            last_action_ = MenuAction::StartTrial;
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
                        audio_out);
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
                              const Localization& localization,
                              std::vector<AudioCommand>& audio_out,
                              SessionSaveRequests& save_requests) {
    (void)menu_.tick(keys, key_config, audio_out);

    const bool up_just =
        keys.just_pressed(key_config.p1.up) || keys.just_pressed(key_config.p2.up);
    if (up_just) {
        option_cursor_ = (option_cursor_ + kOptionItemCount - 1U) % kOptionItemCount;
        push_option_description(option_cursor_, localization);
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Select));
    }

    const bool down_just =
        keys.just_pressed(key_config.p1.down) || keys.just_pressed(key_config.p2.down);
    if (down_just) {
        option_cursor_ = (option_cursor_ + 1U) % kOptionItemCount;
        push_option_description(option_cursor_, localization);
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Select));
    }

    const bool confirm = keys.just_pressed(key_config.p1.action[0]) ||
                         keys.just_pressed(key_config.p2.action[0]) ||
                         keys.just_pressed(dik::kReturn);
    if (confirm) {
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Cat1));
        if (option_cursor_ == 0U) {
            game_data.toggle_sight_type();
        } else if (option_cursor_ == 1U) {
            game_data.toggle_bgm();
        } else {
            game_data.toggle_simple_mode();
        }
    }

    ensure_music(MusicTrack::Select, game_data, audio_out);

    if (keys.just_pressed(dik::kEscape)) {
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
        case SceneId::Trial:
            break;
    }
}

void MenuSession::tick(const KeyStateTracker& keys,
                       const KeyConfig& key_config,
                       const MenuAssets& assets,
                       const GameplayAssets& gameplay_assets,
                       const std::vector<StageStyle>& stage_styles,
                       const StagePatterns& stage_patterns,
                       GameData& game_data,
                       RankingData& ranking,
                       KeyItemSet& key_items,
                       Localization& localization,
                       std::vector<AudioCommand>& audio_out,
                       SessionSaveRequests& save_requests) {
    ++debug_blink_frame_;

    if (keys.just_pressed(dik::kF2)) {
        localization.toggle_language();
        audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
        save_requests.save_forever_config = true;
        refresh_description(ranking, key_items, localization);
    }

    if (!infinite_items_mode_ && infinite_items_detector_.feed_keyboard(keys)) {
        activate_infinite_items_mode(key_items, localization, audio_out, true);
    }

    if (scene_ == SceneId::Trial) {
        TrialUpdateResult trial_res;
        trial_.tick(keys,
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

    bg_.tick();
    log_.tick();

    if (scene_ == SceneId::Title && !debug_mode_) {
        if (debug_detector_.feed_keyboard(keys)) {
            activate_debug_mode(key_items, localization, audio_out, true);
        }
    }

    if (scene_ == SceneId::Option) {
        tick_option(keys, key_config, assets, game_data, localization, audio_out, save_requests);
        return;
    }

    if (scene_ == SceneId::KeyItem) {
        tick_key_item(keys,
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
                                const Localization& localization,
                                ITextRenderer* text_renderer) const noexcept {
    const bool simple_mode = game_data.is_simple_mode();
    bg_.render(fb, assets, true, simple_mode);
    log_.render(fb, assets.mini_font, text_renderer);

    // Matches 0x00402e85: rows positioned relative to origin (340, 5) at y +15, +35, +55.
    constexpr std::int32_t kOriginX = 340;
    constexpr std::int32_t kOriginY = 5;
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 kOriginX,
                 kOriginY + 15,
                 localization.get(TextKey::OptionLabelSight),
                 option_cursor_ == 0U ? TextColor::Red : TextColor::White);
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 kOriginX,
                 kOriginY + 35,
                 localization.get(TextKey::OptionLabelBgm),
                 option_cursor_ == 1U ? TextColor::Red : TextColor::White);
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 kOriginX,
                 kOriginY + 55,
                 localization.get(TextKey::OptionLabelDraw),
                 option_cursor_ == 2U ? TextColor::Red : TextColor::White);

    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 kOriginX + 100,
                 kOriginY + 15,
                 localization.get(game_data.is_sight_type_b() ? TextKey::OptionSightB
                                                              : TextKey::OptionSightA),
                 TextColor::White);
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 kOriginX + 100,
                 kOriginY + 35,
                 localization.get(game_data.bgm_enabled ? TextKey::OptionBgmOn
                                                        : TextKey::OptionBgmOff),
                 TextColor::White);
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 kOriginX + 100,
                 kOriginY + 55,
                 localization.get(simple_mode ? TextKey::OptionDrawB : TextKey::OptionDrawA),
                 TextColor::White);

    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 450,
                 90,
                 localization.get(TextKey::OptionHintMove),
                 TextColor::Yellow);
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 450,
                 110,
                 localization.get(TextKey::OptionHintSelect),
                 TextColor::Yellow);
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 450,
                 130,
                 localization.get(TextKey::OptionHintBack),
                 TextColor::Yellow);
    draw_ui_text(fb,
                 assets.mini_font,
                 text_renderer,
                 450,
                 150,
                 localization.get(TextKey::HintLangToggle),
                 TextColor::Cyan);

    menu_.render(fb, assets);
}

void MenuSession::render_key_item(Framebuffer& fb,
                                  const MenuAssets& assets,
                                  const GameData& game_data,
                                  const KeyItemSet& key_items,
                                  const Localization& localization,
                                  ITextRenderer* text_renderer) const noexcept {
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

    // Isometric felt floor grid (21 cols x 11 rows) matching CField::Draw (0x0041377c, 0x004346c2).
    for (std::int32_t col = 0; col < kFloorGridCols; ++col) {
        for (std::int32_t row = 0; row < kFloorGridRows; ++row) {
            const std::int32_t tile_x = col * 24 - row * 12 + 122;
            const std::int32_t tile_y = col * 12 + row * 24 - 18;
            const std::optional<BmpImage>* tile = &assets.floor_default;
            if (row >= 1 && row <= 9) {
                if (col == 0 || col == kFloorGridCols - 1) {
                    tile = assets.floor_normal00.has_value() ? &assets.floor_normal00
                                                             : &assets.floor_default;
                } else {
                    tile = assets.floor_keyitem_tile.has_value() ? &assets.floor_keyitem_tile
                                                                 : &assets.floor_default;
                }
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
                 localization.get(TextKey::KeyItemHintSave),
                 TextColor::Yellow);
}

void MenuSession::render(Framebuffer& fb,
                         const MenuAssets& assets,
                         const GameplayAssets& gameplay_assets,
                         const GameData& game_data,
                         const KeyItemSet& key_items,
                         const Localization& localization,
                         ITextRenderer* text_renderer) const noexcept {
    fb.clear(Color32{0, 0, 0, 255});

    switch (scene_) {
        case SceneId::Option:
            render_option(fb, assets, game_data, localization, text_renderer);
            break;
        case SceneId::KeyItem:
            render_key_item(fb, assets, game_data, key_items, localization, text_renderer);
            break;
        case SceneId::Trial:
            trial_.render(fb, assets, gameplay_assets, game_data, key_items, text_renderer);
            break;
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
            break;
        }
    }

    // Flashing corner indicator at (624, 464) matching 0x00442a52 when debug unlock is active.
    if (debug_mode_) {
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
