#include "core/touch_controls.hpp"

#include "test_harness.hpp"

namespace {

using smashset::TouchControls;

// 1920x1080 (16:9): the 4:3 picture is 1440 wide, leaving 240 px bands. Density 2.625 (420 dpi).
constexpr float kW = 1920.0F;
constexpr float kH = 1080.0F;
constexpr float kDp = 2.625F;

[[nodiscard]] TouchControls make_controls() {
    TouchControls controls;
    controls.set_layout(kW, kH, kDp);
    return controls;
}

}  // namespace

TEST_CASE("Touch controls: layout fills the 16:9 side bands") {
    const TouchControls controls = make_controls();
    CHECK(controls.band_width() == 240.0F);
    // The hit column is at least 96 dp (252 px here); the drawn buttons still fit inside the band.
    for (const auto& b : controls.buttons()) {
        CHECK(!b.pressed);
        CHECK(b.radius >= 30.0F * kDp);
        const bool left = b.cx < kW / 2.0F;
        CHECK((left ? b.cx + b.radius <= 240.0F : b.cx - b.radius >= kW - 240.0F));
    }

    // 4:3 screen: no band, controls get a minimum column over the picture.
    TouchControls square;
    square.set_layout(1024.0F, 768.0F, 1.0F);
    CHECK(square.band_width() == 0.0F);
    CHECK(square.column_width() == 96.0F);
}

TEST_CASE("Touch controls: Up/Down and Back/Forward zones, sliding between them") {
    TouchControls controls = make_controls();
    CHECK(!controls.pad().up);
    CHECK(controls.pad().chord_items);

    controls.finger_down(1, 100.0F, kH * 0.5F);  // left middle = Up
    CHECK(controls.pad().up);
    CHECK(!controls.pad().down);

    // Slide down (even drifting onto the picture): Down, never released.
    controls.finger_move(1, 400.0F, kH * 0.9F);
    CHECK(!controls.pad().up);
    CHECK(controls.pad().down);

    // Sliding up into the item zone keeps Up instead of grabbing the item button.
    controls.finger_move(1, 100.0F, kH * 0.1F);
    CHECK(controls.pad().up);
    CHECK(!controls.pad().item_group_low);

    controls.set_time_ms(5000);
    controls.finger_down(2, kW - 100.0F, kH * 0.9F);  // right bottom = Forward
    controls.finger_down(3, kW - 100.0F, kH * 0.5F);  // right middle = Back
    CHECK(controls.pad().action);
    CHECK(!controls.pad().cancel);  // Back needs a short hold
    controls.set_time_ms(5500);
    CHECK(controls.pad().cancel);
    CHECK(controls.pad().up);

    controls.finger_up(1);
    controls.finger_up(2);
    CHECK(!controls.pad().up);
    CHECK(!controls.pad().action);
    CHECK(controls.pad().cancel);
    controls.release_all();
    CHECK(!controls.any_finger_down());
    CHECK(!controls.pad().cancel);

    // Touches on the picture itself do nothing.
    controls.finger_down(4, kW / 2.0F, kH / 2.0F);
    CHECK(controls.any_finger_down());
    smashset::PlayerPadInput idle;
    idle.chord_items = true;
    CHECK(controls.pad() == idle);
}

TEST_CASE("Touch controls: hold an item button and drag once to pick a slot direction") {
    TouchControls controls = make_controls();
    controls.finger_down(7, 120.0F, kH * 0.15F);  // left top = items 1-4
    auto pad = controls.pad();
    CHECK(pad.item_group_low);
    CHECK(!pad.item_group_high);
    CHECK(!pad.up && !pad.right && !pad.down && !pad.left);
    REQUIRE(controls.item_radial().has_value());
    CHECK(!controls.item_radial()->high_group);
    CHECK(!controls.item_radial()->selected.has_value());

    // A small wobble below the threshold picks nothing.
    controls.finger_move(7, 130.0F, kH * 0.15F + 5.0F);
    CHECK(!controls.pad().right);

    // Drag right: slot 2 direction (counterclockwise from slot 1 at the bottom), latched.
    controls.finger_move(7, 120.0F + 80.0F, kH * 0.15F + 10.0F);
    pad = controls.pad();
    CHECK(pad.item_group_low);
    CHECK(pad.right);
    CHECK(controls.item_radial()->selected == TouchControls::Direction::Right);
    controls.finger_move(7, 120.0F, kH * 0.15F + 200.0F);
    CHECK(controls.pad().right);
    CHECK(!controls.pad().down);

    controls.finger_up(7);
    CHECK(!controls.pad().item_group_low);
    CHECK(!controls.item_radial().has_value());

    // Right top = items 5-8: drag down = slot 5, the first of the group.
    controls.finger_down(8, kW - 120.0F, kH * 0.2F);
    controls.finger_move(8, kW - 120.0F, kH * 0.2F + 90.0F);
    pad = controls.pad();
    CHECK(pad.item_group_high);
    CHECK(pad.down);
    CHECK(controls.item_radial()->high_group);
    CHECK(controls.item_radial()->selected == TouchControls::Direction::Down);
    CHECK(static_cast<int>(TouchControls::Direction::Down) == 0);
    CHECK(static_cast<int>(TouchControls::Direction::Up) == 2);
}

TEST_CASE("Touch controls: Back acts only after a half-second hold and shows its progress") {
    TouchControls controls = make_controls();
    const auto back = [&controls]() { return controls.buttons()[4]; };
    REQUIRE(back().button == TouchControls::Button::Back);

    controls.set_time_ms(10000);
    controls.finger_down(1, kW - 100.0F, kH * 0.5F);
    CHECK(back().hold_progress == 0.0F);
    controls.set_time_ms(10250);
    CHECK(!controls.pad().cancel);
    CHECK(back().hold_progress == 0.5F);
    controls.set_time_ms(10500);
    CHECK(controls.pad().cancel);
    CHECK(back().hold_progress == 1.0F);

    // A quick touch (an edge swipe for the system bars) never acts.
    controls.finger_up(1);
    controls.finger_down(2, kW - 20.0F, kH * 0.5F);
    controls.set_time_ms(10800);
    controls.finger_up(2);
    CHECK(!controls.pad().cancel);

    // Sliding from Forward onto Back starts the hold from there; other buttons act at once.
    controls.finger_down(3, kW - 100.0F, kH * 0.9F);
    CHECK(controls.pad().action);
    CHECK(controls.buttons()[5].hold_progress == 0.0F);
    controls.set_time_ms(12000);
    controls.finger_move(3, kW - 100.0F, kH * 0.5F);
    controls.set_time_ms(12400);
    CHECK(!controls.pad().cancel);
    controls.set_time_ms(12500);
    CHECK(controls.pad().cancel);
}
