#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <stdexcept>

#include <gtest/gtest.h>

#include "tinydb/storage/slotted_page.hpp"

using tinydb::storage::Page;
using tinydb::storage::SlottedPage;

namespace
{

std::vector<std::byte> makeRecord(const std::string& text)
{
    std::vector<std::byte> record;

    for (const char c : text)
    {
        record.push_back(static_cast<std::byte>(c));
    }

    return record;
}

std::string recordToString(std::span<const std::byte> record)
{
    std::string text;

    for (const std::byte b : record)
    {
        text.push_back(static_cast<char>(b));
    }

    return text;
}

} // namespace

TEST(SlottedPageTest, InitializesAsEmptyPage)
{
    Page page;
    SlottedPage slottedPage(page);

    slottedPage.initialize();

    EXPECT_EQ(slottedPage.numSlots(), std::uint16_t{0});
    EXPECT_EQ(
        slottedPage.freeSpace(),
        Page::kPageSize - SlottedPage::kHeaderSize
    );
}

TEST(SlottedPageTest, InsertsAndReadsRecord)
{
    Page page;
    SlottedPage slottedPage(page);
    slottedPage.initialize();

    const auto slotId =
        slottedPage.insertRecord(makeRecord("ola"));

    ASSERT_TRUE(slotId.has_value());
    EXPECT_EQ(*slotId, std::uint16_t{0});
    EXPECT_EQ(slottedPage.numSlots(), std::uint16_t{1});

    const auto record = slottedPage.getRecord(*slotId);

    ASSERT_TRUE(record.has_value());
    EXPECT_EQ(recordToString(*record), "ola");

    EXPECT_EQ(
        slottedPage.freeSpace(),
        Page::kPageSize - SlottedPage::kHeaderSize -
            SlottedPage::kSlotSize - 3
    );
}

TEST(SlottedPageTest, InsertsMultipleRecords)
{
    Page page;
    SlottedPage slottedPage(page);
    slottedPage.initialize();

    const auto slot0 =
        slottedPage.insertRecord(makeRecord("primeiro"));
    const auto slot1 =
        slottedPage.insertRecord(makeRecord("segundo registro"));
    const auto slot2 =
        slottedPage.insertRecord(makeRecord("3o"));

    ASSERT_TRUE(slot0.has_value());
    ASSERT_TRUE(slot1.has_value());
    ASSERT_TRUE(slot2.has_value());

    EXPECT_EQ(
        recordToString(*slottedPage.getRecord(*slot0)),
        "primeiro"
    );
    EXPECT_EQ(
        recordToString(*slottedPage.getRecord(*slot1)),
        "segundo registro"
    );
    EXPECT_EQ(
        recordToString(*slottedPage.getRecord(*slot2)),
        "3o"
    );
}

TEST(SlottedPageTest, DeletesAndReusesSlot)
{
    Page page;
    SlottedPage slottedPage(page);
    slottedPage.initialize();

    const auto slot0 =
        slottedPage.insertRecord(makeRecord("apagar"));
    const auto slot1 =
        slottedPage.insertRecord(makeRecord("manter"));

    ASSERT_TRUE(slot0.has_value());
    ASSERT_TRUE(slot1.has_value());

    EXPECT_TRUE(slottedPage.deleteRecord(*slot0));
    EXPECT_FALSE(slottedPage.deleteRecord(*slot0));
    EXPECT_FALSE(slottedPage.getRecord(*slot0).has_value());

    const auto slotNovo =
        slottedPage.insertRecord(makeRecord("novo"));

    ASSERT_TRUE(slotNovo.has_value());
    EXPECT_EQ(*slotNovo, *slot0);
    EXPECT_EQ(slottedPage.numSlots(), std::uint16_t{2});
    EXPECT_EQ(
        recordToString(*slottedPage.getRecord(*slotNovo)),
        "novo"
    );
    EXPECT_EQ(
        recordToString(*slottedPage.getRecord(*slot1)),
        "manter"
    );
}

TEST(SlottedPageTest, ReturnsNulloptWhenPageIsFull)
{
    Page page;
    SlottedPage slottedPage(page);
    slottedPage.initialize();

    const std::size_t maxRecordSize =
        slottedPage.freeSpace() - SlottedPage::kSlotSize;

    const std::vector<std::byte> bigRecord(
        maxRecordSize,
        std::byte{0xAB}
    );

    const auto slotId = slottedPage.insertRecord(bigRecord);

    ASSERT_TRUE(slotId.has_value());
    EXPECT_EQ(slottedPage.freeSpace(), std::size_t{0});

    EXPECT_FALSE(
        slottedPage.insertRecord(makeRecord("x")).has_value()
    );
}

TEST(SlottedPageTest, ThrowsWhenPageIsNotInitialized)
{
    Page page;
    SlottedPage slottedPage(page);

    EXPECT_THROW(
        (void)slottedPage.numSlots(),
        std::runtime_error
    );
    EXPECT_THROW(
        slottedPage.insertRecord(makeRecord("ola")),
        std::runtime_error
    );
}