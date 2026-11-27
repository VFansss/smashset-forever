#include "game/trial/trial_session.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace smashset {

namespace {

[[nodiscard]] const ModeRanking& mode_ranking_for(const RankingData& r,
                                                  SinglePlayMode mode) noexcept {
    switch (mode) {
        case SinglePlayMode::Speed: return r.speed;
        case SinglePlayMode::Panic: return r.panic;
        case SinglePlayMode::Gun: return r.gun;
        case SinglePlayMode::Trial:
        default: return r.trial;
    }
}

[[nodiscard]] ModeRanking& mode_ranking_for(RankingData& r, SinglePlayMode mode) noexcept {
    switch (mode) {
        case SinglePlayMode::Speed: return r.speed;
        case SinglePlayMode::Panic: return r.panic;
        case SinglePlayMode::Gun: return r.gun;
        case SinglePlayMode::Trial:
        default: return r.trial;
    }
}

}  // namespace

void TrialSession::log_localized(TextKey key,
                                 const Localization& localization,
                                 TextColor color) {
    log_.push_line(std::string(localization.get(key)), color);
}

void TrialSession::push_notice(TextKey key,
                               const Localization& localization,
                               TextColor color) {
    log_localized(key, localization, color);
}

void TrialSession::refill_charges_for_infinite_items(const KeyItemSet& key_items) noexcept {
    for (std::size_t i = 0; i < kKeyItemCount; ++i) {
        remaining_charges_[i] = std::max(remaining_charges_[i], key_items.owned_counts[i]);
    }
}

std::int32_t TrialSession::item_drop_denom_for_stage() const noexcept {
    switch (mode_) {
        case SinglePlayMode::Speed: return 60;
        case SinglePlayMode::Panic: return 5;
        case SinglePlayMode::Gun: return 25;
        case SinglePlayMode::Trial:
        default:
            if (current_stage_ <= 2) {
                return 80;
            }
            if (current_stage_ <= 9) {
                return 65;
            }
            if (current_stage_ <= 19) {
                return 50;
            }
            return 40;
    }
}

std::int32_t TrialSession::max_active_items_for_stage() const noexcept {
    if (mode_ != SinglePlayMode::Trial) {
        return 1000;
    }
    if (current_stage_ <= 2) {
        return 1;
    }
    if (current_stage_ <= 9) {
        return 2;
    }
    if (current_stage_ <= 19) {
        return 3;
    }
    return 1000;
}

void TrialSession::add_score(std::int32_t delta) noexcept {
    score_ += delta;
}

void TrialSession::add_paddle_life(std::int32_t delta,
                                   std::vector<AudioCommand>& audio_out) noexcept {
    if (delta <= 0) {
        if (paddle_.life + delta < 1) {
            paddle_.life = 0;
        } else {
            paddle_.life += delta;
            if (paddle_.life == 1) {
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Pinch));
            }
        }
    } else {
        paddle_.life = std::min<std::int32_t>(9, paddle_.life + delta);
    }
}

void TrialSession::activate_gauge(GaugeKind kind) noexcept {
    const auto idx = static_cast<std::size_t>(kind);
    paddle_.gauges[idx].remaining = paddle_.gauges[idx].max_duration;
    if (std::find(paddle_.active_gauge_order.begin(),
                  paddle_.active_gauge_order.end(),
                  kind) == paddle_.active_gauge_order.end()) {
        paddle_.active_gauge_order.push_back(kind);
    }
}

std::int32_t TrialSession::remaining_marble_count() const noexcept {
    std::int32_t count = 0;
    for (const auto& col : grid_) {
        for (const auto& t : col) {
            for (const Block& b : t.stack) {
                if (b.alive && b.kind == BlockKind::Marble) {
                    ++count;
                }
            }
        }
    }
    return count;
}

std::int32_t TrialSession::remaining_breakable_block_count() const noexcept {
    std::int32_t count = 0;
    for (const auto& col : grid_) {
        for (const auto& t : col) {
            for (const Block& b : t.stack) {
                if (b.alive && b.is_breakable_count()) {
                    ++count;
                }
            }
        }
    }
    return count;
}

