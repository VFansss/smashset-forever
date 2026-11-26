#pragma once

#include <array>
#include <cstdint>

#include "core/text_keys.hpp"

namespace smashset {

/// Maps TextKey identifiers to verified virtual addresses in original SmashSet.exe (base 0x00400000)
/// so Japanese text can be read directly from a user-supplied binary without shipping copyrighted
/// strings in the repository.
struct OriginalStringRef {
    TextKey key;
    std::uint32_t virtual_address;
};

inline constexpr std::array<OriginalStringRef, 30> kOriginalJaStringRefs{{
    // Title scene overlay (0x00406514)
    {TextKey::TitleSimpleHeader, 0x0048B88CU},
    {TextKey::TitleVersion, 0x0048B8A0U},
    {TextKey::HintMove, 0x0048B8A8U},
    {TextKey::HintSelect, 0x0048B8BCU},
    {TextKey::HintBack, 0x0048B8D0U},

    // Title menu descriptions (0x00444678)
    {TextKey::DescTitlePlay, 0x0048FD40U},
    {TextKey::DescTitleVs, 0x0048FD64U},
    {TextKey::DescTitleKeyConf, 0x0048FD7CU},
    {TextKey::DescTitleOption, 0x0048FDA4U},
    {TextKey::DescTitleExit, 0x0048FDC8U},

    // Play mode descriptions & ranking labels (0x00444d86)
    {TextKey::DescTrialCleared, 0x0048FE10U},
    {TextKey::DescTrialDefault, 0x0048FE38U},
    {TextKey::StatMaxStage, 0x0048FE64U},
    {TextKey::StatMaxScore, 0x0048FE78U},
    {TextKey::StatMaxSpeed, 0x0048FE8CU},
    {TextKey::StatClearBadge, 0x0048FEA0U},
    {TextKey::DescSpeedCleared, 0x0048FED0U},
    {TextKey::DescSpeedDefault, 0x0048FEF8U},
    {TextKey::DescSpeedLocked1, 0x0048FF8CU},
    {TextKey::DescSpeedLocked2, 0x0048FFB4U},
    {TextKey::DescPanicCleared, 0x0048FFDCU},
    {TextKey::DescPanicDefault, 0x00490004U},
    {TextKey::DescPanicLocked1, 0x0049009CU},
    {TextKey::DescPanicLocked2, 0x004900C4U},
    {TextKey::DescGunCleared, 0x004900ECU},
    {TextKey::DescGunDefault, 0x00490114U},
    {TextKey::DescGunLocked1, 0x004901A8U},
    {TextKey::DescGunLocked2, 0x004901CCU},
    {TextKey::DescKeyItem, 0x004901F0U},
    {TextKey::DescPlayExit, 0x00490220U},
}};

}  // namespace smashset
