#pragma once

#include <array>
#include <cstdint>

#include "translations/text_keys.hpp"

namespace smashset {

/// Maps TextKey identifiers to verified virtual addresses in original SmashSet.exe (base 0x00400000)
/// so Japanese text can be read directly from a user-supplied binary without shipping copyrighted
/// strings in the repository.
struct OriginalStringRef {
    TextKey key;
    std::uint32_t virtual_address;
};

inline constexpr auto kOriginalJaStringRefs = std::to_array<OriginalStringRef>({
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

    // Option scene labels, values, hints, and descriptions (0x00402e85, 0x004030a1)
    {TextKey::OptionLabelSight, 0x0048B5E0U},
    {TextKey::OptionLabelBgm, 0x0048B5ECU},
    {TextKey::OptionLabelDraw, 0x0048B5F8U},
    {TextKey::OptionSightA, 0x0048B604U},
    {TextKey::OptionSightB, 0x0048B618U},
    {TextKey::OptionBgmOn, 0x0048B634U},
    {TextKey::OptionBgmOff, 0x0048B64CU},
    {TextKey::OptionDrawA, 0x0048B668U},
    {TextKey::OptionDrawB, 0x0048B67CU},
    {TextKey::OptionHintMove, 0x0048B698U},
    {TextKey::OptionHintSelect, 0x0048B6ACU},
    {TextKey::OptionHintBack, 0x0048B6C0U},
    {TextKey::DescOptionSight0, 0x0048B6D0U},
    {TextKey::DescOptionSight1, 0x0048B700U},
    {TextKey::DescOptionSight2, 0x0048B71CU},
    {TextKey::DescOptionBgm0, 0x0048B740U},
    {TextKey::DescOptionBgm1, 0x0048B758U},
    {TextKey::DescOptionBgm2, 0x0048B76CU},
    {TextKey::DescOptionDraw0, 0x0048B780U},
    {TextKey::DescOptionDraw1, 0x0048B7A0U},
    {TextKey::DescOptionDraw2, 0x0048B7ACU},

    // KeyItem scene shared overlay & shared description notes (0x004028be, 0x00425057..0x0042e5fc)
    {TextKey::KeyItemHintSelect, 0x0048B584U},
    {TextKey::KeyItemHintSave, 0x0048B5C8U},
    {TextKey::KeyItemCompleteBadge, 0x0048CC40U},
    {TextKey::KeyItemNoteAutoReflect, 0x0048D110U},
    {TextKey::KeyItemNotePassive, 0x0048DD60U},
    {TextKey::KeyItemNoteNoBoss, 0x0048D9F0U},
    {TextKey::KeyItemNoteTrophy, 0x0048E398U},

    // KeyItem 0..29 titles and description lines (0x00424f19..0x0042a624)
    {TextKey::KeyItemTitleBarrier, 0x0048CBF4U},
    {TextKey::KeyItemDescBarrier1, 0x0048CC00U},
    {TextKey::KeyItemDescBarrier2, 0x0048CC24U},
    {TextKey::KeyItemTitleRecover1, 0x0048CCC8U},
    {TextKey::KeyItemDescRecover1_1, 0x0048CCD4U},
    {TextKey::KeyItemTitleRecover3, 0x0048CD80U},
    {TextKey::KeyItemDescRecover3_1, 0x0048CD8CU},
    {TextKey::KeyItemTitleQuick, 0x0048CE3CU},
    {TextKey::KeyItemDescQuick1, 0x0048CE50U},
    {TextKey::KeyItemDescQuick2, 0x0048CE70U},
    {TextKey::KeyItemTitleLong, 0x0048CF08U},
    {TextKey::KeyItemDescLong1, 0x0048CF14U},
    {TextKey::KeyItemDescLong2, 0x0048CF30U},
    {TextKey::KeyItemTitleMachineGun, 0x0048CFD4U},
    {TextKey::KeyItemDescMachineGun1, 0x0048CFE4U},
    {TextKey::KeyItemDescMachineGun2, 0x0048D000U},

    {TextKey::KeyItemTitleDeath, 0x0048D0B8U},
    {TextKey::KeyItemDescDeath1, 0x0048D0D0U},
    {TextKey::KeyItemDescDeath2, 0x0048D0ECU},
    {TextKey::KeyItemTitleDamage1, 0x0048D1C0U},
    {TextKey::KeyItemDescDamage1_1, 0x0048D1D4U},
    {TextKey::KeyItemDescDamage1_2, 0x0048D1ECU},
    {TextKey::KeyItemTitleDamage3, 0x0048D2C0U},
    {TextKey::KeyItemDescDamage3_1, 0x0048D2D4U},
    {TextKey::KeyItemDescDamage3_2, 0x0048D2ECU},
    {TextKey::KeyItemTitleSlow, 0x0048D3B8U},
    {TextKey::KeyItemDescSlow1, 0x0048D3D0U},
    {TextKey::KeyItemDescSlow2, 0x0048D3ECU},
    {TextKey::KeyItemTitleShort, 0x0048D4C0U},
    {TextKey::KeyItemDescShort1, 0x0048D4D0U},
    {TextKey::KeyItemDescShort2, 0x0048D4F0U},
    {TextKey::KeyItemTitleBlind, 0x0048D5B4U},
    {TextKey::KeyItemDescBlind1, 0x0048D5C4U},
    {TextKey::KeyItemDescBlind2, 0x0048D5E0U},
    {TextKey::KeyItemTitleSwitch, 0x0048D6A8U},
    {TextKey::KeyItemDescSwitch1, 0x0048D6B8U},
    {TextKey::KeyItemDescSwitch2, 0x0048D6D4U},
    {TextKey::KeyItemTitleStop, 0x0048D798U},
    {TextKey::KeyItemDescStop1, 0x0048D7A8U},
    {TextKey::KeyItemDescStop2, 0x0048D7C8U},
    {TextKey::KeyItemTitleLock, 0x0048D88CU},
    {TextKey::KeyItemDescLock1, 0x0048D8A0U},
    {TextKey::KeyItemDescLock2, 0x0048D8C0U},

    {TextKey::KeyItemTitleStagePass, 0x0048D9A4U},
    {TextKey::KeyItemDescStagePass1, 0x0048D9B0U},
    {TextKey::KeyItemDescStagePass2, 0x0048D9D0U},
    {TextKey::KeyItemTitleInit, 0x0048DA94U},
    {TextKey::KeyItemDescInit1, 0x0048DAA0U},
    {TextKey::KeyItemDescInit2, 0x0048DAC4U},
    {TextKey::KeyItemTitleClean, 0x0048DB6CU},
    {TextKey::KeyItemDescClean1, 0x0048DB74U},
    {TextKey::KeyItemDescClean2, 0x0048DB94U},
    {TextKey::KeyItemDescClean3, 0x0048DBB4U},
    {TextKey::KeyItemTitleBallBomb, 0x0048DC5CU},
    {TextKey::KeyItemDescBallBomb1, 0x0048DC6CU},
    {TextKey::KeyItemDescBallBomb2, 0x0048DC8CU},

    {TextKey::KeyItemTitlePresent, 0x0048DD18U},
    {TextKey::KeyItemDescPresent1, 0x0048DD28U},
    {TextKey::KeyItemDescPresent2, 0x0048DD48U},
    {TextKey::KeyItemTitleShortCut, 0x0048DE00U},
    {TextKey::KeyItemDescShortCut1, 0x0048DE14U},
    {TextKey::KeyItemDescShortCut2, 0x0048DE2CU},
    {TextKey::KeyItemTitleBallMiss, 0x0048DF08U},
    {TextKey::KeyItemDescBallMiss1, 0x0048DF18U},
    {TextKey::KeyItemDescBallMiss2, 0x0048DF34U},
    {TextKey::KeyItemTitleItemMiss, 0x0048E00CU},
    {TextKey::KeyItemDescItemMiss1, 0x0048E024U},
    {TextKey::KeyItemDescItemMiss2, 0x0048E044U},
    {TextKey::KeyItemTitleBigBall, 0x0048E0F8U},
    {TextKey::KeyItemDescBigBall1, 0x0048E108U},
    {TextKey::KeyItemTitle2ndBall, 0x0048E1C8U},
    {TextKey::KeyItemDesc2ndBall1, 0x0048E1D8U},
    {TextKey::KeyItemDesc2ndBall2, 0x0048E1F4U},
    {TextKey::KeyItemTitleSlowBall, 0x0048E2A4U},
    {TextKey::KeyItemDescSlowBall1, 0x0048E2B4U},

    {TextKey::KeyItemTitleUfo, 0x0048E36CU},
    {TextKey::KeyItemDescUfo1, 0x0048E378U},
    {TextKey::KeyItemTitleEye, 0x0048E42CU},
    {TextKey::KeyItemDescEye1, 0x0048E438U},
    {TextKey::KeyItemTitleRyman, 0x0048E4F0U},
    {TextKey::KeyItemDescRyman1, 0x0048E4FCU},
    {TextKey::KeyItemTitleEnd, 0x0048E5B0U},
    {TextKey::KeyItemDescEnd1, 0x0048E5B8U},
});

}  // namespace smashset
