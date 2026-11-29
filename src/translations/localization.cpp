#include "translations/localization.hpp"

#include <algorithm>
#include <cstdio>
#include <optional>
#include <system_error>
#include <vector>

#include "core/asset_source.hpp"
#include "core/binary_io.hpp"
#include "core/shift_jis.hpp"
#include "translations/original_text_map.hpp"
#include "translations/translations_en.hpp"
#include "translations/translations_it.hpp"
#include "translations/translations_ja_extra.hpp"

namespace smashset {

namespace {

struct TextKeyNameEntry {
    TextKey key;
    std::string_view name;
};

inline constexpr std::array<TextKeyNameEntry, static_cast<std::size_t>(TextKey::kCount)>
    kTextKeyNames{{
        {TextKey::TitleSimpleHeader, "TitleSimpleHeader"},
        {TextKey::TitleVersion, "TitleVersion"},
        {TextKey::HintMove, "HintMove"},
        {TextKey::HintSelect, "HintSelect"},
        {TextKey::HintBack, "HintBack"},
        {TextKey::HintLangToggle, "HintLangToggle"},

        {TextKey::DescTitlePlay, "DescTitlePlay"},
        {TextKey::DescTitleVs, "DescTitleVs"},
        {TextKey::DescTitleKeyConf, "DescTitleKeyConf"},
        {TextKey::DescTitleOption, "DescTitleOption"},
        {TextKey::DescTitleExit, "DescTitleExit"},

        {TextKey::DescTrialCleared, "DescTrialCleared"},
        {TextKey::DescTrialDefault, "DescTrialDefault"},
        {TextKey::DescSpeedCleared, "DescSpeedCleared"},
        {TextKey::DescSpeedDefault, "DescSpeedDefault"},
        {TextKey::DescSpeedLocked1, "DescSpeedLocked1"},
        {TextKey::DescSpeedLocked2, "DescSpeedLocked2"},
        {TextKey::DescPanicCleared, "DescPanicCleared"},
        {TextKey::DescPanicDefault, "DescPanicDefault"},
        {TextKey::DescPanicLocked1, "DescPanicLocked1"},
        {TextKey::DescPanicLocked2, "DescPanicLocked2"},
        {TextKey::DescGunCleared, "DescGunCleared"},
        {TextKey::DescGunDefault, "DescGunDefault"},
        {TextKey::DescGunLocked1, "DescGunLocked1"},
        {TextKey::DescGunLocked2, "DescGunLocked2"},
        {TextKey::DescKeyItem, "DescKeyItem"},
        {TextKey::DescPlayExit, "DescPlayExit"},

        {TextKey::StatMaxStage, "StatMaxStage"},
        {TextKey::StatMaxScore, "StatMaxScore"},
        {TextKey::StatMaxSpeed, "StatMaxSpeed"},
        {TextKey::StatClearBadge, "StatClearBadge"},

        {TextKey::NoticeVsStub, "NoticeVsStub"},
        {TextKey::NoticeKeyConfStub, "NoticeKeyConfStub"},
        {TextKey::NoticeTrialStub, "NoticeTrialStub"},
        {TextKey::NoticeSpeedStub, "NoticeSpeedStub"},
        {TextKey::NoticePanicStub, "NoticePanicStub"},
        {TextKey::NoticeGunStub, "NoticeGunStub"},
        {TextKey::NoticeDebugUnlocked, "NoticeDebugUnlocked"},
        {TextKey::NoticeInfiniteItemsEnabled, "NoticeInfiniteItemsEnabled"},

        {TextKey::OptionLabelSight, "OptionLabelSight"},
        {TextKey::OptionLabelBgm, "OptionLabelBgm"},
        {TextKey::OptionLabelDraw, "OptionLabelDraw"},
        {TextKey::OptionLabelFullscreen, "OptionLabelFullscreen"},
        {TextKey::OptionSightA, "OptionSightA"},
        {TextKey::OptionSightB, "OptionSightB"},
        {TextKey::OptionBgmOn, "OptionBgmOn"},
        {TextKey::OptionBgmOff, "OptionBgmOff"},
        {TextKey::OptionDrawA, "OptionDrawA"},
        {TextKey::OptionDrawB, "OptionDrawB"},
        {TextKey::OptionFullscreenOn, "OptionFullscreenOn"},
        {TextKey::OptionFullscreenOff, "OptionFullscreenOff"},
        {TextKey::OptionHintMove, "OptionHintMove"},
        {TextKey::OptionHintSelect, "OptionHintSelect"},
        {TextKey::OptionHintBack, "OptionHintBack"},
        {TextKey::DescOptionSight0, "DescOptionSight0"},
        {TextKey::DescOptionSight1, "DescOptionSight1"},
        {TextKey::DescOptionSight2, "DescOptionSight2"},
        {TextKey::DescOptionBgm0, "DescOptionBgm0"},
        {TextKey::DescOptionBgm1, "DescOptionBgm1"},
        {TextKey::DescOptionBgm2, "DescOptionBgm2"},
        {TextKey::DescOptionDraw0, "DescOptionDraw0"},
        {TextKey::DescOptionDraw1, "DescOptionDraw1"},
        {TextKey::DescOptionDraw2, "DescOptionDraw2"},
        {TextKey::DescOptionFullscreen0, "DescOptionFullscreen0"},
        {TextKey::DescOptionFullscreen1, "DescOptionFullscreen1"},
        {TextKey::DescOptionFullscreen2, "DescOptionFullscreen2"},
        {TextKey::OptionFullscreenUnavailable, "OptionFullscreenUnavailable"},
        {TextKey::DescOptionFullscreenUnavailable0, "DescOptionFullscreenUnavailable0"},
        {TextKey::DescOptionFullscreenUnavailable1, "DescOptionFullscreenUnavailable1"},
        {TextKey::DescOptionFullscreenUnavailable2, "DescOptionFullscreenUnavailable2"},
        {TextKey::OptionHintBackBackspace, "OptionHintBackBackspace"},
        {TextKey::OptionLabelBack, "OptionLabelBack"},
        {TextKey::DescOptionBack0, "DescOptionBack0"},
        {TextKey::DescOptionBack1, "DescOptionBack1"},
        {TextKey::DescOptionBack2, "DescOptionBack2"},
        {TextKey::KeyConfIntroBackspace, "KeyConfIntroBackspace"},
        {TextKey::KeyItemHintSaveBackspace, "KeyItemHintSaveBackspace"},
        {TextKey::OptionLabelLanguage, "OptionLabelLanguage"},
        {TextKey::DescOptionLanguage0, "DescOptionLanguage0"},
        {TextKey::DescOptionLanguage1, "DescOptionLanguage1"},
        {TextKey::DescOptionLanguage2, "DescOptionLanguage2"},

        {TextKey::KeyItemHintSelect, "KeyItemHintSelect"},
        {TextKey::KeyItemHintAssign, "KeyItemHintAssign"},
        {TextKey::KeyItemHintSave, "KeyItemHintSave"},
        {TextKey::KeyItemCompleteBadge, "KeyItemCompleteBadge"},
        {TextKey::KeyItemNoteAutoReflect, "KeyItemNoteAutoReflect"},
        {TextKey::KeyItemNotePassive, "KeyItemNotePassive"},
        {TextKey::KeyItemNoteNoBoss, "KeyItemNoteNoBoss"},
        {TextKey::KeyItemNoteTrophy, "KeyItemNoteTrophy"},

        {TextKey::KeyItemTitleBarrier, "KeyItemTitleBarrier"},
        {TextKey::KeyItemDescBarrier1, "KeyItemDescBarrier1"},
        {TextKey::KeyItemDescBarrier2, "KeyItemDescBarrier2"},
        {TextKey::KeyItemTitleRecover1, "KeyItemTitleRecover1"},
        {TextKey::KeyItemDescRecover1_1, "KeyItemDescRecover1_1"},
        {TextKey::KeyItemTitleRecover3, "KeyItemTitleRecover3"},
        {TextKey::KeyItemDescRecover3_1, "KeyItemDescRecover3_1"},
        {TextKey::KeyItemTitleQuick, "KeyItemTitleQuick"},
        {TextKey::KeyItemDescQuick1, "KeyItemDescQuick1"},
        {TextKey::KeyItemDescQuick2, "KeyItemDescQuick2"},
        {TextKey::KeyItemTitleLong, "KeyItemTitleLong"},
        {TextKey::KeyItemDescLong1, "KeyItemDescLong1"},
        {TextKey::KeyItemDescLong2, "KeyItemDescLong2"},
        {TextKey::KeyItemTitleMachineGun, "KeyItemTitleMachineGun"},
        {TextKey::KeyItemDescMachineGun1, "KeyItemDescMachineGun1"},
        {TextKey::KeyItemDescMachineGun2, "KeyItemDescMachineGun2"},

        {TextKey::KeyItemTitleDeath, "KeyItemTitleDeath"},
        {TextKey::KeyItemDescDeath1, "KeyItemDescDeath1"},
        {TextKey::KeyItemDescDeath2, "KeyItemDescDeath2"},
        {TextKey::KeyItemTitleDamage1, "KeyItemTitleDamage1"},
        {TextKey::KeyItemDescDamage1_1, "KeyItemDescDamage1_1"},
        {TextKey::KeyItemDescDamage1_2, "KeyItemDescDamage1_2"},
        {TextKey::KeyItemTitleDamage3, "KeyItemTitleDamage3"},
        {TextKey::KeyItemDescDamage3_1, "KeyItemDescDamage3_1"},
        {TextKey::KeyItemDescDamage3_2, "KeyItemDescDamage3_2"},
        {TextKey::KeyItemTitleSlow, "KeyItemTitleSlow"},
        {TextKey::KeyItemDescSlow1, "KeyItemDescSlow1"},
        {TextKey::KeyItemDescSlow2, "KeyItemDescSlow2"},
        {TextKey::KeyItemTitleShort, "KeyItemTitleShort"},
        {TextKey::KeyItemDescShort1, "KeyItemDescShort1"},
        {TextKey::KeyItemDescShort2, "KeyItemDescShort2"},
        {TextKey::KeyItemTitleBlind, "KeyItemTitleBlind"},
        {TextKey::KeyItemDescBlind1, "KeyItemDescBlind1"},
        {TextKey::KeyItemDescBlind2, "KeyItemDescBlind2"},
        {TextKey::KeyItemTitleSwitch, "KeyItemTitleSwitch"},
        {TextKey::KeyItemDescSwitch1, "KeyItemDescSwitch1"},
        {TextKey::KeyItemDescSwitch2, "KeyItemDescSwitch2"},
        {TextKey::KeyItemTitleStop, "KeyItemTitleStop"},
        {TextKey::KeyItemDescStop1, "KeyItemDescStop1"},
        {TextKey::KeyItemDescStop2, "KeyItemDescStop2"},
        {TextKey::KeyItemTitleLock, "KeyItemTitleLock"},
        {TextKey::KeyItemDescLock1, "KeyItemDescLock1"},
        {TextKey::KeyItemDescLock2, "KeyItemDescLock2"},

        {TextKey::KeyItemTitleStagePass, "KeyItemTitleStagePass"},
        {TextKey::KeyItemDescStagePass1, "KeyItemDescStagePass1"},
        {TextKey::KeyItemDescStagePass2, "KeyItemDescStagePass2"},
        {TextKey::KeyItemTitleInit, "KeyItemTitleInit"},
        {TextKey::KeyItemDescInit1, "KeyItemDescInit1"},
        {TextKey::KeyItemDescInit2, "KeyItemDescInit2"},
        {TextKey::KeyItemTitleClean, "KeyItemTitleClean"},
        {TextKey::KeyItemDescClean1, "KeyItemDescClean1"},
        {TextKey::KeyItemDescClean2, "KeyItemDescClean2"},
        {TextKey::KeyItemDescClean3, "KeyItemDescClean3"},
        {TextKey::KeyItemTitleBallBomb, "KeyItemTitleBallBomb"},
        {TextKey::KeyItemDescBallBomb1, "KeyItemDescBallBomb1"},
        {TextKey::KeyItemDescBallBomb2, "KeyItemDescBallBomb2"},

        {TextKey::KeyItemTitlePresent, "KeyItemTitlePresent"},
        {TextKey::KeyItemDescPresent1, "KeyItemDescPresent1"},
        {TextKey::KeyItemDescPresent2, "KeyItemDescPresent2"},
        {TextKey::KeyItemTitleShortCut, "KeyItemTitleShortCut"},
        {TextKey::KeyItemDescShortCut1, "KeyItemDescShortCut1"},
        {TextKey::KeyItemDescShortCut2, "KeyItemDescShortCut2"},
        {TextKey::KeyItemTitleBallMiss, "KeyItemTitleBallMiss"},
        {TextKey::KeyItemDescBallMiss1, "KeyItemDescBallMiss1"},
        {TextKey::KeyItemDescBallMiss2, "KeyItemDescBallMiss2"},
        {TextKey::KeyItemTitleItemMiss, "KeyItemTitleItemMiss"},
        {TextKey::KeyItemDescItemMiss1, "KeyItemDescItemMiss1"},
        {TextKey::KeyItemDescItemMiss2, "KeyItemDescItemMiss2"},
        {TextKey::KeyItemTitleBigBall, "KeyItemTitleBigBall"},
        {TextKey::KeyItemDescBigBall1, "KeyItemDescBigBall1"},
        {TextKey::KeyItemTitle2ndBall, "KeyItemTitle2ndBall"},
        {TextKey::KeyItemDesc2ndBall1, "KeyItemDesc2ndBall1"},
        {TextKey::KeyItemDesc2ndBall2, "KeyItemDesc2ndBall2"},
        {TextKey::KeyItemTitleSlowBall, "KeyItemTitleSlowBall"},
        {TextKey::KeyItemDescSlowBall1, "KeyItemDescSlowBall1"},

        {TextKey::KeyItemTitleUfo, "KeyItemTitleUfo"},
        {TextKey::KeyItemDescUfo1, "KeyItemDescUfo1"},
        {TextKey::KeyItemTitleEye, "KeyItemTitleEye"},
        {TextKey::KeyItemDescEye1, "KeyItemDescEye1"},
        {TextKey::KeyItemTitleRyman, "KeyItemTitleRyman"},
        {TextKey::KeyItemDescRyman1, "KeyItemDescRyman1"},
        {TextKey::KeyItemTitleEnd, "KeyItemTitleEnd"},
        {TextKey::KeyItemDescEnd1, "KeyItemDescEnd1"},

        {TextKey::LogStageClear, "LogStageClear"},
        {TextKey::LogGameOver, "LogGameOver"},
        {TextKey::LogGameClear, "LogGameClear"},
        {TextKey::LogGameAbort, "LogGameAbort"},

        {TextKey::LogBossDivider, "LogBossDivider"},
        {TextKey::LogBossStage, "LogBossStage"},
        {TextKey::LogHintNoBomb, "LogHintNoBomb"},
        {TextKey::LogHintNoMachineGun, "LogHintNoMachineGun"},
        {TextKey::LogHintReflectMinus, "LogHintReflectMinus"},

        {TextKey::LogAllClearBonus, "LogAllClearBonus"},
        {TextKey::LogScore500k, "LogScore500k"},
        {TextKey::LogScore1M, "LogScore1M"},
        {TextKey::LogGokiAllClear, "LogGokiAllClear"},
        {TextKey::LogUfoNoKeyItem, "LogUfoNoKeyItem"},
        {TextKey::LogKeyItemSpawned, "LogKeyItemSpawned"},
        {TextKey::LogKeyItemGet, "LogKeyItemGet"},

        {TextKey::LogTimeWarn20, "LogTimeWarn20"},
        {TextKey::LogTimeWarn10, "LogTimeWarn10"},
        {TextKey::LogTimeWarn9, "LogTimeWarn9"},
        {TextKey::LogTimeWarn8, "LogTimeWarn8"},
        {TextKey::LogTimeWarn7, "LogTimeWarn7"},
        {TextKey::LogTimeWarn6, "LogTimeWarn6"},
        {TextKey::LogTimeWarn5, "LogTimeWarn5"},
        {TextKey::LogTimeWarn4, "LogTimeWarn4"},
        {TextKey::LogTimeWarn3, "LogTimeWarn3"},
        {TextKey::LogTimeWarn2, "LogTimeWarn2"},
        {TextKey::LogTimeWarn1, "LogTimeWarn1"},
        {TextKey::LogTimeOver, "LogTimeOver"},
        {TextKey::LogTimeOverTooLong, "LogTimeOverTooLong"},

        {TextKey::LogSightLocked, "LogSightLocked"},
        {TextKey::LogItemReflected, "LogItemReflected"},
        {TextKey::LogBombChain, "LogBombChain"},
        {TextKey::LogBomb, "LogBomb"},
        {TextKey::LogPresentGet, "LogPresentGet"},
        {TextKey::LogBlackBoxBroken, "LogBlackBoxBroken"},
        {TextKey::LogGokiHouseBroken, "LogGokiHouseBroken"},
        {TextKey::LogMarbleHit, "LogMarbleHit"},
        {TextKey::LogBarrierReflect, "LogBarrierReflect"},
        {TextKey::LogOneDamage, "LogOneDamage"},
        {TextKey::LogEndlessBlast, "LogEndlessBlast"},
        {TextKey::LogEndless3, "LogEndless3"},
        {TextKey::LogEndless2, "LogEndless2"},
        {TextKey::LogEndless1, "LogEndless1"},

        {TextKey::LogItemBarrier, "LogItemBarrier"},
        {TextKey::LogItemRecover1, "LogItemRecover1"},
        {TextKey::LogItemRecover3, "LogItemRecover3"},
        {TextKey::LogItemQuick, "LogItemQuick"},
        {TextKey::LogItemLong, "LogItemLong"},
        {TextKey::LogItemMachineGun, "LogItemMachineGun"},
        {TextKey::LogItemDeath, "LogItemDeath"},
        {TextKey::LogItemDamage1, "LogItemDamage1"},
        {TextKey::LogItemDamage3, "LogItemDamage3"},
        {TextKey::LogItemSlow, "LogItemSlow"},
        {TextKey::LogItemShort, "LogItemShort"},
        {TextKey::LogItemBlind, "LogItemBlind"},
        {TextKey::LogItemSwitch, "LogItemSwitch"},
        {TextKey::LogItemStop, "LogItemStop"},
        {TextKey::LogItemLock, "LogItemLock"},

        {TextKey::LogKeyRecover1, "LogKeyRecover1"},
        {TextKey::LogKeyRecover3, "LogKeyRecover3"},
        {TextKey::LogKeyQuick, "LogKeyQuick"},
        {TextKey::LogKeyLong, "LogKeyLong"},
        {TextKey::LogKeyMachineGun, "LogKeyMachineGun"},
        {TextKey::LogKeyReflectDeath, "LogKeyReflectDeath"},
        {TextKey::LogKeyReflectDamage1, "LogKeyReflectDamage1"},
        {TextKey::LogKeyReflectDamage3, "LogKeyReflectDamage3"},
        {TextKey::LogKeyReflectSlow, "LogKeyReflectSlow"},
        {TextKey::LogKeyReflectShort, "LogKeyReflectShort"},
        {TextKey::LogKeyReflectBlind, "LogKeyReflectBlind"},
        {TextKey::LogKeyReflectSwitch, "LogKeyReflectSwitch"},
        {TextKey::LogKeyReflectStop, "LogKeyReflectStop"},
        {TextKey::LogKeyReflectLock, "LogKeyReflectLock"},
        {TextKey::LogKeyStagePass, "LogKeyStagePass"},
        {TextKey::LogKeyStagePassFail, "LogKeyStagePassFail"},
        {TextKey::LogKeyInit, "LogKeyInit"},
        {TextKey::LogKeyClean, "LogKeyClean"},
        {TextKey::LogKeyBallBomb, "LogKeyBallBomb"},
        {TextKey::LogKeyBallMiss, "LogKeyBallMiss"},
        {TextKey::LogKeyItemMiss, "LogKeyItemMiss"},

        {TextKey::KeyConfIntro1, "KeyConfIntro1"},
        {TextKey::KeyConfIntro2, "KeyConfIntro2"},
        {TextKey::KeyConfIntro3, "KeyConfIntro3"},
        {TextKey::KeyConfLabelP1Up, "KeyConfLabelP1Up"},
        {TextKey::KeyConfLabelP1Down, "KeyConfLabelP1Down"},
        {TextKey::KeyConfLabelP1Action, "KeyConfLabelP1Action"},
        {TextKey::KeyConfLabelP2Up, "KeyConfLabelP2Up"},
        {TextKey::KeyConfLabelP2Down, "KeyConfLabelP2Down"},
        {TextKey::KeyConfLabelP2Action, "KeyConfLabelP2Action"},
        {TextKey::KeyConfStatusOk, "KeyConfStatusOk"},
        {TextKey::KeyConfStatusPending, "KeyConfStatusPending"},
        {TextKey::DescKeyConfOk, "DescKeyConfOk"},
        {TextKey::DescKeyConfAgain, "DescKeyConfAgain"},
        {TextKey::DescKeyConfExit, "DescKeyConfExit"},

        {TextKey::DescVsStart, "DescVsStart"},
        {TextKey::DescVsRule, "DescVsRule"},
        {TextKey::DescVsExit, "DescVsExit"},
        {TextKey::DescVsRuleNormal, "DescVsRuleNormal"},
        {TextKey::DescVsRuleSpeed, "DescVsRuleSpeed"},
        {TextKey::DescVsRulePanic, "DescVsRulePanic"},
        {TextKey::DescVsRuleGun, "DescVsRuleGun"},
        {TextKey::DescVsRuleSurvival1, "DescVsRuleSurvival1"},
        {TextKey::DescVsRuleSurvival2, "DescVsRuleSurvival2"},
        {TextKey::LogVsP1Win, "LogVsP1Win"},
        {TextKey::LogVsP2Win, "LogVsP2Win"},
        {TextKey::LogVsDraw, "LogVsDraw"},

        {TextKey::EasterEggMouseCommon, "EasterEggMouseCommon"},
        {TextKey::EasterEggMouseRareLeft, "EasterEggMouseRareLeft"},
        {TextKey::EasterEggMouseRareRight, "EasterEggMouseRareRight"},
        {TextKey::DescVsSetupExit, "DescVsSetupExit"},
        {TextKey::DescVsDifficulty, "DescVsDifficulty"},
        {TextKey::LogVsCpuWin, "LogVsCpuWin"},
    }};

constexpr bool verify_translation_tables_aligned() noexcept {
    for (std::size_t i = 0; i < static_cast<std::size_t>(TextKey::kCount); ++i) {
        const auto expected = static_cast<TextKey>(i);
        if (kEnglishTranslations[i].key != expected || kItalianTranslations[i].key != expected ||
            kTextKeyNames[i].key != expected) {
            return false;
        }
    }
    return true;
}

static_assert(verify_translation_tables_aligned(),
              "Translation tables and TextKey enum must stay strictly aligned");

[[nodiscard]] unsigned char ascii_lower(unsigned char ch) noexcept {
    if (ch >= 'A' && ch <= 'Z') {
        return static_cast<unsigned char>(ch + ('a' - 'A'));
    }
    return ch;
}

[[nodiscard]] bool is_ascii_space(char ch) noexcept {
    const auto uch = static_cast<unsigned char>(ch);
    return uch == ' ' || uch == '\t' || uch == '\r' || uch == '\n';
}

[[nodiscard]] std::string_view trim_ascii(std::string_view sv) noexcept {
    while (!sv.empty() && is_ascii_space(sv.front())) {
        sv.remove_prefix(1);
    }
    while (!sv.empty() && is_ascii_space(sv.back())) {
        sv.remove_suffix(1);
    }
    return sv;
}

[[nodiscard]] bool ascii_iequals(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (ascii_lower(static_cast<unsigned char>(a[i])) !=
            ascii_lower(static_cast<unsigned char>(b[i]))) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::string normalize_language_code(std::string_view raw) {
    const std::string_view trimmed = trim_ascii(raw);
    if (trimmed.size() < 2U || trimmed.size() > 16U) {
        return {};
    }
    std::string out;
    out.reserve(trimmed.size());
    for (const char ch : trimmed) {
        const auto uch = ascii_lower(static_cast<unsigned char>(ch));
        const bool ok =
            (uch >= 'a' && uch <= 'z') || (uch >= '0' && uch <= '9') || uch == '_' || uch == '-';
        if (!ok) {
            return {};
        }
        out.push_back(static_cast<char>(uch));
    }
    return out;
}

[[nodiscard]] std::string_view find_japanese_extra_label(TextKey key) noexcept {
    for (const auto& entry : kJapaneseExtraTranslations) {
        if (entry.key == key) {
            return entry.utf8_text;
        }
    }
    return {};
}

[[nodiscard]] bool is_supported_lang_filename(std::string_view name, std::string& out_code) {
    const std::size_t slash = name.find_last_of("/\\");
    const std::string_view base = (slash == std::string_view::npos) ? name : name.substr(slash + 1U);
    const std::size_t dot = base.find_last_of('.');
    if (dot == std::string_view::npos) {
        return false;
    }
    const std::string_view ext = base.substr(dot);
    if (!ascii_iequals(ext, ".txt") && !ascii_iequals(ext, ".lang")) {
        return false;
    }
    out_code = normalize_language_code(base.substr(0, dot));
    return !out_code.empty();
}

struct PeSection {
    std::uint64_t virtual_start = 0;
    std::uint64_t virtual_span = 0;
    std::uint32_t raw_offset = 0;
    std::uint32_t raw_size = 0;
};

struct PeLayout {
    std::vector<PeSection> sections;
};

[[nodiscard]] std::optional<PeLayout> parse_pe32_sections(std::span<const std::uint8_t> bytes) {
    if (bytes.size() < 0x40U || bytes[0] != 'M' || bytes[1] != 'Z') {
        return std::nullopt;
    }

    const std::uint32_t pe_offset = detail::read_le_u32(bytes, 0x3CU);
    if (pe_offset > bytes.size() || bytes.size() - pe_offset < 24U) {
        return std::nullopt;
    }
    if (bytes[pe_offset] != 'P' || bytes[pe_offset + 1U] != 'E' || bytes[pe_offset + 2U] != 0 ||
        bytes[pe_offset + 3U] != 0) {
        return std::nullopt;
    }

    const std::uint16_t num_sections = detail::read_le_u16(bytes, pe_offset + 6U);
    const std::uint16_t opt_header_size = detail::read_le_u16(bytes, pe_offset + 20U);
    const std::size_t opt_offset = static_cast<std::size_t>(pe_offset) + 24U;
    if (opt_header_size < 32U || opt_offset + opt_header_size > bytes.size()) {
        return std::nullopt;
    }

    const std::uint16_t opt_magic = detail::read_le_u16(bytes, opt_offset);
    if (opt_magic != 0x010BU) {
        return std::nullopt;  // Require PE32 (32-bit x86).
    }

    const std::uint32_t image_base = detail::read_le_u32(bytes, opt_offset + 28U);
    const std::size_t sec_table_offset = opt_offset + opt_header_size;
    const std::size_t needed_bytes = static_cast<std::size_t>(num_sections) * 40U;
    if (sec_table_offset > bytes.size() || bytes.size() - sec_table_offset < needed_bytes) {
        return std::nullopt;
    }

    PeLayout layout;
    layout.sections.reserve(num_sections);
    for (std::uint16_t i = 0; i < num_sections; ++i) {
        const std::size_t entry = sec_table_offset + static_cast<std::size_t>(i) * 40U;
        const std::uint32_t v_size = detail::read_le_u32(bytes, entry + 8U);
        const std::uint32_t v_addr = detail::read_le_u32(bytes, entry + 12U);
        const std::uint32_t raw_size = detail::read_le_u32(bytes, entry + 16U);
        const std::uint32_t raw_ptr = detail::read_le_u32(bytes, entry + 20U);

        const std::uint64_t span = std::max(v_size, raw_size);
        layout.sections.push_back(PeSection{
            static_cast<std::uint64_t>(image_base) + v_addr,
            span,
            raw_ptr,
            raw_size,
        });
    }
    return layout;
}

[[nodiscard]] std::optional<std::string_view> read_cstr_at_va(std::span<const std::uint8_t> bytes,
                                                              const PeLayout& layout,
                                                              std::uint32_t va) noexcept {
    constexpr std::size_t kMaxStringLen = 256U;
    const auto va64 = static_cast<std::uint64_t>(va);
    for (const auto& sec : layout.sections) {
        if (va64 < sec.virtual_start || va64 >= sec.virtual_start + sec.virtual_span) {
            continue;
        }
        const std::uint64_t rel = va64 - sec.virtual_start;
        if (rel >= sec.raw_size) {
            return std::nullopt;
        }
        const std::uint64_t file_off = static_cast<std::uint64_t>(sec.raw_offset) + rel;
        if (file_off >= bytes.size()) {
            return std::nullopt;
        }
        const auto start = static_cast<std::size_t>(file_off);
        const std::size_t max_end = std::min(bytes.size(), start + kMaxStringLen);
        for (std::size_t pos = start; pos < max_end; ++pos) {
            if (bytes[pos] == 0U) {
                return std::string_view(reinterpret_cast<const char*>(bytes.data() + start),
                                        pos - start);
            }
        }
        return std::nullopt;
    }
    return std::nullopt;
}

}  // namespace

std::string_view text_key_name(TextKey key) noexcept {
    const auto idx = static_cast<std::size_t>(key);
    if (idx >= kTextKeyNames.size()) {
        return {};
    }
    return kTextKeyNames[idx].name;
}

std::optional<TextKey> parse_text_key(std::string_view name) noexcept {
    const std::string_view trimmed = trim_ascii(name);
    if (trimmed.empty()) {
        return std::nullopt;
    }
    for (const auto& entry : kTextKeyNames) {
        if (ascii_iequals(entry.name, trimmed)) {
            return entry.key;
        }
    }
    return std::nullopt;
}

void Localization::reset() noexcept {
    language_ = Language::English;
    active_custom_index_ = 0;
    for (auto& entry : ja_overrides_) {
        entry.clear();
    }
    for (auto& table : builtin_overrides_) {
        for (auto& entry : table) {
            entry.clear();
        }
    }
    custom_languages_.clear();
}

void Localization::set_language(Language lang) noexcept {
    if (lang == Language::Custom && custom_languages_.empty()) {
        language_ = Language::English;
        return;
    }
    language_ = lang;
    if (language_ == Language::Custom && active_custom_index_ >= custom_languages_.size()) {
        active_custom_index_ = 0U;
    }
}

std::string_view Localization::language_code() const noexcept {
    switch (language_) {
        case Language::Japanese:
            return "ja";
        case Language::Italian:
            return "it";
        case Language::Custom:
            if (active_custom_index_ < custom_languages_.size()) {
                return custom_languages_[active_custom_index_].code;
            }
            return "en";
        case Language::English:
        default:
            return "en";
    }
}

std::string_view Localization::language_display_name() const noexcept {
    switch (language_) {
        case Language::Japanese:
            return "日本語";
        case Language::Italian:
            return "Italiano";
        case Language::Custom:
            if (active_custom_index_ < custom_languages_.size()) {
                const auto& custom = custom_languages_[active_custom_index_];
                return custom.display_name.empty() ? std::string_view(custom.code)
                                                   : std::string_view(custom.display_name);
            }
            return "English";
        case Language::English:
        default:
            return "English";
    }
}

bool Localization::set_language_by_code(std::string_view code) noexcept {
    const std::string_view trimmed = trim_ascii(code);
    if (ascii_iequals(trimmed, "en") || ascii_iequals(trimmed, "english")) {
        language_ = Language::English;
        return true;
    }
    if (ascii_iequals(trimmed, "ja") || ascii_iequals(trimmed, "jp") ||
        ascii_iequals(trimmed, "japanese")) {
        language_ = Language::Japanese;
        return true;
    }
    if (ascii_iequals(trimmed, "it") || ascii_iequals(trimmed, "italian") ||
        ascii_iequals(trimmed, "italiano")) {
        language_ = Language::Italian;
        return true;
    }
    for (std::size_t i = 0; i < custom_languages_.size(); ++i) {
        if (ascii_iequals(custom_languages_[i].code, trimmed)) {
            language_ = Language::Custom;
            active_custom_index_ = i;
            return true;
        }
    }
    return false;
}

void Localization::cycle_language(int delta) noexcept {
    const std::size_t total = available_language_count();
    if (total == 0U) {
        return;
    }

    std::size_t cur_slot = 0U;
    if (language_ == Language::Japanese) {
        cur_slot = 1U;
    } else if (language_ == Language::Italian) {
        cur_slot = 2U;
    } else if (language_ == Language::Custom && active_custom_index_ < custom_languages_.size()) {
        cur_slot = 3U + active_custom_index_;
    }

    const int itotal = static_cast<int>(total);
    const int step = delta >= 0 ? 1 : -1;
    const int next_slot = ((static_cast<int>(cur_slot) + step) % itotal + itotal) % itotal;

    if (next_slot == 0) {
        language_ = Language::English;
    } else if (next_slot == 1) {
        language_ = Language::Japanese;
    } else if (next_slot == 2) {
        language_ = Language::Italian;
    } else {
        language_ = Language::Custom;
        active_custom_index_ = static_cast<std::size_t>(next_slot - 3);
    }
}

Language Localization::toggle_language() noexcept {
    cycle_language(+1);
    return language_;
}

std::size_t Localization::load_original_japanese_from_bytes(std::span<const std::uint8_t> pe_bytes,
                                                            const ShiftJisDecoder& decoder) {
    for (auto& entry : ja_overrides_) {
        entry.clear();
    }

    const auto layout = parse_pe32_sections(pe_bytes);
    if (!layout.has_value()) {
        return 0;
    }

    std::size_t loaded = 0;
    for (const auto& ref : kOriginalJaStringRefs) {
        const auto raw = read_cstr_at_va(pe_bytes, *layout, ref.virtual_address);
        if (!raw.has_value() || raw->empty()) {
            continue;
        }
        const auto idx = static_cast<std::size_t>(ref.key);
        if (idx >= ja_overrides_.size()) {
            continue;
        }
        ja_overrides_[idx] = decoder ? decoder(*raw) : decode_shift_jis_to_utf8(*raw);
        if (!ja_overrides_[idx].empty()) {
            ++loaded;
        }
    }
    return loaded;
}

std::size_t Localization::load_original_japanese_from_file(const std::filesystem::path& exe_path,
                                                           const ShiftJisDecoder& decoder) {
    auto bytes = detail::read_binary_file(exe_path, "SmashSet executable");
    if (!bytes.ok()) {
        return 0;
    }
    return load_original_japanese_from_bytes(bytes.value(), decoder);
}

bool Localization::load_external_language_from_text(std::string_view code,
                                                    std::string_view utf8_text) {
    const std::string normalized_code = normalize_language_code(code);
    if (normalized_code.empty()) {
        return false;
    }

    if (utf8_text.size() >= 3U && static_cast<unsigned char>(utf8_text[0]) == 0xEFU &&
        static_cast<unsigned char>(utf8_text[1]) == 0xBBU &&
        static_cast<unsigned char>(utf8_text[2]) == 0xBFU) {
        utf8_text.remove_prefix(3U);
    }

    std::array<std::string, static_cast<std::size_t>(TextKey::kCount)> parsed_entries;
    std::string display_name;
    bool has_any_entry = false;

    std::size_t pos = 0;
    while (pos <= utf8_text.size()) {
        const std::size_t nl = utf8_text.find('\n', pos);
        std::string_view line =
            nl == std::string_view::npos ? utf8_text.substr(pos) : utf8_text.substr(pos, nl - pos);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1U);
        }
        const std::string_view trimmed = trim_ascii(line);
        if (!trimmed.empty() && trimmed.front() != '#' && trimmed.front() != ';') {
            const std::size_t eq = line.find('=');
            if (eq != std::string_view::npos) {
                const std::string_view key_sv = trim_ascii(line.substr(0, eq));
                const std::string_view val_sv = line.substr(eq + 1U);
                if (ascii_iequals(key_sv, "@name")) {
                    display_name = std::string(trim_ascii(val_sv));
                    has_any_entry = true;
                } else if (const auto parsed_key = parse_text_key(key_sv); parsed_key.has_value()) {
                    parsed_entries[static_cast<std::size_t>(*parsed_key)] = std::string(val_sv);
                    has_any_entry = true;
                }
            }
        }
        if (nl == std::string_view::npos) {
            break;
        }
        pos = nl + 1U;
    }

