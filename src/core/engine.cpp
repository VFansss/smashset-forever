#include "core/engine.hpp"

#include <array>
#include <cstdio>
#include <limits>
#include <string>
#include <utility>

#include "core/bmp_loader.hpp"
#include "core/palette_config.hpp"
#include "game/trial/stage_generator.hpp"

namespace smashset {

namespace {

[[nodiscard]] std::optional<BmpImage> load_optional_bmp(const IAssetSource& source,
                                                        std::string_view rel_path) {
    const auto bytes = source.read_bytes(rel_path);
    if (!bytes.ok()) {
        return std::nullopt;
    }
    auto img = load_bmp_from_bytes(bytes.value());
    if (!img.ok()) {
        return std::nullopt;
    }
    return std::move(img.value());
}

void load_optional_font(const IAssetSource& source, std::string_view rel_path, BitmapFont& out) {
    auto img = load_optional_bmp(source, rel_path);
    if (img.has_value()) {
        out.load(std::move(*img));
    } else {
        out.reset();
    }
}

[[nodiscard]] std::int32_t resolve_key_item_floor_style_tile(const IAssetSource& source) {
    constexpr std::int32_t kDefaultKeyItemFloorTileIndex = 4;  // Style 1 (DICE) #FL_NORMAL: 4.
    const auto bytes = source.read_bytes("Data/BMP/Palette");
    if (!bytes.ok() || bytes.value().empty()) {
        return kDefaultKeyItemFloorTileIndex;
    }
    const std::string_view raw(reinterpret_cast<const char*>(bytes.value().data()),
                               bytes.value().size());
    const auto styles = parse_palette_config(raw);
    if (!styles.ok() || styles.value().size() < 2U || styles.value()[1U].fl_normal.empty()) {
        return kDefaultKeyItemFloorTileIndex;
    }
    return styles.value()[1U].fl_normal.front();
}

[[nodiscard]] MenuAssets load_menu_assets(const IAssetSource& source) {
    MenuAssets assets;
    assets.title_logo = load_optional_bmp(source, "Data/BMP/Title.bmp");
    assets.panel1 = load_optional_bmp(source, "Data/BMP/Panel1.bmp");
    assets.panel2 = load_optional_bmp(source, "Data/BMP/Panel2.bmp");
    assets.panel3 = load_optional_bmp(source, "Data/BMP/Panel3.bmp");
    assets.window_bg = load_optional_bmp(source, "Data/BMP/WindowBG.bmp");
    assets.window_h = load_optional_bmp(source, "Data/BMP/WindowH.bmp");
    assets.window_v = load_optional_bmp(source, "Data/BMP/WindowV.bmp");
    assets.win_corner = load_optional_bmp(source, "Data/BMP/WinCorner.bmp");
    assets.bg_default = load_optional_bmp(source, "Data/BMP/BG/BG_Default.bmp");

    for (std::size_t i = 0; i < assets.bg_tiles.size(); ++i) {
        char rel[32]{};
        std::snprintf(rel, sizeof(rel), "Data/BMP/BG/BG%03zu.bmp", i);
        assets.bg_tiles[i] = load_optional_bmp(source, rel);
    }

    for (std::size_t i = 0; i < assets.menu_fonts.size(); ++i) {
        char rel[32]{};
        std::snprintf(rel, sizeof(rel), "Data/BMP/Font%zu.bmp", i + 1U);
        load_optional_font(source, rel, assets.menu_fonts[i]);
    }
    load_optional_font(source, "Data/BMP/FontMini.bmp", assets.mini_font);
    load_optional_font(source, "Data/BMP/FontM1.bmp", assets.font_m1);

    // KeyItemScene assets.
    assets.floor_default = load_optional_bmp(source, "Data/BMP/Block/Floor_Default.bmp");
    assets.floor_normal00 = load_optional_bmp(source, "Data/BMP/Block/Floor_Normal00.bmp");
    const std::int32_t floor_tile_id = resolve_key_item_floor_style_tile(source);
    char floor_rel[64]{};
    std::snprintf(floor_rel, sizeof(floor_rel), "Data/BMP/Block/Floor_Normal%02d.bmp", floor_tile_id);
    assets.floor_keyitem_tile = load_optional_bmp(source, floor_rel);
    if (!assets.floor_keyitem_tile.has_value()) {
        assets.floor_keyitem_tile = load_optional_bmp(source, "Data/BMP/Block/Floor_Normal04.bmp");
    }

    assets.key_item_null_slot = load_optional_bmp(source, "Data/BMP/Item/Null_Item.bmp");
    assets.key_item_cursor = load_optional_bmp(source, "Data/BMP/KeyItemCursor.bmp");

    for (std::size_t i = 0; i < kKeyItemCount; ++i) {
        const std::string stem(kKeyItemCatalog[i].asset_stem);
        assets.key_item_icons[i] =
            load_optional_bmp(source, "Data/BMP/Item/KeyItem_" + stem + ".bmp");
        assets.key_item_equipped_icons[i] =
            load_optional_bmp(source, "Data/BMP/Item/NullItem_" + stem + ".bmp");
    }

    return assets;
}

[[nodiscard]] std::filesystem::path resolve_save_write_path(const AssetLocator& locator,
                                                            std::string_view filename) {
    const std::string rel = "Save/" + std::string(filename);
    if (const auto existing = locator.resolve(rel); existing.has_value()) {
        return *existing;
    }
    if (const auto save_dir = locator.resolve("Save"); save_dir.has_value()) {
        return *save_dir / filename;
    }
    return locator.data_root() / "Save" / filename;
}

/// Write path for SmashSet Forever's own settings file. A legacy differently-cased file (e.g. the old
/// "forever.dat") is renamed to the canonical "Forever.dat" first, so only one copy ever exists.
[[nodiscard]] std::filesystem::path forever_config_write_path(const AssetLocator& locator) {
    constexpr std::string_view kCanonical = "Forever.dat";
    const std::filesystem::path path =
        resolve_save_write_path(locator, kCanonical).parent_path() / std::string(kCanonical);
    // Case-insensitive filesystems report the requested spelling, so look at the real on-disk name.
    const auto lower = [](std::string text) {
        for (char& ch : text) {
            if (ch >= 'A' && ch <= 'Z') {
                ch = static_cast<char>(ch - 'A' + 'a');
            }
        }
        return text;
    };
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(path.parent_path(), ec)) {
        const std::string name = entry.path().filename().string();
        if (name != kCanonical && lower(name) == lower(std::string(kCanonical))) {
            std::filesystem::rename(entry.path(), path, ec);
            break;
        }
    }
    return path;
}

}  // namespace