std::int32_t TrialSession::remaining_goki_block_count() const noexcept {
    std::int32_t count = 0;
    for (const auto& col : grid_) {
        for (const auto& t : col) {
            for (const Block& b : t.stack) {
                if (b.alive && b.kind == BlockKind::Goki) {
                    ++count;
                }
            }
        }
    }
    return count;
}

std::int32_t TrialSession::remaining_boss_count() const noexcept {
    std::int32_t count = 0;
    for (const EnemyEntity& e : enemies_) {
        if (e.alive && is_boss_counter_enemy(e.kind)) {
            ++count;
        }
    }
    return count;
}

std::int32_t TrialSession::active_key_item_pickup_count() const noexcept {
    std::int32_t count = 0;
    for (const FallingItem& item : items_) {
        if (item.alive && item.is_key_item()) {
            ++count;
        }
    }
    return count;
}

std::int32_t TrialSession::total_movable_count() const noexcept {
    std::int32_t count = 0;
    for (const Ball& b : balls_) {
        if (b.alive) {
            ++count;
        }
    }
    for (const Bullet& bu : bullets_) {
        if (bu.alive) {
            ++count;
        }
    }
    for (const EnemyEntity& e : enemies_) {
        if (e.alive) {
            ++count;
        }
    }
    return count;
}

void TrialSession::load_stage(std::int32_t stage,
                              const GameplayAssets& gameplay_assets,
                              const std::vector<StageStyle>& styles,
                              const StagePatterns& patterns,
                              const KeyItemSet& key_items,
                              const Localization& localization) {
    current_stage_ = stage;
    scene_ticks_ = 0;
    ryman4_wait_state_ = true;
    bullets_.clear();
    items_.clear();
    lower_effects_.clear();
    upper_effects_.clear();

    if (key_item_drop_lockout_ > 0) {
        --key_item_drop_lockout_;
    }

    stage_timer_ = (stage > 0 && stage % 10 == 0)
                       ? boss_stage_time_limit_for_mode(mode_, stage)
                       : normal_stage_time_limit_for_mode(mode_);
    time_over_item_miss_dropped_ = false;
    goki_all_clear_triggered_ = false;

    stage_info_ =
        generate_trial_stage(stage, styles, patterns, key_items, rng_, grid_, enemies_, mode_);
    stage_had_goki_ = stage_info_.stage_had_goki;

    const std::int32_t initial_marbles = remaining_marble_count();
    const std::int32_t initial_breakables = remaining_breakable_block_count();
    all_clear_bonus_awarded_ = (initial_breakables <= initial_marbles);

    for (const TextKey msg : stage_info_.stage_logs) {
        log_localized(msg, localization, TextColor::Yellow);
    }

    // Spawn or reset P1 balls preserving speed across stages (0x00411776).
    const bool big_ball = key_items.is_equipped(23U);
    const double ball_w = big_ball
                              ? (gameplay_assets.big_ball.has_value()
                                     ? static_cast<double>(gameplay_assets.big_ball->width)
                                     : 27.0)
                              : (gameplay_assets.ball.has_value()
                                     ? static_cast<double>(gameplay_assets.ball->width)
                                     : 18.0);
    const double ball_radius = (ball_w * kInvSqrt5) * 0.5 + 1.0;

    if (balls_.empty()) {
        Ball primary;
        primary.x = kP1BarX - ball_radius;
        primary.y = paddle_.y;
        primary.prev_x = primary.x;
        primary.prev_y = primary.y;
        primary.base_speed = initial_ball_speed_for_mode(mode_);
        primary.radius = ball_radius;
        primary.owner = 3;
        primary.is_big = big_ball;
        balls_.push_back(primary);

        if (key_items.is_equipped(24U)) {  // 2ndBall
            Ball extra = primary;
            extra.owner = 0;  // Non-damaging to P1 on back wall miss.
            balls_.push_back(extra);
        }
    } else {
        for (Ball& b : balls_) {
            b.x = kP1BarX - b.radius - 1e-7;
            b.y = paddle_.y;
            b.prev_x = b.x;
            b.prev_y = b.y;
            b.vx = 0.0;
            b.vy = 0.0;
            b.smash_timer = 0;
            b.mass = b.base_mass;
            b.endless_timer = 0;
            b.alive = true;
        }
    }

    paddle_.serve_timer = 180;
    paddle_.sight.visible = true;
    paddle_.sight.angle = kSightP1CenterAngle;
    spawn_ready_go_effect(upper_effects_);
}

