#pragma once

#include <array>

#include "translations/text_keys.hpp"
#include "translations/translations_en.hpp"

namespace smashset {

/// Non-original Japanese UI labels authored exclusively for SmashSet Forever engine additions
/// (kept cleanly separate from copyrighted original strings in SmashSet.exe).
inline constexpr std::array<TranslationEntry, 24U> kJapaneseExtraTranslations{{
    {TextKey::HintLangToggle, "言語切替: F2"},
    {TextKey::NoticeDebugUnlocked, "[DEBUG] 全モード・キーアイテム解放 (セーブ無効)"},
    {TextKey::NoticeInfiniteItemsEnabled, "[CHEAT] キーアイテム回数無限有効"},
    {TextKey::OptionLabelFullscreen, "フルスクリーン"},
    {TextKey::OptionFullscreenOn, "[  ON  ]   OFF "},
    {TextKey::OptionFullscreenOff, "   ON   [ OFF ]"},
    {TextKey::DescOptionFullscreen0, "画面表示モードを切り替えます："},
    {TextKey::DescOptionFullscreen1, "ON  : 全画面表示 (カーソル非表示)"},
    {TextKey::DescOptionFullscreen2, "OFF : ウィンドウ表示 (640x480)"},
    {TextKey::OptionFullscreenUnavailable, "     N/A"},
    {TextKey::DescOptionFullscreenUnavailable0, "この環境では使用できません："},
    {TextKey::DescOptionFullscreenUnavailable1, "全画面表示はゲーム外で設定します"},
    {TextKey::DescOptionFullscreenUnavailable2, "(Web: Fullscreen ボタン)"},
    {TextKey::OptionHintBackBackspace, "戻る: BACKSPACE"},
    {TextKey::OptionLabelBack, "戻る"},
    {TextKey::DescOptionBack0, "タイトルメニューに戻ります。"},
    {TextKey::DescOptionBack1, "BACKSPACE キーと同じです。"},
    {TextKey::DescOptionBack2, "設定は自動で保存されます。"},
    {TextKey::KeyConfIntroBackspace, "(メニューに戻る: BACKSPACE)"},
    {TextKey::KeyItemHintSaveBackspace, "セーブして終了: BACKSPACE"},
    {TextKey::OptionLabelLanguage, "言語"},
    {TextKey::DescOptionLanguage0, "表示言語を切り替えます："},
    {TextKey::DescOptionLanguage1, "英語・日本語・イタリア語や"},
    {TextKey::DescOptionLanguage2, "外部 Lang/ ファイルを順に表示"},
}};

}  // namespace smashset
