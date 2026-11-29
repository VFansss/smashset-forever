#include "game/vs/vs_session.hpp"

#include <algorithm>
#include <cstdio>

namespace smashset {

namespace {

[[nodiscard]] constexpr std::int32_t wall_height(std::int32_t id) noexcept {
    if (id == 5 || id == 6 || (id >= 9 && id <= 12)) {
        return 2;
    }
    return 1;
}

[[nodiscard]] std::int32_t pick_from_list(const std::vector<std::int32_t>& ids,
                                          std::int32_t roll,
                                          std::int32_t fallback = 0) noexcept {
    if (ids.empty()) {
        return fallback;
    }
    const auto idx = static_cast<std::size_t>(std::abs(roll)) % ids.size();
    return ids[idx];
}

void draw_hud_int(Framebuffer& fb,
                  const BitmapFont& font,
                  std::int32_t x,
                  std::int32_t y,
                  std::int32_t value) noexcept {
    if (!font.valid()) {
        return;
    }
    char buf[32]{};
    std::snprintf(buf, sizeof(buf), "%d", value);
    font.draw_text(fb, x, y, buf, false);
}

}  // namespace

void draw_vs_hud(Framebuffer& fb,
                 const BitmapFont& font_m1,
                 VsRule rule,
                 std::int32_t p1_wins,
                 std::int32_t p2_wins,
                 bool cpu) noexcept {
    if (!font_m1.valid()) {
        return;
    }
    // CVsStatusView::Draw (0x004079cd) draws at origin (400, 30).
    font_m1.draw_text(fb, 400, 30, "RULE ", false);
    font_m1.draw_text(fb, 500, 30, vs_rule_name(rule), false);
    font_m1.draw_text(fb, 415, 60, "1P WIN", false);
    draw_hud_int(fb, font_m1, 515, 60, p1_wins);
    const auto p2_label_x = cpu ? 430 - font_m1.glyph_width() : 430;
    font_m1.draw_text(fb, p2_label_x, 90, cpu ? "CPU WIN" : "2P WIN", false);
    draw_hud_int(fb, font_m1, 530, 90, p2_wins);
}

void VsSession::log_localized(TextKey key,
                              const Localization& localization,
                              TextColor color) {
    log_.push_line(std::string(localization.get(key)), color);
}

void VsSession::push_notice(TextKey key,
                            const Localization& localization,
                            TextColor color) {
    log_localized(key, localization, color);
}

void VsSession::add_paddle_life(PaddleState& p,
                                std::int32_t delta,
                                std::vector<AudioCommand>& audio_out) noexcept {
    if (delta <= 0) {
        if (p.life + delta < 1) {
            p.life = 0;
        } else {
            p.life += delta;
            if (p.life == 1) {
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Pinch));
            }
        }
    } else {
        p.life = std::min<std::int32_t>(9, p.life + delta);
    }
}

void VsSession::activate_gauge(PaddleState& p, GaugeKind kind) noexcept {
    const auto idx = static_cast<std::size_t>(kind);
    p.gauges[idx].remaining = p.gauges[idx].max_duration;
    if (std::find(p.active_gauge_order.begin(), p.active_gauge_order.end(), kind) ==
        p.active_gauge_order.end()) {
        p.active_gauge_order.push_back(kind);
    }
}

