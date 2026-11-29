#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <set>
#include <string>
#include <system_error>
#include <vector>

#include "core/bmp_loader.hpp"
#include "core/engine.hpp"
#include "core/forever_config.hpp"
#include "core/game_data.hpp"
#include "core/input.hpp"
#include "core/key_config.hpp"
#include "core/ranking.hpp"
#include "core/text_renderer.hpp"
#include "test_harness.hpp"
#include "translations/localization.hpp"
#include "translations/text_keys.hpp"

namespace {

struct TempDirGuard {
    std::filesystem::path path;

    explicit TempDirGuard(std::filesystem::path p) : path(std::move(p)) {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
        std::filesystem::create_directories(path, ec);
    }

    ~TempDirGuard() {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

[[nodiscard]] smashset::BmpImage make_solid_bmp(std::int32_t w,
                                                std::int32_t h,
                                                smashset::Color32 color) {
    smashset::BmpImage img;
    img.width = w;
    img.height = h;
    img.bpp = 8;
    img.palette.resize(256, color);
    img.pixels.assign(static_cast<std::size_t>(w * h), color);
    return img;
}

[[nodiscard]] smashset::BmpImage make_font_sheet(std::int32_t gw,
                                                 std::int32_t gh,
                                                 smashset::Color32 fg_color) {
    smashset::BmpImage img;
    img.width = gw * 8;
    img.height = gh * 12;
    img.bpp = 4;
    img.palette.resize(16, smashset::Color32{0, 0, 0, 255});
    img.pixels.assign(static_cast<std::size_t>(img.width * img.height),
                      smashset::Color32{0, 0, 0, 255});
    for (std::uint32_t ch = 0x21U; ch < 0x80U; ++ch) {
        const auto idx = static_cast<std::int32_t>(ch - 0x20U);
        const std::int32_t ox = (idx % 8) * gw;
        const std::int32_t oy = (idx / 8) * gh;
        for (std::int32_t py = 2; py < gh - 2; ++py) {
            for (std::int32_t px = 2; px < gw - 2; ++px) {
                img.pixels[static_cast<std::size_t>((oy + py) * img.width + (ox + px))] = fg_color;
            }
        }
    }
    return img;
}

[[nodiscard]] smashset::MenuAssets make_menu_assets() {
    smashset::MenuAssets assets;
    assets.title_logo = make_solid_bmp(400, 80, smashset::Color32{220, 240, 255, 255});
    assets.panel1 = make_solid_bmp(472, 170, smashset::Color32{20, 20, 40, 255});
    assets.panel2 = make_solid_bmp(304, 140, smashset::Color32{30, 30, 60, 255});
    assets.panel3 = make_solid_bmp(472, 170, smashset::Color32{15, 25, 35, 255});
    assets.window_bg = make_solid_bmp(640, 32, smashset::Color32{0, 166, 219, 255});
    assets.window_h = make_solid_bmp(640, 6, smashset::Color32{254, 254, 254, 255});
    assets.window_v = make_solid_bmp(6, 480, smashset::Color32{254, 254, 254, 255});
    assets.win_corner = make_solid_bmp(12, 12, smashset::Color32{254, 254, 254, 255});
    assets.bg_default = make_solid_bmp(16, 16, smashset::Color32{12, 24, 48, 255});
    assets.bg_tiles[2] = make_solid_bmp(16, 16, smashset::Color32{20, 32, 64, 255});
    assets.menu_fonts[0].load(make_font_sheet(24, 24, smashset::Color32{40, 120, 255, 255}));
    assets.menu_fonts[1].load(make_font_sheet(24, 24, smashset::Color32{255, 60, 60, 255}));
    assets.menu_fonts[2].load(make_font_sheet(24, 24, smashset::Color32{255, 220, 40, 255}));
    assets.menu_fonts[3].load(make_font_sheet(24, 24, smashset::Color32{180, 180, 180, 255}));
    assets.mini_font.load(make_font_sheet(8, 9, smashset::Color32{255, 255, 255, 255}));
    assets.font_m1.load(make_font_sheet(16, 16, smashset::Color32{255, 255, 255, 255}));
    return assets;
}

void tap_key(smashset::Engine& engine, std::uint8_t dik_code) {
    smashset::InputState down;
    down.keys[dik_code] = true;
    engine.tick(down);
    (void)engine.take_audio_commands();
    smashset::InputState up;
    engine.tick(up);
    (void)engine.take_audio_commands();
}

void advance_idle(smashset::Engine& engine, int ticks) {
    smashset::InputState idle;
    for (int i = 0; i < ticks; ++i) {
        engine.tick(idle);
        (void)engine.take_audio_commands();
    }
}

class RecordingTextRenderer final : public smashset::ITextRenderer {
public:
    struct DrawCall {
        std::int32_t x = 0;
        std::int32_t y = 0;
        std::string text;
        smashset::Color32 color;
    };

    void draw_outlined_text(smashset::Framebuffer& fb,
                            std::int32_t x,
                            std::int32_t y,
                            std::string_view utf8_text,
                            smashset::Color32 color,
                            std::optional<smashset::Rect> clip_rect) override {
        (void)fb;
        (void)clip_rect;
        calls.push_back(DrawCall{x, y, std::string(utf8_text), color});
    }

    [[nodiscard]] std::string_view name() const noexcept override { return "RecordingTextRenderer"; }

    std::vector<DrawCall> calls;
};

void write_u16(std::vector<std::uint8_t>& buf, std::size_t off, std::uint16_t val) {
    buf[off] = static_cast<std::uint8_t>(val & 0xFFU);
    buf[off + 1U] = static_cast<std::uint8_t>((val >> 8U) & 0xFFU);
}

void write_u32(std::vector<std::uint8_t>& buf, std::size_t off, std::uint32_t val) {
    buf[off] = static_cast<std::uint8_t>(val & 0xFFU);
    buf[off + 1U] = static_cast<std::uint8_t>((val >> 8U) & 0xFFU);
    buf[off + 2U] = static_cast<std::uint8_t>((val >> 16U) & 0xFFU);
    buf[off + 3U] = static_cast<std::uint8_t>((val >> 24U) & 0xFFU);
}

[[nodiscard]] std::vector<std::uint8_t> build_synthetic_pe32(std::uint32_t image_base,
                                                             std::uint32_t sec_rva,
                                                             std::uint32_t sec_size) {
    constexpr std::uint32_t kPeOffset = 0x80U;
    constexpr std::uint16_t kOptSize = 224U;
    constexpr std::uint32_t kRawOffset = 0x200U;

    std::vector<std::uint8_t> pe(kRawOffset + sec_size, 0U);
    pe[0] = 'M';
    pe[1] = 'Z';
    write_u32(pe, 0x3CU, kPeOffset);
    pe[kPeOffset + 0U] = 'P';
    pe[kPeOffset + 1U] = 'E';
    write_u16(pe, kPeOffset + 4U, 0x014CU);
    write_u16(pe, kPeOffset + 6U, 1U);
    write_u16(pe, kPeOffset + 20U, kOptSize);
    const std::size_t opt_off = kPeOffset + 24U;
    write_u16(pe, opt_off, 0x010BU);
    write_u32(pe, opt_off + 28U, image_base);
    const std::size_t sec_off = opt_off + kOptSize;
    std::memcpy(pe.data() + sec_off, ".data", 5U);
    write_u32(pe, sec_off + 8U, sec_size);
    write_u32(pe, sec_off + 12U, sec_rva);
    write_u32(pe, sec_off + 16U, sec_size);
    write_u32(pe, sec_off + 20U, kRawOffset);
    return pe;
}

void write_pe_cstr(std::vector<std::uint8_t>& pe,
                   std::uint32_t image_base,
                   std::uint32_t sec_rva,
                   std::uint32_t va,
                   std::string_view text) {
    const std::size_t off = 0x200U + (va - (image_base + sec_rva));
    std::memcpy(pe.data() + off, text.data(), text.size());
    pe[off + text.size()] = 0U;
}

}  // namespace

TEST_CASE("Engine increments play_time_frames each tick and flushes saves on shutdown unless debug") {
    const TempDirGuard tmp(std::filesystem::temp_directory_path() / "smashset_phase4_shutdown");
    const auto save_dir = tmp.path / "Save";
    const auto gd_path = save_dir / "GameData.sav";
    const auto rk_path = save_dir / "Ranking.sav";
    const auto kc_path = save_dir / "KeyConf.sav";

    smashset::Engine eng;
    eng.init_synthetic(make_menu_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x12345678U,
                       smashset::Localization{},
                       smashset::default_key_item_set(),
                       tmp.path);
    (void)eng.take_audio_commands();

    advance_idle(eng, 15);
    CHECK(eng.game_data().play_time_frames == 15);

    eng.shutdown();
    REQUIRE(std::filesystem::exists(gd_path));
    REQUIRE(std::filesystem::exists(rk_path));
    REQUIRE(std::filesystem::exists(kc_path));
    CHECK(std::filesystem::file_size(gd_path) == smashset::kGameDataByteSize);
    CHECK(std::filesystem::file_size(rk_path) == smashset::kRankingByteSize);
    CHECK(std::filesystem::file_size(kc_path) == smashset::kKeyConfigByteSize);

    const auto loaded_gd = smashset::load_game_data_from_file(gd_path);
    REQUIRE(loaded_gd.ok());
    CHECK(loaded_gd.value().play_time_frames == 15);

    // Calling shutdown again does not overwrite after already flushed.
    advance_idle(eng, 5);
    eng.shutdown();
    const auto reloaded_gd = smashset::load_game_data_from_file(gd_path);
    REQUIRE(reloaded_gd.ok());
    CHECK(reloaded_gd.value().play_time_frames == 15);

    // Debug mode suppresses shutdown writes cleanly.
    const TempDirGuard dbg_tmp(std::filesystem::temp_directory_path() /
                               "smashset_phase4_shutdown_dbg");
    smashset::Engine dbg_eng;
    dbg_eng.init_synthetic(make_menu_assets(),
                           smashset::default_game_data(),
                           smashset::default_ranking_data(),
                           smashset::default_key_config(),
                           0x12345678U,
                           smashset::Localization{},
                           smashset::default_key_item_set(),
                           dbg_tmp.path);
    dbg_eng.enable_debug_mode(false);
    advance_idle(dbg_eng, 10);
    dbg_eng.shutdown();
    CHECK(!std::filesystem::exists(dbg_tmp.path / "Save" / "GameData.sav"));
    CHECK(!std::filesystem::exists(dbg_tmp.path / "Save" / "Ranking.sav"));
    CHECK(!std::filesystem::exists(dbg_tmp.path / "Save" / "KeyConf.sav"));
}

TEST_CASE("OptionScene Full Screen row persists to Forever.dat cleanly without altering GameData.sav") {
    const TempDirGuard tmp(std::filesystem::temp_directory_path() / "smashset_phase4_fullscreen");
    const auto forever_path = tmp.path / "Save" / "Forever.dat";
    const auto gd_path = tmp.path / "Save" / "GameData.sav";

    smashset::Engine eng;
    RecordingTextRenderer tr;
    eng.init_synthetic(make_menu_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x11223344U,
                       smashset::Localization{},
                       smashset::default_key_item_set(),
                       tmp.path);
    eng.set_text_renderer(&tr);
    (void)eng.take_audio_commands();
    advance_idle(eng, 12);

    tap_key(eng, smashset::dik::kUp);  // 4 EXIT
    tap_key(eng, smashset::dik::kUp);  // 3 OPTION
    tap_key(eng, smashset::dik::kReturn);
    REQUIRE(eng.current_scene() == smashset::SceneId::Option);

    tap_key(eng, smashset::dik::kUp);  // Wraps 0 -> 4 Language
    CHECK(eng.option_cursor() == 4U);
    tap_key(eng, smashset::dik::kUp);  // 4 -> 3 Full Screen
    CHECK(eng.option_cursor() == 3U);
    CHECK(!eng.fullscreen_enabled());

    tap_key(eng, smashset::dik::kReturn);
    CHECK(eng.fullscreen_enabled());
    REQUIRE(std::filesystem::exists(forever_path));
    const auto cfg_on = smashset::load_forever_config_from_file(forever_path);
    REQUIRE(cfg_on.ok());
    CHECK(cfg_on.value().fullscreen == true);
    CHECK(!std::filesystem::exists(gd_path));

    // Also switch Language to Italian from Option row 4 and confirm persistence in Forever.dat.
    tap_key(eng, smashset::dik::kDown);
    CHECK(eng.option_cursor() == 4U);
    tap_key(eng, smashset::dik::kRight);
    tap_key(eng, smashset::dik::kRight);
    CHECK(eng.language() == smashset::Language::Italian);
    const auto cfg_it = smashset::load_forever_config_from_file(forever_path);
    REQUIRE(cfg_it.ok());
    CHECK(cfg_it.value().language == smashset::Language::Italian);

    tr.calls.clear();
    eng.render();
    const bool drew_label = std::any_of(
        tr.calls.begin(), tr.calls.end(), [](const auto& c) { return c.text == "Schermo Intero"; });
    const bool drew_on = std::any_of(tr.calls.begin(), tr.calls.end(), [](const auto& c) {
        return c.text.find("ON") != std::string::npos;
    });
    const bool drew_lang = std::any_of(tr.calls.begin(), tr.calls.end(), [](const auto& c) {
        return c.text == "[ Italiano ]";
    });
    CHECK(drew_label);
    CHECK(drew_on);
    CHECK(drew_lang);

    tap_key(eng, smashset::dik::kEscape);  // Writes 13-byte GameData.sav
    REQUIRE(std::filesystem::exists(gd_path));
    CHECK(std::filesystem::file_size(gd_path) == smashset::kGameDataByteSize);

    // Reload via Save/Forever.dat into a fresh Engine instance.
    smashset::Engine reloaded;
    reloaded.init(tmp.path);
    CHECK(reloaded.fullscreen_enabled());
    CHECK(reloaded.language() == smashset::Language::Italian);
}

TEST_CASE("Legacy lowercase forever.dat is loaded and renamed to Forever.dat on the next settings save") {
    const TempDirGuard tmp(std::filesystem::temp_directory_path() / "smashset_forever_dat_rename");
    std::filesystem::create_directories(tmp.path / "Save");
    const auto legacy = tmp.path / "Save" / "forever.dat";
    smashset::ForeverConfig legacy_cfg;
    legacy_cfg.fullscreen = true;
    REQUIRE(smashset::save_forever_config_to_file(legacy, legacy_cfg).ok());

    smashset::Engine eng;
    eng.init(tmp.path);
    CHECK(eng.fullscreen_enabled());  // read back through the case-insensitive save locator
    eng.flush_persistent_saves();

    std::vector<std::string> names;
    for (const auto& entry : std::filesystem::directory_iterator(tmp.path / "Save")) {
        names.push_back(entry.path().filename().string());
    }
    CHECK(std::count(names.begin(), names.end(), std::string("Forever.dat")) == 1);
    CHECK(std::count(names.begin(), names.end(), std::string("forever.dat")) == 0);
}

TEST_CASE("2-player Gamepad input navigates menus, drives P1 Trial & 2P VS, and is ignored during KeyConf capture") {
    smashset::Engine eng;
    eng.init_synthetic(make_menu_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x55667788U);
    (void)eng.take_audio_commands();
    advance_idle(eng, 12);

    // Navigate menu with P1 pad down -> VS (index 1) and confirm with P1 pad action.
    {
        smashset::InputState down;
        down.pads[0].down = true;
        eng.tick(down);
        advance_idle(eng, 1);
    }
    CHECK(eng.current_cursor() == 1U);  // VS
    {
        smashset::InputState act;
        act.pads[0].action = true;
        eng.tick(act);
        advance_idle(eng, 1);
    }
    REQUIRE(eng.current_scene() == smashset::SceneId::VsMenu);
    advance_idle(eng, 12);
    tap_key(eng, smashset::dik::kDown);  // VS 2P

    smashset::InputState select_local;
    select_local.pads[0].action = true;
    eng.tick(select_local);
    advance_idle(eng, 12);
    REQUIRE(eng.current_scene() == smashset::SceneId::VsSetup);

    // Start VS Game using P1 pad action.
    {
        smashset::InputState act;
        act.pads[0].action = true;
        eng.tick(act);
        advance_idle(eng, 1);
    }
    REQUIRE(eng.current_scene() == smashset::SceneId::VsGame);

    // End serve timer deterministically so both paddles can move independently.
    eng.mutable_vs_session().mutable_p1_paddle().serve_timer = 0;
    eng.mutable_vs_session().mutable_p1_paddle().sight.visible = false;
    eng.mutable_vs_session().mutable_p2_paddle().serve_timer = 0;
    eng.mutable_vs_session().mutable_p2_paddle().sight.visible = false;
    const double p1_start_y = eng.vs_session().p1_paddle().y;
    const double p2_start_y = eng.vs_session().p2_paddle().y;

    smashset::InputState both_pads;
    both_pads.pads[0].up = true;
    both_pads.pads[1].down = true;
    for (int i = 0; i < 6; ++i) {
        eng.tick(both_pads);
        (void)eng.take_audio_commands();
    }
    CHECK(eng.vs_session().p1_paddle().y < p1_start_y);
    CHECK(eng.vs_session().p2_paddle().y > p2_start_y);

    // Cancel out of VsGame -> Pause -> Exit -> Title using pad cancel.
    {
        smashset::InputState cancel;
        cancel.pads[1].cancel = true;
        eng.tick(cancel);
        advance_idle(eng, 12);
        tap_key(eng, smashset::dik::kDown);
        tap_key(eng, smashset::dik::kDown);
        tap_key(eng, smashset::dik::kReturn);  // EXIT VS
    }
    REQUIRE(eng.current_scene() == smashset::SceneId::VsSetup);
    advance_idle(eng, 12);
    tap_key(eng, smashset::dik::kEscape);
    REQUIRE(eng.current_scene() == smashset::SceneId::VsMenu);
    advance_idle(eng, 12);
    {
        smashset::InputState cancel;
        cancel.pads[0].cancel = true;
        eng.tick(cancel);
        advance_idle(eng, 1);
    }
    REQUIRE(eng.current_scene() == smashset::SceneId::Title);
    advance_idle(eng, 12);

    // KeyConf capture ignores pad directions/actions while allowing pad.cancel to back out.
    tap_key(eng, smashset::dik::kDown);  // 1 VS
    tap_key(eng, smashset::dik::kDown);  // 2 KEY CONF
    tap_key(eng, smashset::dik::kReturn);
    REQUIRE(eng.current_scene() == smashset::SceneId::KeyConf);
    advance_idle(eng, 2);  // arm release
    {
        smashset::InputState pad_spam;
        pad_spam.pads[0].up = true;
        pad_spam.pads[0].action = true;
        pad_spam.pads[1].down = true;
        eng.tick(pad_spam);
        advance_idle(eng, 1);
    }
    CHECK(eng.key_conf_step() == 0U);
    {
        smashset::InputState cancel;
        cancel.pads[0].cancel = true;
        eng.tick(cancel);
        advance_idle(eng, 1);
    }
    CHECK(eng.current_scene() == smashset::SceneId::Title);
    advance_idle(eng, 12);

    // Trial P1 pad movement and Aim Sight toggle.
    tap_key(eng, smashset::dik::kReturn);  // -> PlayModeSelect
    advance_idle(eng, 12);
    tap_key(eng, smashset::dik::kReturn);  // -> Trial
    REQUIRE(eng.current_scene() == smashset::SceneId::Trial);
    eng.mutable_trial_session().mutable_paddle().serve_timer = 0;
    eng.mutable_trial_session().mutable_paddle().sight.visible = false;
    const double trial_start_y = eng.trial_session().paddle().y;
    {
        smashset::InputState pad_down;
        pad_down.pads[0].down = true;
        for (int i = 0; i < 6; ++i) {
            eng.tick(pad_down);
            (void)eng.take_audio_commands();
        }
    }
    CHECK(eng.trial_session().paddle().y > trial_start_y);
    {
        smashset::InputState pad_act;
        pad_act.pads[0].action = true;
        eng.tick(pad_act);
        advance_idle(eng, 1);
    }
    CHECK(eng.trial_session().paddle().sight.visible);
}

TEST_CASE("Right Alt+Numpad1 toggles FPS overlay and Right Alt+F11 toggles 4-color corner spinner") {
    smashset::Engine eng;
    RecordingTextRenderer tr;
    eng.init_synthetic(make_menu_assets());
    eng.set_text_renderer(&tr);
    (void)eng.take_audio_commands();

    CHECK(!eng.fps_overlay_enabled());
    CHECK(!eng.debug_spinner_enabled());
    eng.render();
    CHECK((eng.framebuffer().get_pixel(626, 466) != smashset::text_color_rgb(smashset::TextColor::Yellow)));

    // Toggle FPS overlay ON with Right Alt + Numpad 1 and verify "FPS : 59" at (550, 20).
    smashset::InputState combo;
    combo.measured_fps = 59;
    combo.keys[smashset::dik::kRAlt] = true;
    combo.keys[smashset::dik::kNumpad1] = true;
    eng.tick(combo);
    (void)eng.take_audio_commands();
    CHECK(eng.fps_overlay_enabled());

    tr.calls.clear();
    eng.render();
    const bool drew_fps = std::any_of(tr.calls.begin(), tr.calls.end(), [](const auto& c) {
        return c.x == 550 && c.y == 20 && c.text == "FPS : 59";
    });
    CHECK(drew_fps);

    // Toggle Debug Spinner ON with Right Alt + F11 and confirm all 4 colors cycle at (624, 464).
    combo.keys[smashset::dik::kNumpad1] = false;
    combo.keys[smashset::dik::kF11] = true;
    eng.tick(combo);
    (void)eng.take_audio_commands();
    CHECK(eng.debug_spinner_enabled());

    std::set<std::uint32_t> observed_colors;
    for (int f = 0; f < 4; ++f) {
        eng.render();
        const smashset::Color32 px = eng.framebuffer().get_pixel(626, 466);
        const std::uint32_t packed = (static_cast<std::uint32_t>(px.r) << 16U) |
                                     (static_cast<std::uint32_t>(px.g) << 8U) |
                                     static_cast<std::uint32_t>(px.b);
        observed_colors.insert(packed);
        advance_idle(eng, 1);
    }
    CHECK(observed_colors.size() == 4U);

    // Toggle both OFF cleanly.
    smashset::InputState off_combo;
    off_combo.keys[smashset::dik::kRAlt] = true;
    off_combo.keys[smashset::dik::kNumpad1] = true;
    off_combo.keys[smashset::dik::kF11] = true;
    eng.tick(off_combo);
    (void)eng.take_audio_commands();
    CHECK(!eng.fps_overlay_enabled());
    CHECK(!eng.debug_spinner_enabled());
}

TEST_CASE("Mouse-click easter egg triggers once per click across scenes and extracts JA PE VAs") {
    std::vector<std::uint8_t> pe = build_synthetic_pe32(0x00400000U, 0x0008B000U, 0x6000U);
    write_pe_cstr(pe, 0x00400000U, 0x0008B000U, 0x0048FCB4U, "JA_MOUSE_COMMON");
    write_pe_cstr(pe, 0x00400000U, 0x0008B000U, 0x0048FC98U, "JA_MOUSE_RARE_L");
    write_pe_cstr(pe, 0x00400000U, 0x0008B000U, 0x0048FCCCU, "JA_MOUSE_RARE_R");

    smashset::Localization loc;
    REQUIRE(loc.load_original_japanese_from_bytes(pe) == 3U);

    smashset::Engine eng;
    eng.init_synthetic(make_menu_assets(),
                       smashset::default_game_data(),
                       smashset::default_ranking_data(),
                       smashset::default_key_config(),
                       0x01020304U,
                       loc);
    (void)eng.take_audio_commands();

    // Holding mouse_left across multiple ticks triggers only one log entry on the initial press.
    const auto count_mouse_notices = [&]() {
        return std::count_if(eng.message_log().lines().begin(),
                             eng.message_log().lines().end(),
                             [](const auto& line) {
                                 return line.text.find("Mouse is not used") != std::string::npos ||
                                        line.text.find("JA_MOUSE_") != std::string::npos;
                             });
    };
    CHECK(count_mouse_notices() == 0);
    smashset::InputState hold_left;
    hold_left.mouse_left = true;
    eng.tick(hold_left);
    eng.tick(hold_left);
    eng.tick(hold_left);
    (void)eng.take_audio_commands();
    REQUIRE(count_mouse_notices() == 1);
    CHECK(eng.message_log().lines().back().text.find("Mouse is not used") != std::string::npos);

    // Toggle to JA and right-click -> emits PE string.
    tap_key(eng, smashset::dik::kF2);
    smashset::InputState right_click;
    right_click.mouse_right = true;
    eng.tick(right_click);
    (void)eng.take_audio_commands();
    CHECK(eng.message_log().lines().back().text.find("JA_MOUSE_") != std::string::npos);

    // Switch JA -> IT -> EN via F2 and enter TRIAL: left clicks go into TrialSession's MessageLog (incl. rare).
    tap_key(eng, smashset::dik::kF2);
    CHECK(eng.language() == smashset::Language::Italian);
    tap_key(eng, smashset::dik::kF2);
    CHECK(eng.language() == smashset::Language::English);
    advance_idle(eng, 12);
    tap_key(eng, smashset::dik::kReturn);  // PlayModeSelect
    advance_idle(eng, 12);
    tap_key(eng, smashset::dik::kReturn);  // Trial
    REQUIRE(eng.current_scene() == smashset::SceneId::Trial);

    bool saw_common = false;
    bool saw_rare_left = false;
    bool saw_rare_right = false;
    for (int i = 0; i < 400; ++i) {
        smashset::InputState press;
        if (i % 2 == 0) {
            press.mouse_left = true;
        } else {
            press.mouse_right = true;
        }
        eng.tick(press);
        smashset::InputState release;
        eng.tick(release);
        (void)eng.take_audio_commands();
        const std::string& latest = eng.message_log().lines().back().text;
        if (latest == "Mouse is not used") {
            saw_common = true;
        } else if (latest == "Mouse is not used (^o^)") {
            saw_rare_left = true;
        } else if (latest == "Mouse is not used (-_-)") {
            saw_rare_right = true;
        }
        if (saw_common && saw_rare_left && saw_rare_right) {
            break;
        }
    }
    CHECK(saw_common);
    CHECK(saw_rare_left);
    CHECK(saw_rare_right);
}