    if (!has_any_entry) {
        return false;
    }

    std::optional<std::size_t> builtin_idx;
    if (normalized_code == "en") {
        builtin_idx = 0U;
    } else if (normalized_code == "ja" || normalized_code == "jp") {
        builtin_idx = 1U;
    } else if (normalized_code == "it") {
        builtin_idx = 2U;
    }

    if (builtin_idx.has_value()) {
        auto& dst = builtin_overrides_[*builtin_idx];
        for (std::size_t i = 0; i < dst.size(); ++i) {
            if (!parsed_entries[i].empty()) {
                dst[i] = std::move(parsed_entries[i]);
            }
        }
        return true;
    }

    for (auto& existing : custom_languages_) {
        if (existing.code == normalized_code) {
            if (!display_name.empty()) {
                existing.display_name = std::move(display_name);
            }
            for (std::size_t i = 0; i < existing.overrides.size(); ++i) {
                if (!parsed_entries[i].empty()) {
                    existing.overrides[i] = std::move(parsed_entries[i]);
                }
            }
            return true;
        }
    }

    CustomLanguage custom;
    custom.code = normalized_code;
    custom.display_name = display_name.empty() ? normalized_code : std::move(display_name);
    custom.overrides = std::move(parsed_entries);
    custom_languages_.push_back(std::move(custom));
    return true;
}