void VsSession::build_stage(const GameplayAssets& gameplay_assets,
                            const std::vector<StageStyle>& styles,
                            const StagePatterns& patterns) {
    const std::vector<StageStyle> fallback_styles = default_stage_styles();
    const std::vector<StageStyle>& active_styles =
        styles.empty() ? fallback_styles : styles;

    stage_style_index_ = rng_.next_int(static_cast<std::int32_t>(active_styles.size()));
    const StageStyle& style = active_styles[static_cast<std::size_t>(stage_style_index_)];

    floor_pattern_index_ = rng_.next_int(static_cast<std::int32_t>(kFloorPatternCount));
    const PatternGrid& floor_pat =
        patterns.floors[static_cast<std::size_t>(floor_pattern_index_)];

    for (std::int32_t col = 0; col < kFieldCols; ++col) {
        for (std::int32_t row = 0; row < kFieldRows; ++row) {
            FieldTile& tile =
                grid_[static_cast<std::size_t>(col)][static_cast<std::size_t>(row)];
            tile.col = col;
            tile.row = row;
            tile.stack.clear();
            tile.local_effects.clear();
            tile.floor = FloorTile{};
            tile.floor.prev_lit = -1;

            if (row >= 1 && row <= 9) {
                if (col == 20) {
                    tile.floor.is_life_tile = true;
                    tile.floor.life_player = 0;
                    Block slider;
                    slider.kind = BlockKind::Slider;
                    slider.slider_player = 0;
                    slider.height_units = 1;
                    slider.frame_count = 6;
                    slider.anim_delay = 5;
                    tile.stack.push_back(slider);
                } else if (col == 0) {
                    tile.floor.is_life_tile = true;
                    tile.floor.life_player = 1;
                    Block slider;
                    slider.kind = BlockKind::Slider;
                    slider.slider_player = 1;
                    slider.height_units = 1;
                    slider.frame_count = 6;
                    slider.anim_delay = 5;
                    tile.stack.push_back(slider);
                } else {
                    const std::int32_t slot = floor_pat[static_cast<std::size_t>(row - 1)]
                                                       [static_cast<std::size_t>(col - 1)];
                    tile.floor.variant_id = pick_from_list(style.fl_normal, slot, 0);
                }
            }
        }
    }

    const std::int32_t base_wall_id = pick_from_list(style.wall, 0, 0);
    const bool allow_ryman_wall = (style.name == "OFFICE" || style.name == "CITY" ||
                                   bgm_track_ == MusicTrack::Bgm2);
    for (std::int32_t col = 1; col < kFieldCols - 1; ++col) {
        {
            Block top_wall;
            top_wall.kind = BlockKind::Wall;
            top_wall.variant_id = base_wall_id + 1;
            top_wall.height_units = wall_height(top_wall.variant_id);
            grid_[static_cast<std::size_t>(col)][0U].stack.push_back(top_wall);
        }
        {
            Block bot_wall;
            bot_wall.kind = (allow_ryman_wall && rng_.next_int(3) == 0) ? BlockKind::WallRyman
                                                                       : BlockKind::Wall;
            bot_wall.variant_id = base_wall_id;
            bot_wall.height_units = wall_height(bot_wall.variant_id);
            grid_[static_cast<std::size_t>(col)][10U].stack.push_back(bot_wall);
        }
    }

    // Center block in SURVIVAL (Block_ItemBoxSurvival at (10, 5), z = 40).
    if (rule_ == VsRule::Survival) {
        spawn_item_box_for_test();
    }

    balls_.clear();
    bullets_.clear();
    items_.clear();
    lower_effects_.clear();
    upper_effects_.clear();

    p1_ = PaddleState{};
    p1_.x = kP1BarX;
    p1_.y = 66.0;
    p1_.serve_timer = 180;
    p1_.sight.visible = true;
    p1_.sight.anchor_x = kP1SightAnchorX;
    p1_.sight.angle = kSightP1CenterAngle;
    p1_.blind = BlindState{352.0, -100.0, 0.0, 0.0};

    p2_ = PaddleState{};
    p2_.x = kP2BarX;
    p2_.y = 66.0;
    p2_.serve_timer = 180;
    p2_.sight.visible = true;
    p2_.sight.anchor_x = kP2SightAnchorX;
    p2_.sight.angle = kSightP2CenterAngle;
    p2_.blind = BlindState{-100.0, -100.0, 0.0, 0.0};

    if (rule_ == VsRule::Speed) {
        p1_.speed = 2.0;
        p1_.segments = 8;
        p2_.speed = 2.0;
        p2_.segments = 8;
    } else if (rule_ == VsRule::Survival) {
        p1_.speed = 0.85;
        p1_.segments = 5;
        p2_.speed = 0.85;
        p2_.segments = 5;
    }

    if (rule_ != VsRule::Survival) {
        const double ball_w = gameplay_assets.ball.has_value()
                                  ? static_cast<double>(gameplay_assets.ball->width)
                                  : 18.0;
        const double radius = (ball_w * kInvSqrt5) * 0.5 + 1.0;

        double base_speed = 1.5;
        double smash_max = 5.0;
        double mass = 1.0;
        if (rule_ == VsRule::Speed) {
            base_speed = 2.2;
            smash_max = 8.0;
        } else if (rule_ == VsRule::Gun) {
            base_speed = 0.5;
            mass = 10.0;
        }

        Ball b1;
        b1.x = kP1BarX - radius - 1e-7;
        b1.y = p1_.y;
        b1.prev_x = b1.x;
        b1.prev_y = b1.y;
        b1.base_speed = base_speed;
        b1.smash_max_speed = smash_max;
        b1.radius = radius;
        b1.mass = mass;
        b1.base_mass = mass;
        b1.owner = 0;  // P1 ball (damages P2, safe for P1)
        balls_.push_back(b1);

        Ball b2;
        b2.x = kP2WallX + radius + 1e-7;
        b2.y = p2_.y;
        b2.prev_x = b2.x;
        b2.prev_y = b2.y;
        b2.base_speed = base_speed;
        b2.smash_max_speed = smash_max;
        b2.radius = radius;
        b2.mass = mass;
        b2.base_mass = mass;
        b2.owner = 1;  // P2 ball (damages P1, safe for P2)
        balls_.push_back(b2);
    }

    spawn_ready_go_effect(upper_effects_);
}