Engine::Engine() : framebuffer_(kDefaultScreenWidth, kDefaultScreenHeight) {}

void Engine::reset_runtime_state() {
    save_recovery_blocked_ = false;
    tick_count_ = 0;
    assets_loaded_ = false;
    prev_pads_ = {};
    pad_hotbar_slot_ = 0;
    pad_hotbar_cursor_visible_ = false;
    prev_mouse_left_ = false;
    prev_mouse_right_ = false;
    shutdown_flushed_ = false;
    asset_source_.reset();
    save_locator_.reset();
    assets_ = MenuAssets{};
    gameplay_assets_ = GameplayAssets{};
    stage_styles_ = default_stage_styles();
    stage_patterns_ = default_stage_patterns();
    game_data_ = default_game_data();
    ranking_ = default_ranking_data();
    key_config_ = default_key_config();
    key_item_set_ = default_key_item_set();
    forever_config_ = default_forever_config();
    localization_.reset();
    key_tracker_.reset();
    pending_audio_.clear();
}

void Engine::init_from_configured_sources(std::uint32_t rng_seed,
                                          Localization::ShiftJisDecoder sjis_decoder) {
    if (asset_source_ != nullptr) {
        assets_ = load_menu_assets(*asset_source_);
        assets_loaded_ = assets_.has_core_menu_assets();

        if (const auto palette_bytes = asset_source_->read_bytes("Data/BMP/Palette");
            palette_bytes.ok() && !palette_bytes.value().empty()) {
            const std::string_view raw(reinterpret_cast<const char*>(palette_bytes.value().data()),
                                       palette_bytes.value().size());
            if (auto res = parse_palette_config(raw); res.ok() && !res.value().empty()) {
                stage_styles_ = res.value();
            }
        }

        if (const auto exe_bytes = asset_source_->read_bytes("SmashSet.exe");
            exe_bytes.ok() && !exe_bytes.value().empty()) {
            localization_.load_original_japanese_from_bytes(exe_bytes.value(), sjis_decoder);
            stage_patterns_ = load_stage_patterns_from_bytes(exe_bytes.value());
        }

        (void)localization_.load_external_languages_from_source(*asset_source_);
    }

    if (save_locator_.has_value()) {
        save_recovery_blocked_ = !SaveTransferManager::recover(save_locator_->data_root());
        if (const auto lang_dir = save_locator_->resolve("Lang"); lang_dir.has_value()) {
            (void)localization_.load_external_languages_from_directory(*lang_dir);
        }
        if (const auto path = save_locator_->resolve("Save/Forever.dat"); path.has_value()) {
            if (auto res = load_forever_config_from_file(*path); res.ok()) {
                forever_config_ = res.value();
                (void)localization_.set_language_by_code(forever_config_.effective_language_code());
            }
        }
        if (const auto path = save_locator_->resolve("Save/GameData.sav"); path.has_value()) {
            if (auto res = load_game_data_from_file(*path); res.ok()) {
                game_data_ = res.value();
            }
        }
        if (const auto path = save_locator_->resolve("Save/Ranking.sav"); path.has_value()) {
            if (auto res = load_ranking_data_from_file(*path); res.ok()) {
                ranking_ = res.value();
            }
        }
        if (const auto path = save_locator_->resolve("Save/KeyConf.sav"); path.has_value()) {
            if (auto res = load_key_config_from_file(*path); res.ok()) {
                key_config_ = res.value();
            }
        }
        if (const auto path = save_locator_->resolve("Save/KeyItemSet.sav"); path.has_value()) {
            if (auto res = load_key_item_set_from_file(*path); res.ok()) {
                key_item_set_ = res.value();
            }
        }
    }

    session_.init(assets_, game_data_, localization_, rng_seed, pending_audio_);
}