std::size_t Localization::load_external_languages_from_directory(
    const std::filesystem::path& lang_dir) {
    std::error_code ec;
    if (lang_dir.empty() || !std::filesystem::is_directory(lang_dir, ec)) {
        return 0;
    }

    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(lang_dir, ec)) {
        if (ec) {
            break;
        }
        if (entry.is_regular_file(ec)) {
            files.push_back(entry.path());
        }
    }
    std::sort(files.begin(), files.end());

    std::size_t loaded = 0;
    for (const auto& path : files) {
        std::string code;
        if (!is_supported_lang_filename(path.filename().string(), code)) {
            continue;
        }
        const auto bytes = detail::read_binary_file(path, "language translation");
        if (!bytes.ok() || bytes.value().empty()) {
            continue;
        }
        const std::string_view text(reinterpret_cast<const char*>(bytes.value().data()),
                                    bytes.value().size());
        if (load_external_language_from_text(code, text)) {
            ++loaded;
        }
    }
    return loaded;
}

std::size_t Localization::load_external_languages_from_source(const IAssetSource& source) {
    std::vector<std::string> files = source.list_files("Lang");
    std::sort(files.begin(), files.end());

    std::size_t loaded = 0;
    for (const auto& rel : files) {
        std::string code;
        if (!is_supported_lang_filename(rel, code)) {
            continue;
        }
        const auto bytes = source.read_bytes(rel);
        if (!bytes.ok() || bytes.value().empty()) {
            continue;
        }
        const std::string_view text(reinterpret_cast<const char*>(bytes.value().data()),
                                    bytes.value().size());
        if (load_external_language_from_text(code, text)) {
            ++loaded;
        }
    }
    return loaded;
}