void TrialSession::update_trial_bgm(const GameData& game_data,
                                    std::optional<MusicTrack>& active_music,
                                    std::vector<AudioCommand>& audio_out) const {
    if (!game_data.bgm_enabled) {
        if (active_music.has_value()) {
            audio_out.push_back(AudioCommand::stop_music());
            active_music.reset();
        }
        return;
    }

    MusicTrack target = MusicTrack::Bgm1;
    if (current_stage_ % 10 == 0) {
        bool use_boss2 = false;
        switch (mode_) {
            case SinglePlayMode::Speed:
            case SinglePlayMode::Panic:
                use_boss2 = (current_stage_ >= 20);
                break;
            case SinglePlayMode::Gun:
                use_boss2 = (current_stage_ >= 30);
                break;
            case SinglePlayMode::Trial:
            default:
                use_boss2 = (current_stage_ == 30 || current_stage_ >= 60);
                break;
        }
        target = use_boss2 ? MusicTrack::Boss2 : MusicTrack::Boss1;
    } else if (current_stage_ % 10 == 5) {
        target = MusicTrack::Bgm2;
    }

    if (active_music != target) {
        if (active_music.has_value()) {
            audio_out.push_back(AudioCommand::stop_music());
        }
        audio_out.push_back(AudioCommand::play_music(target, true));
        active_music = target;
    }
}

void TrialSession::init(const MenuAssets& menu_assets,
                        const GameplayAssets& gameplay_assets,
                        const std::vector<StageStyle>& styles,
                        const StagePatterns& patterns,
                        const RankingData& ranking,
                        const KeyItemSet& key_items,
                        const GameData& game_data,
                        const Localization& localization,
                        bool debug_mode,
                        std::uint32_t rng_seed,
                        std::optional<MusicTrack>& active_music,
                        std::vector<AudioCommand>& audio_out,
                        SinglePlayMode mode) {
    (void)debug_mode;
    mode_ = mode;
    rng_ = TrialRng(rng_seed == 0U ? 0x534D5348U : rng_seed);
    phase_ = TrialPhase::Playing;
    target_stages_ = mode_ranking_for(ranking, mode_).cleared
                         ? kTrialEndlessTargetStages
                         : default_target_stages_for_mode(mode_);
    score_ = 0;
    scene_ticks_ = 0;
    phase_ticks_ = 0;
    total_ticks_ = 0;
    key_item_drop_lockout_ = 2;
    milestone_500k_triggered_ = false;
    milestone_1m_triggered_ = false;
    stage_end_processed_ = false;
    paused_music_.reset();

    for (std::size_t i = 0; i < kKeyItemCount; ++i) {
        remaining_charges_[i] = key_items.owned_counts[i];
    }

    paddle_ = PaddleState{};
    balls_.clear();
    bullets_.clear();
    items_.clear();
    enemies_.clear();
    lower_effects_.clear();
    upper_effects_.clear();
    log_.clear();

    const auto bg_idx = static_cast<std::size_t>(rng_.next_int(static_cast<std::int32_t>(kBackgroundTileCount)));
    const auto dir = static_cast<std::uint8_t>(rng_.next_int(4));
    bg_.reset(menu_assets.resolve_bg_tile(bg_idx), dir);

    const std::int32_t start_stage =
        (mode_ == SinglePlayMode::Trial && key_items.is_equipped(20U)) ? 16 : 1;  // ShortCut
    load_stage(start_stage, gameplay_assets, styles, patterns, key_items, localization);
    hud_ = TrialHud{};
    hud_.stage = current_stage_;
    hud_.prev_stage = current_stage_;
    hud_.speed = static_cast<std::int32_t>(initial_ball_speed_for_mode(mode_) * 1000.0);
    hud_.prev_speed = hud_.speed;

    if (game_data.bgm_enabled) {
        if (active_music != MusicTrack::Bgm1) {
            if (active_music.has_value()) {
                audio_out.push_back(AudioCommand::stop_music());
            }
            audio_out.push_back(AudioCommand::play_music(MusicTrack::Bgm1, true));
            active_music = MusicTrack::Bgm1;
        }
    } else if (active_music.has_value()) {
        audio_out.push_back(AudioCommand::stop_music());
        active_music.reset();
    }
}

