#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include "core/text_keys.hpp"

namespace smashset {

// TODO: Expand localization support (external translation files, additional languages such as
// Italian, and a persisted selector inside OptionScene).

struct TranslationEntry {
    TextKey key;
    std::string_view utf8_text;
};

inline constexpr std::array<TranslationEntry, static_cast<std::size_t>(TextKey::kCount)>
    kEnglishTranslations{{
        {TextKey::TitleSimpleHeader, "SMASH SET!"},
        {TextKey::TitleVersion, "ver.2.3"},
        {TextKey::HintMove, "Move: UP / DOWN"},
        {TextKey::HintSelect, "Select: ENTER"},
        {TextKey::HintBack, "Back: ESC"},
        {TextKey::HintLangToggle, "Language: F2 (EN/JA)"},

        {TextKey::DescTitlePlay, "[PLAY] Block Breaker (1P)"},
        {TextKey::DescTitleVs, "[VS] 2P Versus Battle"},
        {TextKey::DescTitleKeyConf, "[KEY CONF] Configure Controls"},
        {TextKey::DescTitleOption, "[OPTION] Sight & Music Settings"},
        {TextKey::DescTitleExit, "[EXIT] Quit Game"},

        {TextKey::DescTrialCleared, "[TRIAL] Main Course - Endless Stages"},
        {TextKey::DescTrialDefault, "[TRIAL] Main Course - 30 Stages"},
        {TextKey::DescSpeedCleared, "[SPEED] Fast Ball - Endless Stages"},
        {TextKey::DescSpeedDefault, "[SPEED] Fast Ball - 20 Stages"},
        {TextKey::DescSpeedLocked1, "[SPEED] Clear TRIAL first"},
        {TextKey::DescSpeedLocked2, "        to unlock this mode."},
        {TextKey::DescPanicCleared, "[PANIC] Heavy Items - Endless Stages"},
        {TextKey::DescPanicDefault, "[PANIC] Heavy Items - 20 Stages"},
        {TextKey::DescPanicLocked1, "[PANIC] Clear SPEED first"},
        {TextKey::DescPanicLocked2, "        to unlock this mode."},
        {TextKey::DescGunCleared, "[GUN] Always MachineGun - Endless Stages"},
        {TextKey::DescGunDefault, "[GUN] Always MachineGun - 30 Stages"},
        {TextKey::DescGunLocked1, "[GUN] Clear PANIC first"},
        {TextKey::DescGunLocked2, "      to unlock this mode."},
        {TextKey::DescKeyItem, "[KEY-ITEM] Equip Key Items"},
        {TextKey::DescPlayExit, "[EXIT] Return to Title Menu"},

        {TextKey::StatMaxStage, "  MAX STAGE [%8d]"},
        {TextKey::StatMaxScore, "  MAX SCORE [%8d]"},
        {TextKey::StatMaxSpeed, "  MAX SPEED [%8d]"},
        {TextKey::StatClearBadge, "                              <CLEAR!>"},

        {TextKey::NoticeVsStub, "[VS] Coming in Phase 3."},
        {TextKey::NoticeKeyConfStub, "[KEY CONF] Coming in Phase 2."},
        {TextKey::NoticeOptionStub, "[OPTION] Coming in Phase 2."},
        {TextKey::NoticeTrialStub, "[TRIAL] Gameplay coming in Phase 3."},
        {TextKey::NoticeSpeedStub, "[SPEED] Gameplay coming in Phase 3."},
        {TextKey::NoticePanicStub, "[PANIC] Gameplay coming in Phase 3."},
        {TextKey::NoticeGunStub, "[GUN] Gameplay coming in Phase 3."},
        {TextKey::NoticeKeyItemStub, "[KEY-ITEM] Coming in Phase 2."},
    }};

}  // namespace smashset
