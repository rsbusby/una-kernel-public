/**
 ******************************************************************************
 * @file    HeldButtons_test.cpp
 * @brief   Host tests for the held-button helpers: which app a combination of
 *          held buttons is bound to, and reading and writing app IDs.
 ******************************************************************************
 */

#include <gtest/gtest.h>

#include "HeldButtons.hpp"

#include <cstring>

namespace {

using namespace HeldButtons;

TEST(HeldButtonsAppFor, DefaultsMatchTheShippedBindings)
{
    const WatchSettingsLocal::HeldButtons cfg {};

    // Down alone keeps its long-standing job: the media controls.
    EXPECT_EQ(appFor(kDown, cfg), WatchSettingsLocal::HeldButtons::kMusicControl);
    EXPECT_EQ(appFor(kBack, cfg), 0xA19C2A7E4F8B6D31ULL);
    EXPECT_EQ(appFor(kDown | kSelect, cfg), 0xA1D74A3F0CFF98D3ULL);
    EXPECT_EQ(appFor(kUp | kSelect, cfg), 0u);
}

TEST(HeldButtonsAppFor, EachCombinationPicksItsOwnSlot)
{
    WatchSettingsLocal::HeldButtons cfg;
    cfg.down = 4;
    cfg.back = 1;
    cfg.downSelect = 2;
    cfg.upSelect = 3;

    EXPECT_EQ(appFor(kDownMask, cfg), 4u);
    EXPECT_EQ(appFor(kBackMask, cfg), 1u);
    EXPECT_EQ(appFor(kDownSelectMask, cfg), 2u);
    EXPECT_EQ(appFor(kUpSelectMask, cfg), 3u);
}

TEST(HeldButtonsAppFor, OnlyAnExactCombinationMatches)
{
    WatchSettingsLocal::HeldButtons cfg;
    cfg.back = 1;
    cfg.downSelect = 2;
    cfg.upSelect = 3;

    cfg.down = 4;

    // A single button other than Back and Down, and nothing held.
    EXPECT_EQ(appFor(0, cfg), 0u);
    EXPECT_EQ(appFor(kUp, cfg), 0u);
    EXPECT_EQ(appFor(kSelect, cfg), 0u);

    // A bound combination with one more button down is a different one.
    EXPECT_EQ(appFor(kBack | kSelect, cfg), 0u);
    EXPECT_EQ(appFor(kBack | kDown, cfg), 0u);
    EXPECT_EQ(appFor(kDown | kSelect | kBack, cfg), 0u);
    EXPECT_EQ(appFor(kUp | kDown | kSelect, cfg), 0u);

    // Pairs nobody bound.
    EXPECT_EQ(appFor(kUp | kDown, cfg), 0u);
    EXPECT_EQ(appFor(kUp | kBack, cfg), 0u);
    EXPECT_EQ(appFor(kUp | kDown | kSelect | kBack, cfg), 0u);
}

TEST(HeldButtonsAppFor, ASlotSetToNothingBindsNothing)
{
    WatchSettingsLocal::HeldButtons cfg;
    cfg.back = 0;
    cfg.down = 0;

    EXPECT_EQ(appFor(kBack, cfg), 0u);
    EXPECT_EQ(appFor(kDown, cfg), 0u);
}

TEST(HeldButtonsParseId, ReadsHexInEitherCase)
{
    uint64_t id = 0;

    ASSERT_TRUE(parseId("A19C2A7E4F8B6D31", id));
    EXPECT_EQ(id, 0xA19C2A7E4F8B6D31ULL);

    ASSERT_TRUE(parseId("a19c2a7e4f8b6d31", id));
    EXPECT_EQ(id, 0xA19C2A7E4F8B6D31ULL);
}

TEST(HeldButtonsParseId, KeepsAll64Bits)
{
    uint64_t id = 0;

    ASSERT_TRUE(parseId("FFFFFFFFFFFFFFFF", id));
    EXPECT_EQ(id, 0xFFFFFFFFFFFFFFFFULL);

    ASSERT_TRUE(parseId("8000000000000001", id));
    EXPECT_EQ(id, 0x8000000000000001ULL);
}

TEST(HeldButtonsParseId, ShortIdsAreAcceptedAsNumbers)
{
    uint64_t id = 0;

    ASSERT_TRUE(parseId("1F", id));
    EXPECT_EQ(id, 0x1Fu);
}

TEST(HeldButtonsParseId, EmptyMeansNone)
{
    uint64_t id = 99;

    ASSERT_TRUE(parseId("", id));
    EXPECT_EQ(id, 0u);
}

TEST(HeldButtonsParseId, RefusesWhatIsNotAnIdAndLeavesTheResultAlone)
{
    uint64_t id = 99;

    EXPECT_FALSE(parseId("A19C2A7E4F8B6D31A", id));     // 17 digits
    EXPECT_FALSE(parseId("A19C2A7E4F8B6D3G", id));      // not hex
    EXPECT_FALSE(parseId("0xA19C", id));                // prefix
    EXPECT_FALSE(parseId(" A19C", id));                 // space
    EXPECT_FALSE(parseId("-1", id));                    // sign
    EXPECT_EQ(id, 99u);
}

TEST(HeldButtonsParseBinding, MusicIsOnlyForTheDownSlot)
{
    uint64_t out = 99;

    ASSERT_TRUE(parseBinding("music", true, out));
    EXPECT_EQ(out, WatchSettingsLocal::HeldButtons::kMusicControl);

    out = 99;
    EXPECT_FALSE(parseBinding("music", false, out));
    EXPECT_EQ(out, 99u);

    // Not spelled any other way, and not mistaken for an app.
    EXPECT_FALSE(parseBinding("Music", true, out));
    EXPECT_FALSE(parseBinding("1", true, out));
    EXPECT_FALSE(parseBinding("0000000000000001", true, out));
    EXPECT_EQ(out, 99u);
}

TEST(HeldButtonsParseBinding, IdsAndNothingStillParse)
{
    uint64_t out = 99;

    ASSERT_TRUE(parseBinding("A19C2A7E4F8B6D31", false, out));
    EXPECT_EQ(out, 0xA19C2A7E4F8B6D31ULL);

    ASSERT_TRUE(parseBinding("", true, out));
    EXPECT_EQ(out, 0u);
}

TEST(HeldButtonsFormatBinding, WritesMusicAnIdOrNothing)
{
    char text[kIdDigits + 1];

    formatBinding(WatchSettingsLocal::HeldButtons::kMusicControl, text);
    EXPECT_STREQ(text, "music");

    formatBinding(0xA19C2A7E4F8B6D31ULL, text);
    EXPECT_STREQ(text, "A19C2A7E4F8B6D31");

    formatBinding(0, text);
    EXPECT_STREQ(text, "");
}

TEST(HeldButtonsFormatBinding, RoundTripsThroughParse)
{
    const uint64_t bindings[] = { 0, WatchSettingsLocal::HeldButtons::kMusicControl,
                                  0xA19C2A7E4F8B6D31ULL, 0xFFFFFFFFFFFFFFFFULL };

    for (uint64_t original : bindings) {
        char text[kIdDigits + 1];
        formatBinding(original, text);

        uint64_t back = 99;
        ASSERT_TRUE(parseBinding(text, true, back)) << text;
        EXPECT_EQ(back, original);
    }
}

TEST(HeldButtonsFormatId, WritesSixteenUpperCaseDigits)
{
    char digits[kIdDigits + 1];

    formatId(0xA19C2A7E4F8B6D31ULL, digits);
    EXPECT_STREQ(digits, "A19C2A7E4F8B6D31");

    formatId(0xFFFFFFFFFFFFFFFFULL, digits);
    EXPECT_STREQ(digits, "FFFFFFFFFFFFFFFF");

    formatId(1, digits);
    EXPECT_STREQ(digits, "0000000000000001");
}

TEST(HeldButtonsFormatId, ZeroIsEmpty)
{
    char digits[kIdDigits + 1];
    std::memset(digits, 'x', sizeof(digits));

    formatId(0, digits);
    EXPECT_STREQ(digits, "");
}

TEST(HeldButtonsFormatId, RoundTripsThroughParse)
{
    const uint64_t ids[] = { 1, 0xA19C2A7E4F8B6D31ULL, 0xA1D74A3F0CFF98D3ULL,
                             0x8000000000000000ULL, 0xFFFFFFFFFFFFFFFFULL };

    for (uint64_t original : ids) {
        char digits[kIdDigits + 1];
        formatId(original, digits);

        uint64_t back = 0;
        ASSERT_TRUE(parseId(digits, back));
        EXPECT_EQ(back, original);
    }
}

TEST(HiddenApps, NothingIsHiddenByDefault)
{
    const WatchSettingsLocal::HiddenApps hidden;
    EXPECT_FALSE(hidden.contains(0xA12E9F4C8B7D3A65ULL));
    EXPECT_FALSE(hidden.contains(0));
}

TEST(HiddenApps, FindsOnlyTheListedIds)
{
    WatchSettingsLocal::HiddenApps hidden;
    hidden.ids[0] = 0xA12E9F4C8B7D3A65ULL;
    hidden.ids[7] = 0xA1F3C92B7E4D8A10ULL;     // the last slot counts too

    EXPECT_TRUE(hidden.contains(0xA12E9F4C8B7D3A65ULL));
    EXPECT_TRUE(hidden.contains(0xA1F3C92B7E4D8A10ULL));
    EXPECT_FALSE(hidden.contains(0xA1B7D4E29C8F105AULL));
    EXPECT_FALSE(hidden.contains(0));           // an empty slot hides no app
}

TEST(HiddenApps, SettingsDifferWhenTheListDoes)
{
    WatchSettingsLocal a;
    WatchSettingsLocal b;
    EXPECT_TRUE(a == b);
    b.hiddenApps.ids[0] = 0xA12E9F4C8B7D3A65ULL;
    EXPECT_TRUE(a != b);
}

} // namespace