void TrialSession::tick_time_over(const KeyItemSet& key_items,
                                  const Localization& localization,
                                  std::vector<AudioCommand>& audio_out) {
    --stage_timer_;
    switch (stage_timer_) {
        case 1200:
            log_localized(TextKey::LogTimeWarn20, localization, TextColor::Red);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            break;
        case 600:
            log_localized(TextKey::LogTimeWarn10, localization, TextColor::Red);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            break;
        case 540:
            log_localized(TextKey::LogTimeWarn9, localization, TextColor::Red);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            break;
        case 480:
            log_localized(TextKey::LogTimeWarn8, localization, TextColor::Red);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            break;
        case 420:
            log_localized(TextKey::LogTimeWarn7, localization, TextColor::Red);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            break;
        case 360:
            log_localized(TextKey::LogTimeWarn6, localization, TextColor::Red);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            break;
        case 300:
            log_localized(TextKey::LogTimeWarn5, localization, TextColor::Red);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            break;
        case 240:
            log_localized(TextKey::LogTimeWarn4, localization, TextColor::Red);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            break;
        case 180:
            log_localized(TextKey::LogTimeWarn3, localization, TextColor::Red);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            break;
        case 120:
            log_localized(TextKey::LogTimeWarn2, localization, TextColor::Red);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            break;
        case 60:
            log_localized(TextKey::LogTimeWarn1, localization, TextColor::Red);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::Pi));
            break;
        case 0:
            log_localized(TextKey::LogTimeOver, localization, TextColor::Red);
            audio_out.push_back(AudioCommand::play_sfx(SfxId::ItemDeath));
            break;
        default:
            break;
    }

    if (stage_timer_ < 0) {
        if (stage_timer_ == -1800 && !time_over_item_miss_dropped_ &&
            key_items.owned_counts[22] < kKeyItemCatalog[22].max_count) {
            time_over_item_miss_dropped_ = true;
            log_localized(TextKey::LogTimeOverTooLong, localization, TextColor::Yellow);
            log_localized(TextKey::LogKeyItemSpawned, localization, TextColor::Yellow);
            const double ry = static_cast<double>((rng_.next_int(9) + 1) * 12 + 6);
            spawn_item_with_pattern(18.0, ry, 15 + 22, 0, 1, -1, &audio_out);
            return;
        }
        if ((stage_timer_ % 10) == 0) {
            const std::int32_t item_id = (rng_.next_int(3) == 0) ? 14 : 7;  // Lock (1) vs Damage1 (2)
            const double ry = static_cast<double>((rng_.next_int(9) + 1) * 12 + 6);
            spawn_random_item(18.0, ry, item_id, 1, &audio_out);
        }
    }
}