void VsSession::update_vs_bgm(const GameData& game_data,
                              std::optional<MusicTrack>& active_music,
                              std::vector<AudioCommand>& audio_out) const {
    if (!game_data.bgm_enabled) {
        if (active_music.has_value()) {
            audio_out.push_back(AudioCommand::stop_music());
            active_music.reset();
        }
        return;
    }

    if (active_music != bgm_track_) {
        if (active_music.has_value()) {
            audio_out.push_back(AudioCommand::stop_music());
        }
        audio_out.push_back(AudioCommand::play_music(bgm_track_, true));
        active_music = bgm_track_;
    }
}

void VsSession::init(VsRule rule,
                     const MenuAssets& menu_assets,
                     const GameplayAssets& gameplay_assets,
                     const std::vector<StageStyle>& styles,
                     const StagePatterns& patterns,
                     const GameData& game_data,
                     std::uint32_t rng_seed,
                     std::optional<MusicTrack>& active_music,
                     std::vector<AudioCommand>& audio_out,
                     std::optional<VsDifficulty> cpu_difficulty) {
    rule_ = rule;
    cpu_difficulty_ = cpu_difficulty;
    if (has_cpu()) {
        cpu_.reset(*cpu_difficulty_, rng_seed);
    }
    phase_ = VsPhase::Playing;
    rng_ = TrialRng(rng_seed == 0U ? 0x534D5348U : rng_seed);
    scene_ticks_ = 0;
    anim_tick_ = 0;
    total_ticks_ = 0;
    survival_tick_ = 0;
    survival_interval_ = 55;
    round_end_processed_ = false;
    paused_music_.reset();
    log_.clear();

    constexpr std::array<MusicTrack, 3> kVsTracks{{
        MusicTrack::Bgm1,
        MusicTrack::Bgm2,
        MusicTrack::Boss1,
    }};
    bgm_track_ = kVsTracks[static_cast<std::size_t>(rng_.next_int(3))];

    const auto bg_idx = static_cast<std::size_t>(
        rng_.next_int(static_cast<std::int32_t>(kBackgroundTileCount)));
    const auto dir = static_cast<std::uint8_t>(rng_.next_int(4));
    bg_.reset(menu_assets.resolve_bg_tile(bg_idx), dir);

    build_stage(gameplay_assets, styles, patterns);
    end_menu_.close_from(WindowRect{320, 240, 0, 0}, 320, 240);

    update_vs_bgm(game_data, active_music, audio_out);
}