void Engine::init(std::optional<std::filesystem::path> data_root,
                  std::uint32_t rng_seed,
                  Localization::ShiftJisDecoder sjis_decoder) {
    reset_runtime_state();

    if (data_root.has_value()) {
        if (is_zip_archive_path(*data_root)) {
            if (auto zip = ZipArchive::open_file(*data_root); zip.ok()) {
                asset_source_ =
                    std::make_unique<ZipAssetSource>(std::move(zip.value()), data_root->string());
            }
        } else {
            asset_source_ = std::make_unique<DirectoryAssetSource>(*data_root);
            save_locator_.emplace(*data_root);
        }
    }

    init_from_configured_sources(rng_seed, std::move(sjis_decoder));
}

void Engine::init_with_source(std::unique_ptr<IAssetSource> asset_source,
                              std::optional<std::filesystem::path> writable_save_root,
                              std::uint32_t rng_seed,
                              Localization::ShiftJisDecoder sjis_decoder) {
    reset_runtime_state();
    asset_source_ = std::move(asset_source);
    if (writable_save_root.has_value()) {
        save_locator_.emplace(std::move(*writable_save_root));
    }
    init_from_configured_sources(rng_seed, std::move(sjis_decoder));
}

void Engine::init_synthetic(MenuAssets assets,
                            GameData game_data,
                            RankingData ranking,
                            KeyConfig key_config,
                            std::uint32_t rng_seed,
                            Localization localization,
                            KeyItemSet key_item_set,
                            std::optional<std::filesystem::path> writable_save_root) {
    reset_runtime_state();
    if (writable_save_root.has_value()) {
        save_locator_.emplace(std::move(*writable_save_root));
    }
    assets_ = std::move(assets);
    gameplay_assets_ = GameplayAssets{};
    stage_styles_ = default_stage_styles();
    stage_patterns_ = default_stage_patterns();
    assets_loaded_ = assets_.has_core_menu_assets();
    game_data_ = game_data;
    ranking_ = ranking;
    key_config_ = key_config;
    key_item_set_ = key_item_set;
    forever_config_ = default_forever_config();
    localization_ = std::move(localization);
    forever_config_.set_language_from_code(localization_.language_code());
    key_tracker_.reset();
    pending_audio_.clear();
    session_.init(assets_, game_data_, localization_, rng_seed, pending_audio_);
}

void Engine::enable_debug_mode(bool play_sfx) {
    session_.activate_debug_mode(key_item_set_, localization_, pending_audio_, play_sfx);
}