TEST(HeldButtonsUp, UpAloneHasItsOwnSlot)
{
    WatchSettingsLocal::HeldButtons cfg;
    EXPECT_EQ(appFor(kUpMask, cfg), 0u);        // unset: nothing, so a click opens the menu as before

    cfg.up = WatchSettingsLocal::HeldButtons::kMenu;
    EXPECT_EQ(appFor(kUpMask, cfg), WatchSettingsLocal::HeldButtons::kMenu);
    EXPECT_EQ(appFor(kUp | kSelect, cfg), 0u);  // a chord with Up is not Up alone
}

TEST(HeldButtonsUp, MenuIsOnlyAcceptedWhereAllowed)
{
    uint64_t out = 99;
    EXPECT_FALSE(parseBinding("menu", false, out));
    EXPECT_EQ(out, 99u);

    EXPECT_TRUE(parseBinding("menu", false, out, true));
    EXPECT_EQ(out, WatchSettingsLocal::HeldButtons::kMenu);

    // The reserved value is not an app ID and cannot be spelled as one.
    out = 99;
    EXPECT_FALSE(parseBinding("2", false, out, true));
    EXPECT_FALSE(parseBinding("0000000000000002", false, out, true));
    EXPECT_EQ(out, 99u);
}

TEST(HeldButtonsUp, MenuRoundTripsThroughFormat)
{
    char digits[kIdDigits + 1];
    formatBinding(WatchSettingsLocal::HeldButtons::kMenu, digits);
    EXPECT_STREQ(digits, "menu");

    uint64_t out = 0;
    EXPECT_TRUE(parseBinding(digits, false, out, true));
    EXPECT_EQ(out, WatchSettingsLocal::HeldButtons::kMenu);
}

TEST(HeldButtonsUp, SettingsDifferWhenUpDoes)
{
    WatchSettingsLocal a, b;
    EXPECT_TRUE(a == b);
    b.heldButtons.up = WatchSettingsLocal::HeldButtons::kMenu;
    EXPECT_TRUE(a != b);
}

namespace {

TEST(HeldButtonsDoubleTap, WithinTheWindowCounts)
{
    EXPECT_TRUE(isDoubleTap(1000, 1200));
    EXPECT_TRUE(isDoubleTap(1000, 1000 + kDoubleTapMs));
    EXPECT_FALSE(isDoubleTap(1000, 1000 + kDoubleTapMs + 1));
}

TEST(HeldButtonsDoubleTap, HoldsAcrossTheClockWrap)
{
    EXPECT_TRUE(isDoubleTap(0xFFFFFF00u, 0x00000040u));
    EXPECT_FALSE(isDoubleTap(0xFFFFFC00u, 0x00000400u));
}

TEST(HeldButtonsDoubleTap, IsOffByDefault)
{
    const WatchSettingsLocal::HeldButtons cfg {};
    EXPECT_EQ(cfg.upDouble, 0u);
}

} // namespace