void TrialSession::tick(const KeyStateTracker& keys,
                        const KeyConfig& key_config,
                        const MenuAssets& menu_assets,
                        const GameplayAssets& gameplay_assets,
                        const std::vector<StageStyle>& styles,
                        const StagePatterns& patterns,
                        const GameData& game_data,
                        RankingData& ranking,
                        KeyItemSet& key_items,
                        const Localization& localization,
                        bool debug_mode,
                        std::optional<MusicTrack>& active_music,
                        std::vector<AudioCommand>& audio_out,
                        TrialUpdateResult& result_out) {
    ++total_ticks_;
    ++debug_blink_frame_;

    if (!game_data.is_simple_mode() && phase_ != TrialPhase::PausedAbort) {
        bg_.tick();
    }
    log_.tick();

    if (phase_ == TrialPhase::Playing) {
        if (debug_mode && (keys.is_down(dik::kLControl) || keys.is_down(dik::kRControl))) {
            if (keys.just_pressed(dik::kM)) {
                load_stage(current_stage_ + 1, gameplay_assets, styles, patterns, key_items, localization);
                return;
            }
            if (keys.just_pressed(dik::kN)) {
                load_stage(current_stage_ + 9, gameplay_assets, styles, patterns, key_items, localization);
                return;
            }
        }

        if (keys.just_pressed(dik::kEscape)) {
            phase_ = TrialPhase::PausedAbort;
        } else {
            ++scene_ticks_;
            tick_hotbar_keys(keys, key_items, localization, audio_out);
            tick_paddle_and_sight(keys, key_config, game_data, localization, audio_out);
            tick_tiles_and_blocks(key_items, localization, audio_out);
            tick_falling_items(key_items, localization, audio_out);
            tick_enemies(key_items, localization, audio_out);
            tick_balls_and_bullets(key_items, localization, audio_out);
            tick_time_over(key_items, localization, audio_out);

            if (scene_ticks_ > 279) {
                update_trial_bgm(game_data, active_music, audio_out);
            }

            if (paddle_.life <= 0) {
                phase_ = TrialPhase::GameOver;
            } else {
                const std::int32_t marbles = remaining_marble_count();
                const std::int32_t breakables = remaining_breakable_block_count();
                const std::int32_t bosses = remaining_boss_count();
                const std::int32_t key_pickups = active_key_item_pickup_count();

                if (!all_clear_bonus_awarded_ && marbles == breakables) {
                    all_clear_bonus_awarded_ = true;
                    add_score(10000);
                    log_localized(TextKey::LogAllClearBonus, localization, TextColor::Yellow);
                    audio_out.push_back(AudioCommand::play_sfx(SfxId::AllClear));
                }

                check_hidden_milestones(key_items, key_pickups, localization, audio_out);

                if (marbles == 0 && bosses == 0 && key_pickups == 0) {
                    if (active_music.has_value()) {
                        audio_out.push_back(AudioCommand::stop_music());
                        active_music.reset();
                    }
                    scene_ticks_ = 0;
                    if (current_stage_ == target_stages_) {
                        phase_ = TrialPhase::GameClear;
                    } else {
                        log_localized(TextKey::LogStageClear, localization, TextColor::Green);
                        audio_out.push_back(AudioCommand::play_sfx(SfxId::Clear));
                        load_stage(current_stage_ + 1,
                                   gameplay_assets,
                                   styles,
                                   patterns,
                                   key_items,
                                   localization);
                    }
                }
            }
        }
    } else {
        ++phase_ticks_;
        if (phase_ == TrialPhase::GameClear) {
            spawn_star3_particle(upper_effects_, 320.0, -60.0, rng_.next_int(7), 0.08, rng_);
            if (rng_.next_int(500) == 0) {
                spawn_ryman_effect(upper_effects_, 320.0, -60.0, rng_);
            }
        }
    }

    if (phase_ != TrialPhase::PausedAbort) {
        tick_effects(lower_effects_, rng_, &audio_out);
        tick_effects(upper_effects_, rng_, &audio_out);
        for (auto& col : grid_) {
            for (FieldTile& t : col) {
                tick_effects(t.local_effects, rng_, &audio_out);
            }
        }
    }

    double max_spd = initial_ball_speed_for_mode(mode_);
    for (const Ball& b : balls_) {
        max_spd = std::max(max_spd, b.base_speed);
    }
    hud_.update(current_stage_, score_, max_spd);

    if (phase_ != TrialPhase::Playing) {
        if (!stage_end_processed_) {
            stage_end_processed_ = true;
            if (phase_ == TrialPhase::GameOver) {
                record_mode_ranking(
                    mode_ranking_for(ranking, mode_), current_stage_, score_, hud_.speed, false);
                result_out.save_ranking = true;
                result_out.save_key_items = true;
                log_localized(TextKey::LogGameOver, localization, TextColor::Red);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::GameOver));
                if (active_music.has_value()) {
                    audio_out.push_back(AudioCommand::stop_music());
                    active_music.reset();
                }
                end_menu_.configure(320,
                                    240,
                                    WindowRect{320, 240, 0, 0},
                                    std::vector<MenuItem>{
                                        MenuItem{"RESTART", 0, false},
                                        MenuItem{"EXIT", 0, false},
                                    });
            } else if (phase_ == TrialPhase::GameClear) {
                record_mode_ranking(
                    mode_ranking_for(ranking, mode_), current_stage_, score_, hud_.speed, true);
                result_out.save_ranking = true;
                result_out.save_key_items = true;
                log_localized(TextKey::LogGameClear, localization, TextColor::Yellow);
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Clear));
                if (active_music.has_value()) {
                    audio_out.push_back(AudioCommand::stop_music());
                    active_music.reset();
                }
                end_menu_.configure(320,
                                    240,
                                    WindowRect{320, 240, 0, 0},
                                    std::vector<MenuItem>{
                                        MenuItem{"RESTART", 0, false},
                                        MenuItem{"EXIT", 0, false},
                                    });
            } else if (phase_ == TrialPhase::PausedAbort) {
                paused_music_ = active_music;
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Cat2));
                if (active_music.has_value()) {
                    audio_out.push_back(AudioCommand::stop_music());
                    active_music.reset();
                }
                end_menu_.configure(320,
                                    240,
                                    WindowRect{320, 240, 0, 0},
                                    std::vector<MenuItem>{
                                        MenuItem{"CONTINUE", 0, false},
                                        MenuItem{"RESTART", 0, false},
                                        MenuItem{"EXIT", 0, false},
                                    });
            }
        }

        auto resume_from_pause = [&]() {
            phase_ = TrialPhase::Playing;
            stage_end_processed_ = false;
            end_menu_.close_from(end_menu_.current_window_rect(), 320, 240);
            if (game_data.bgm_enabled && paused_music_.has_value()) {
                audio_out.push_back(AudioCommand::play_music(*paused_music_, true));
                active_music = paused_music_;
            }
            paused_music_.reset();
        };

        auto do_restart = [&]() {
            init(menu_assets,
                 gameplay_assets,
                 styles,
                 patterns,
                 ranking,
                 key_items,
                 game_data,
                 localization,
                 debug_mode,
                 rng_.next_u32(),
                 active_music,
                 audio_out,
                 mode_);
            result_out.restarted = true;
        };

        const MenuUpdateResult menu_res = end_menu_.tick(keys, key_config, audio_out);
        if (phase_ == TrialPhase::PausedAbort) {
            if (menu_res.cancelled && end_menu_.is_open()) {
                resume_from_pause();
            } else if (menu_res.confirmed_index.has_value()) {
                if (*menu_res.confirmed_index == 0U) {
                    resume_from_pause();
                } else if (*menu_res.confirmed_index == 1U) {
                    result_out.save_key_items = true;
                    do_restart();
                } else {
                    result_out.save_key_items = true;
                    log_localized(TextKey::LogGameAbort, localization, TextColor::White);
                    result_out.request_exit = true;
                }
            }
        } else {
            if (menu_res.cancelled && end_menu_.is_open()) {
                result_out.request_exit = true;
            } else if (menu_res.confirmed_index.has_value()) {
                if (*menu_res.confirmed_index == 0U) {
                    do_restart();
                } else {
                    result_out.request_exit = true;
                }
            }
        }
    }
}

void TrialSession::jump_to_stage_for_test(std::int32_t stage,
                                          const GameplayAssets& gameplay_assets,
                                          const std::vector<StageStyle>& styles,
                                          const StagePatterns& patterns,
                                          const KeyItemSet& key_items,
                                          const Localization& localization,
                                          SinglePlayMode mode) {
    mode_ = mode;
    balls_.clear();
    load_stage(stage, gameplay_assets, styles, patterns, key_items, localization);
    hud_.update(current_stage_,
                score_,
                balls_.empty() ? initial_ball_speed_for_mode(mode_) : balls_[0].base_speed);
}

void TrialSession::spawn_falling_item_for_test(std::int32_t item_id,
                                               double x,
                                               double y,
                                               std::int32_t pattern,
                                               std::int32_t dir,
                                               std::int32_t hidden_flag_slot) {
    spawn_item_with_pattern(x, y, item_id, pattern, dir, hidden_flag_slot, nullptr);
}

void TrialSession::explode_at_for_test(std::int32_t col,
                                       std::int32_t row,
                                       const Localization& localization,
                                       std::vector<AudioCommand>& audio_out,
                                       const KeyItemSet& key_items) {
    explode_at(col, row, key_items, localization, audio_out);
}

}  // namespace smashset
