#pragma once

#include <cstdint>

namespace smashset {

enum class Language : std::uint8_t {
    English = 0,
    Japanese = 1,
};

/// Logical UI text keys decoupled from literal strings and PE addresses.
enum class TextKey : std::uint16_t {
    TitleSimpleHeader = 0,
    TitleVersion,
    HintMove,
    HintSelect,
    HintBack,
    HintLangToggle,

    DescTitlePlay,
    DescTitleVs,
    DescTitleKeyConf,
    DescTitleOption,
    DescTitleExit,

    DescTrialCleared,
    DescTrialDefault,
    DescSpeedCleared,
    DescSpeedDefault,
    DescSpeedLocked1,
    DescSpeedLocked2,
    DescPanicCleared,
    DescPanicDefault,
    DescPanicLocked1,
    DescPanicLocked2,
    DescGunCleared,
    DescGunDefault,
    DescGunLocked1,
    DescGunLocked2,
    DescKeyItem,
    DescPlayExit,

    StatMaxStage,
    StatMaxScore,
    StatMaxSpeed,
    StatClearBadge,

    NoticeVsStub,
    NoticeKeyConfStub,
    NoticeOptionStub,
    NoticeTrialStub,
    NoticeSpeedStub,
    NoticePanicStub,
    NoticeGunStub,
    NoticeKeyItemStub,

    kCount,
};

}  // namespace smashset
