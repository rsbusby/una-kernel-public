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

    EXPECT_EQ(appFor(kBack, cfg), 0xA19C2A7E4F8B6D31ULL);
    EXPECT_EQ(appFor(kDown | kSelect, cfg), 0xA1D74A3F0CFF98D3ULL);
    EXPECT_EQ(appFor(kUp | kSelect, cfg), 0u);
}

TEST(HeldButtonsAppFor, EachCombinationPicksItsOwnSlot)
{
    WatchSettingsLocal::HeldButtons cfg;
    cfg.back = 1;
    cfg.downSelect = 2;
    cfg.upSelect = 3;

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

    // A single button other than Back, and nothing held.
    EXPECT_EQ(appFor(0, cfg), 0u);
    EXPECT_EQ(appFor(kUp, cfg), 0u);
    EXPECT_EQ(appFor(kSelect, cfg), 0u);
    EXPECT_EQ(appFor(kDown, cfg), 0u);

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

    EXPECT_EQ(appFor(kBack, cfg), 0u);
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

} // namespace