void Engine::enable_infinite_items_mode(bool play_sfx) {
    session_.activate_infinite_items_mode(
        key_item_set_, localization_, pending_audio_, play_sfx);
}

Result<bool> Engine::restore_memory_card(const SaveTransferManager::Payload& payload) {
    if (!save_locator_ || session_.debug_mode() || session_.current_scene() != SceneId::Title) {
        return Result<bool>::failure("Saving is unavailable in this session");
    }
    const auto snapshot = SaveTransferManager::parse(payload);
    if (!snapshot) {
        return Result<bool>::failure(snapshot.error());
    }
    const auto written = SaveTransferManager::restore(save_locator_->data_root(), payload);
    save_recovery_blocked_ = !written;
    if (written) {
        game_data_ = snapshot.value().game;
        ranking_ = snapshot.value().ranking;
        key_item_set_ = snapshot.value().items;
        session_.refresh_description(ranking_, key_item_set_, localization_);
        session_.refresh_title_music(game_data_, pending_audio_);
    }
    return written;
}

Result<bool> Engine::reset_savegame() {
    return restore_memory_card(SaveTransferManager::default_payload());
}

void Engine::draw_savedata_panel(std::span<const std::string> lines) {
    constexpr Rect panel{76, 66, 488, 348};
    framebuffer_.fill_rect(panel, Color32{40, 91, 155});
    framebuffer_.fill_rect(Rect{80, 70, 480, 340}, Color32{18, 25, 47});
    if (!text_renderer_) {
        return;
    }
    int y = 87;
    for (const auto& line : lines) {
        text_renderer_->draw_outlined_text(framebuffer_, 98, y, line,
                                          Color32{255, 255, 255}, panel);
        y += 21;
    }
}

void Engine::flush_save_requests(const SessionSaveRequests& requests) {
    if (!save_locator_.has_value() || session_.debug_mode() || save_recovery_blocked_) {
        return;
    }

    if (requests.save_game_data) {
        (void)save_game_data_to_file(resolve_save_write_path(*save_locator_, "GameData.sav"),
                                     game_data_);
    }
    if (requests.save_key_items) {
        (void)save_key_item_set_to_file(resolve_save_write_path(*save_locator_, "KeyItemSet.sav"),
                                        key_item_set_);
    }
    if (requests.save_forever_config) {
        forever_config_.set_language_from_code(localization_.language_code());
        (void)save_forever_config_to_file(forever_config_write_path(*save_locator_),
                                          forever_config_);
    }
    if (requests.save_ranking) {
        (void)save_ranking_data_to_file(resolve_save_write_path(*save_locator_, "Ranking.sav"),
                                        ranking_);
    }
    if (requests.save_key_config) {
        (void)save_key_config_to_file(resolve_save_write_path(*save_locator_, "KeyConf.sav"),
                                        key_config_);
    }
}

void Engine::flush_persistent_saves() {
    if (!save_locator_.has_value() || session_.debug_mode() || save_recovery_blocked_) {
        return;
    }
    (void)save_game_data_to_file(resolve_save_write_path(*save_locator_, "GameData.sav"),
                                 game_data_);
    (void)save_ranking_data_to_file(resolve_save_write_path(*save_locator_, "Ranking.sav"),
                                    ranking_);
    (void)save_key_config_to_file(resolve_save_write_path(*save_locator_, "KeyConf.sav"),
                                  key_config_);
    (void)save_key_item_set_to_file(resolve_save_write_path(*save_locator_, "KeyItemSet.sav"),
                                    key_item_set_);
    forever_config_.set_language_from_code(localization_.language_code());
    (void)save_forever_config_to_file(forever_config_write_path(*save_locator_),
                                      forever_config_);
}

void Engine::shutdown() {
    if (shutdown_flushed_ || !save_locator_.has_value() || session_.debug_mode() ||
        save_recovery_blocked_) {
        return;
    }
    shutdown_flushed_ = true;
    (void)save_game_data_to_file(resolve_save_write_path(*save_locator_, "GameData.sav"),
                                 game_data_);
    (void)save_ranking_data_to_file(resolve_save_write_path(*save_locator_, "Ranking.sav"),
                                    ranking_);
    (void)save_key_config_to_file(resolve_save_write_path(*save_locator_, "KeyConf.sav"),
                                  key_config_);
}