std::size_t Localization::original_japanese_count() const noexcept {
    std::size_t count = 0;
    for (const auto& entry : ja_overrides_) {
        if (!entry.empty()) {
            ++count;
        }
    }
    return count;
}

std::string_view Localization::get(TextKey key) const noexcept {
    if (language_ == Language::Custom && active_custom_index_ < custom_languages_.size()) {
        const auto idx = static_cast<std::size_t>(key);
        if (idx < static_cast<std::size_t>(TextKey::kCount)) {
            const auto& text = custom_languages_[active_custom_index_].overrides[idx];
            if (!text.empty()) {
                return text;
            }
        }
        return get(Language::English, key);
    }
    return get(language_, key);
}

std::string_view Localization::get(Language lang, TextKey key) const noexcept {
    const auto idx = static_cast<std::size_t>(key);
    if (idx >= static_cast<std::size_t>(TextKey::kCount)) {
        return {};
    }

    if (lang == Language::Custom && active_custom_index_ < custom_languages_.size()) {
        const auto& text = custom_languages_[active_custom_index_].overrides[idx];
        if (!text.empty()) {
            return text;
        }
        lang = Language::English;
    }

    if (lang == Language::Japanese) {
        if (!builtin_overrides_[1U][idx].empty()) {
            return builtin_overrides_[1U][idx];
        }
        if (!ja_overrides_[idx].empty()) {
            return ja_overrides_[idx];
        }
        if (const std::string_view extra = find_japanese_extra_label(key); !extra.empty()) {
            return extra;
        }
        return kEnglishTranslations[idx].utf8_text;
    }

    if (lang == Language::Italian) {
        if (!builtin_overrides_[2U][idx].empty()) {
            return builtin_overrides_[2U][idx];
        }
        return kItalianTranslations[idx].utf8_text;
    }

    if (!builtin_overrides_[0U][idx].empty()) {
        return builtin_overrides_[0U][idx];
    }
    return kEnglishTranslations[idx].utf8_text;
}

std::string Localization::format_stat(TextKey key, std::int32_t value) const {
    const std::string_view tmpl = get(key);
    if (const std::size_t pos8 = tmpl.find("%8d"); pos8 != std::string_view::npos) {
        char num[32]{};
        std::snprintf(num, sizeof(num), "%8d", value);
        std::string out(tmpl);
        out.replace(pos8, 3U, num);
        return out;
    }
    if (const std::size_t pos = tmpl.find("%d"); pos != std::string_view::npos) {
        char num[32]{};
        std::snprintf(num, sizeof(num), "%d", value);
        std::string out(tmpl);
        out.replace(pos, 2U, num);
        return out;
    }
    return std::string(tmpl);
}

}  // namespace smashset