void VsSession::tick(const KeyStateTracker& keys,
                     const KeyConfig& key_config,
                     const MenuAssets& menu_assets,
                     const GameplayAssets& gameplay_assets,
                     const std::vector<StageStyle>& styles,
                     const StagePatterns& patterns,
                     const GameData& game_data,
                     const Localization& localization,
                     std::int32_t& p1_wins,
                     std::int32_t& p2_wins,
                     std::optional<MusicTrack>& active_music,
                     std::vector<AudioCommand>& audio_out,
                     VsUpdateResult& result_out) {
    ++total_ticks_;
    ++anim_tick_;

    if (!game_data.is_simple_mode() && phase_ != VsPhase::PausedAbort) {
        bg_.tick();
    }
    log_.tick();

    if (phase_ == VsPhase::Playing) {
        if (keys.just_pressed(dik::kEscape)) {
            phase_ = VsPhase::PausedAbort;
        } else {
            ++scene_ticks_;
            if (scene_ticks_ > 279) {
                update_vs_bgm(game_data, active_music, audio_out);
            }

            if ((rule_ == VsRule::Normal || rule_ == VsRule::Panic) &&
                grid_[10U][5U].stack.empty() && rng_.next_int(200) == 0) {
                spawn_item_box_for_test();
            }

            tick_paddles(keys, key_config, game_data, localization, audio_out);
            tick_tiles_and_item_box(audio_out);
            tick_balls_and_bullets(localization, audio_out);
            tick_falling_items(localization, audio_out);

            const bool p1_dead = (p1_.life <= 0);
            const bool p2_dead = (p2_.life <= 0);
            if (p1_dead && p2_dead) {
                phase_ = VsPhase::Draw;
            } else if (p1_dead) {
                phase_ = VsPhase::P2Win;
            } else if (p2_dead) {
                phase_ = VsPhase::P1Win;
            }
        }
    }

    if (phase_ != VsPhase::PausedAbort) {
        tick_effects(lower_effects_, rng_, &audio_out);
        tick_effects(upper_effects_, rng_, &audio_out);
        for (auto& col : grid_) {
            for (FieldTile& t : col) {
                tick_effects(t.local_effects, rng_, &audio_out);
            }
        }
    }

    if (phase_ != VsPhase::Playing) {
        if (!round_end_processed_) {
            round_end_processed_ = true;
            if (phase_ == VsPhase::PausedAbort) {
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
            } else {
                if (active_music.has_value()) {
                    audio_out.push_back(AudioCommand::stop_music());
                    active_music.reset();
                }
                audio_out.push_back(AudioCommand::play_sfx(SfxId::Clear));
                if (phase_ == VsPhase::P1Win) {
                    ++p1_wins;
                    log_localized(TextKey::LogVsP1Win, localization, TextColor::Cyan);
                } else if (phase_ == VsPhase::P2Win) {
                    ++p2_wins;
                    log_localized(has_cpu() ? TextKey::LogVsCpuWin : TextKey::LogVsP2Win,
                                  localization, TextColor::Magenta);
                } else {
                    ++p1_wins;
                    ++p2_wins;
                    log_localized(TextKey::LogVsDraw, localization, TextColor::Yellow);
                }
                end_menu_.configure(320,
                                    240,
                                    WindowRect{320, 240, 0, 0},
                                    std::vector<MenuItem>{
                                        MenuItem{"CONTINUE", 0, false},
                                        MenuItem{"EXIT", 0, false},
                                    });
            }
        }

        auto resume_from_pause = [&]() {
            phase_ = VsPhase::Playing;
            round_end_processed_ = false;
            end_menu_.close_from(end_menu_.current_window_rect(), 320, 240);
            if (game_data.bgm_enabled && paused_music_.has_value()) {
                audio_out.push_back(AudioCommand::play_music(*paused_music_, true));
                active_music = paused_music_;
            }
            paused_music_.reset();
        };

        auto do_restart = [&]() {
            init(rule_,
                 menu_assets,
                 gameplay_assets,
                 styles,
                 patterns,
                 game_data,
                 rng_.next_u32(),
                 active_music,
                 audio_out,
                 cpu_difficulty_);
            result_out.restarted = true;
        };

        const MenuUpdateResult menu_res = end_menu_.tick(keys, key_config, audio_out);
        if (phase_ == VsPhase::PausedAbort) {
            if (menu_res.cancelled && end_menu_.is_open()) {
                resume_from_pause();
            } else if (menu_res.confirmed_index.has_value()) {
                if (*menu_res.confirmed_index == 0U) {
                    resume_from_pause();
                } else if (*menu_res.confirmed_index == 1U) {
                    do_restart();
                } else {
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

void VsSession::spawn_falling_item_for_test(std::int32_t item_id,
                                            double x,
                                            double y,
                                            std::int32_t pattern,
                                            std::int32_t dir) {
    spawn_item_with_pattern(x, y, item_id, pattern, dir, nullptr);
}

void VsSession::spawn_item_box_for_test() {
    if (!grid_[10U][5U].stack.empty()) {
        return;
    }
    Block box;
    box.kind = BlockKind::ItemBox;
    box.height_units = 2;
    box.no_stack_above = true;
    box.z = 40.0;
    grid_[10U][5U].stack.push_back(box);
}

}  // namespace smashset