void Engine::apply_gamepad_inputs(const InputState& input,
                                  std::array<bool, kKeyboardKeyCount>& raw_keys) {
    const PlayerPadInput& p1 = input.pads[0];
    const PlayerPadInput& p2 = input.pads[1];
    const PlayerPadInput& prev1 = prev_pads_[0];
    const PlayerPadInput& prev2 = prev_pads_[1];

    const auto rising = [](bool cur, bool prev) noexcept { return cur && !prev; };

    // The yellow hotbar cursor only helps pads that cycle slots with LB/RB; chord pads pick slots directly.
    if ((p1.connected && !p1.chord_items) || (p2.connected && !p2.chord_items) ||
        rising(p1.hotbar_prev, prev1.hotbar_prev) || rising(p1.hotbar_next, prev1.hotbar_next) ||
        rising(p1.hotbar_use, prev1.hotbar_use)) {
        pad_hotbar_cursor_visible_ = true;
    }

    if (p1.cancel || p2.cancel) {
        raw_keys[dik::kEscape] = true;
    }

    if (session_.is_capturing_key_conf()) {
        prev_pads_ = input.pads;
        return;
    }

    const auto item_chord_held = [](const PlayerPadInput& pad) noexcept {
        return pad.item_group_low || pad.item_group_high;
    };
    const auto apply_axes_and_action = [&](const PlayerPadInput& pad, const PlayerKeyBindings& dst) {
        // While an item group is held the directions pick a Key Item slot instead of moving.
        if (!item_chord_held(pad)) {
            if (pad.up) {
                raw_keys[dst.up] = true;
            }
            if (pad.down) {
                raw_keys[dst.down] = true;
            }
            if (pad.left) {
                raw_keys[dst.left] = true;
            }
            if (pad.right) {
                raw_keys[dst.right] = true;
            }
        }
        if (pad.action) {
            raw_keys[dst.action[0]] = true;
        }
    };
    apply_axes_and_action(p1, key_config_.p1);
    apply_axes_and_action(p2, key_config_.p2);

    // Item chords press the slot's number key once (Down/Right/Up/Left, counterclockwise from the bottom,
    // = 1-4 with X and 5-8 with Y), which uses the item in TRIAL and assigns the selected item in KEY-ITEM,
    // exactly like keys 1-8.
    const auto apply_item_chord = [&](const PlayerPadInput& pad, const PlayerPadInput& prev) {
        if (pad.item_group_low == pad.item_group_high) {
            return;  // none held, or both (ambiguous)
        }
        const std::size_t base = pad.item_group_low ? 0U : 4U;
        const std::array<bool, 4> pressed{rising(pad.down, prev.down),
                                          rising(pad.right, prev.right),
                                          rising(pad.up, prev.up),
                                          rising(pad.left, prev.left)};
        for (std::size_t dir = 0; dir < pressed.size(); ++dir) {
            if (pressed[dir]) {
                raw_keys[static_cast<std::uint8_t>(dik::k1 + base + dir)] = true;
                return;
            }
        }
    };
    apply_item_chord(p1, prev1);
    apply_item_chord(p2, prev2);

    if (rising(p1.lang_toggle, prev1.lang_toggle) || rising(p2.lang_toggle, prev2.lang_toggle)) {
        raw_keys[dik::kF2] = true;
    }

    const SceneId scene = session_.current_scene();
    if (rising(p1.pause, prev1.pause) || rising(p2.pause, prev2.pause)) {
        const bool in_trial_active =
            (scene == SceneId::Trial) &&
            (session_.trial_session().phase() == TrialPhase::Playing ||
             session_.trial_session().phase() == TrialPhase::PausedAbort);
        const bool in_vs_active =
            (scene == SceneId::VsGame) &&
            (session_.vs_session().phase() == VsPhase::Playing ||
             session_.vs_session().phase() == VsPhase::PausedAbort);
        if (in_trial_active || in_vs_active || scene == SceneId::KeyItem) {
            raw_keys[dik::kEscape] = true;
        } else {
            raw_keys[dik::kReturn] = true;
        }
    }

    if (scene == SceneId::Trial && session_.trial_session().phase() == TrialPhase::Playing) {
        const bool prev_slot = rising(p1.hotbar_prev, prev1.hotbar_prev);
        const bool next_slot = rising(p1.hotbar_next, prev1.hotbar_next);
        if (prev_slot && !next_slot) {
            pad_hotbar_slot_ = (pad_hotbar_slot_ + kKeyItemSlotCount - 1U) % kKeyItemSlotCount;
            pending_audio_.push_back(AudioCommand::play_sfx(SfxId::Pi));
        } else if (next_slot && !prev_slot) {
            pad_hotbar_slot_ = (pad_hotbar_slot_ + 1U) % kKeyItemSlotCount;
            pending_audio_.push_back(AudioCommand::play_sfx(SfxId::Pi));
        }
        if (rising(p1.hotbar_use, prev1.hotbar_use)) {
            raw_keys[static_cast<std::uint8_t>(dik::k1 + pad_hotbar_slot_)] = true;
        }
    } else if (scene == SceneId::KeyItem && !p1.chord_items) {
        const bool prev_slot =
            rising(p1.hotbar_prev, prev1.hotbar_prev) || rising(p1.left, prev1.left);
        const bool next_slot =
            rising(p1.hotbar_next, prev1.hotbar_next) || rising(p1.right, prev1.right);
        if (prev_slot && !next_slot) {
            pad_hotbar_slot_ = (pad_hotbar_slot_ + kKeyItemSlotCount - 1U) % kKeyItemSlotCount;
            pending_audio_.push_back(AudioCommand::play_sfx(SfxId::Select));
        } else if (next_slot && !prev_slot) {
            pad_hotbar_slot_ = (pad_hotbar_slot_ + 1U) % kKeyItemSlotCount;
            pending_audio_.push_back(AudioCommand::play_sfx(SfxId::Select));
        }
        if (rising(p1.hotbar_use, prev1.hotbar_use) || rising(p1.action, prev1.action)) {
            raw_keys[static_cast<std::uint8_t>(dik::k1 + pad_hotbar_slot_)] = true;
        }
    }

    prev_pads_ = input.pads;
}

