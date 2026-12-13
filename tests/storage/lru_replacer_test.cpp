#include <cstddef>

#include <gtest/gtest.h>

#include "tinydb/storage/lru_replacer.hpp"

using tinydb::storage::LruReplacer;

TEST(LruReplacerTest, VictimReturnsLeastRecentlyUsed)
{
    LruReplacer replacer(3);

    replacer.unpin(0);
    replacer.unpin(1);
    replacer.unpin(2);

    std::size_t frameId = 0;

    ASSERT_TRUE(replacer.victim(frameId));
    EXPECT_EQ(frameId, std::size_t{0});

    ASSERT_TRUE(replacer.victim(frameId));
    EXPECT_EQ(frameId, std::size_t{1});

    ASSERT_TRUE(replacer.victim(frameId));
    EXPECT_EQ(frameId, std::size_t{2});

    EXPECT_FALSE(replacer.victim(frameId));
}

TEST(LruReplacerTest, UnpinAgainRefreshesRecency)
{
    LruReplacer replacer(3);

    replacer.unpin(0);
    replacer.unpin(1);
    replacer.unpin(2);

    // O frame 0 foi usado de novo: deixa de ser a próxima vítima.
    replacer.unpin(0);

    std::size_t frameId = 0;

    ASSERT_TRUE(replacer.victim(frameId));
    EXPECT_EQ(frameId, std::size_t{1});
}

TEST(LruReplacerTest, PinRemovesFrameFromEvictable)
{
    LruReplacer replacer(2);

    replacer.unpin(0);
    replacer.unpin(1);

    // O frame 0 voltou a ser usado: não pode ser despejado.
    replacer.pin(0);

    std::size_t frameId = 0;

    ASSERT_TRUE(replacer.victim(frameId));
    EXPECT_EQ(frameId, std::size_t{1});

    EXPECT_FALSE(replacer.victim(frameId));
    EXPECT_EQ(replacer.size(), std::size_t{0});
}

TEST(LruReplacerTest, RespectsCapacity)
{
    LruReplacer replacer(2);

    replacer.unpin(0);
    replacer.unpin(1);
    replacer.unpin(2);

    EXPECT_EQ(replacer.size(), std::size_t{2});
}