void Engine::tick(const InputState& input) {
    ++tick_count_;
    if (game_data_.play_time_frames < std::numeric_limits<std::int32_t>::max()) {
        ++game_data_.play_time_frames;
    }

    std::array<bool, kKeyboardKeyCount> raw_keys = input.keys;
    if (input.up) {
        raw_keys[key_config_.p1.up] = true;
    }
    if (input.down) {
        raw_keys[key_config_.p1.down] = true;
    }
    if (input.left) {
        raw_keys[key_config_.p1.left] = true;
    }
    if (input.right) {
        raw_keys[key_config_.p1.right] = true;
    }
    if (input.smash) {
        raw_keys[key_config_.p1.action[0]] = true;
    }
    if (input.confirm) {
        raw_keys[dik::kReturn] = true;
    }
    if (input.cancel) {
        raw_keys[dik::kEscape] = true;
    }

    apply_gamepad_inputs(input, raw_keys);

    const bool mouse_left_clicked = input.mouse_left && !prev_mouse_left_;
    const bool mouse_right_clicked = input.mouse_right && !prev_mouse_right_;
    prev_mouse_left_ = input.mouse_left;
    prev_mouse_right_ = input.mouse_right;

    key_tracker_.update(raw_keys);

    SessionSaveRequests save_requests;
    session_.tick(key_tracker_,
                  key_config_,
                  assets_,
                  gameplay_assets_,
                  stage_styles_,
                  stage_patterns_,
                  game_data_,
                  forever_config_,
                  ranking_,
                  key_item_set_,
                  localization_,
                  pending_audio_,
                  save_requests,
                  OverlayTickInput{mouse_left_clicked, mouse_right_clicked, input.measured_fps});
    if ((session_.current_scene() == SceneId::Trial ||
         session_.current_scene() == SceneId::VsGame) &&
        asset_source_ != nullptr && !gameplay_assets_.loaded) {
        gameplay_assets_ = load_gameplay_assets(*asset_source_);
    }
    flush_save_requests(save_requests);
}

const BmpImage* Engine::key_item_slot_icon(std::size_t slot) const noexcept {
    if (slot >= kKeyItemSlotCount) {
        return nullptr;
    }
    const std::int32_t item = key_item_set_.equipped_slots[slot];
    if (item < 0 || static_cast<std::size_t>(item) >= kKeyItemCount) {
        return nullptr;
    }
    const auto index = static_cast<std::size_t>(item);
    if (session_.current_scene() == SceneId::Trial &&
        session_.trial_session().remaining_charges()[index] <= 0 &&
        assets_.key_item_equipped_icons[index].has_value()) {
        return &*assets_.key_item_equipped_icons[index];
    }
    return assets_.key_item_icons[index].has_value() ? &*assets_.key_item_icons[index] : nullptr;
}

void Engine::render() {
    if (assets_loaded_) {
        const std::optional<std::size_t> highlighted_slot =
            pad_hotbar_cursor_visible_ ? std::optional<std::size_t>(pad_hotbar_slot_) : std::nullopt;
        session_.render(framebuffer_,
                        assets_,
                        gameplay_assets_,
                        game_data_,
                        forever_config_,
                        key_item_set_,
                        localization_,
                        text_renderer_,
                        highlighted_slot);
        return;
    }
    render_diagnostic_fallback();
}

void Engine::render_diagnostic_fallback() noexcept {
    // Deterministic diagnostic pattern when original assets are absent.
    framebuffer_.clear(Color32{16, 20, 32, 255});

    constexpr std::array<Color32, 8> kBars{{
        Color32{220, 220, 220, 255},
        Color32{220, 220, 40, 255},
        Color32{40, 220, 220, 255},
        Color32{40, 200, 60, 255},
        Color32{210, 50, 210, 255},
        Color32{210, 40, 40, 255},
        Color32{40, 60, 220, 255},
        Color32{24, 24, 28, 255},
    }};

    const std::int32_t bar_w = framebuffer_.width() / static_cast<std::int32_t>(kBars.size());
    for (std::size_t i = 0; i < kBars.size(); ++i) {
        framebuffer_.fill_rect(
            Rect{static_cast<std::int32_t>(i) * bar_w, 0, bar_w, 48}, kBars[i]);
    }

    const std::int32_t cell = 16;
    const std::int32_t shift = static_cast<std::int32_t>((tick_count_ / 4ULL) % 32ULL);
    for (std::int32_t y = 64; y < framebuffer_.height(); y += cell) {
        for (std::int32_t x = 0; x < framebuffer_.width(); x += cell) {
            const bool odd = (((x + shift) / cell + y / cell) % 2) != 0;
            const Color32 color = odd ? Color32{28, 36, 56, 255} : Color32{40, 52, 80, 255};
            framebuffer_.fill_rect(Rect{x, y, cell, cell}, color);
        }
    }

    if (text_renderer_ != nullptr && !missing_assets_message_.empty()) {
        // Player-facing help panel over the diagnostic pattern: where to put the original game data.
        framebuffer_.fill_rect(Rect{24, 128, framebuffer_.width() - 48, 240}, Color32{230, 234, 242, 255});
        framebuffer_.fill_rect(Rect{26, 130, framebuffer_.width() - 52, 236}, Color32{12, 16, 24, 255});
        std::int32_t y = 148;
        for (std::size_t i = 0; i < missing_assets_message_.size(); ++i) {
            const Color32 color = (i == 0U) ? Color32{255, 220, 80, 255} : Color32{230, 234, 242, 255};
            text_renderer_->draw_outlined_text(framebuffer_, 44, y, missing_assets_message_[i], color);
            y += (i == 0U) ? 32 : 22;
        }
    }
}

std::vector<AudioCommand> Engine::take_audio_commands() {
    std::vector<AudioCommand> out = std::move(pending_audio_);
    pending_audio_.clear();
    return out;
}

std::optional<std::filesystem::path> Engine::resolve_asset(std::string_view relative_path) const {
    if (asset_source_ == nullptr) {
        return std::nullopt;
    }
    return asset_source_->resolve_filesystem_path(relative_path);
}

Result<std::vector<std::uint8_t>> Engine::read_asset_bytes(std::string_view relative_path) const {
    if (asset_source_ == nullptr) {
        return Result<std::vector<std::uint8_t>>::failure("No asset source initialized.");
    }
    return asset_source_->read_bytes(relative_path);
}

std::string Engine::asset_source_description() const {
    if (asset_source_ == nullptr) {
        return {};
    }
    return asset_source_->describe();
}

}  // namespace smashset
