#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "tinydb/storage/buffer_pool_manager.hpp"
#include "tinydb/storage/disk_manager.hpp"
#include "tinydb/storage/heap_file.hpp"

using tinydb::storage::BufferPoolManager;
using tinydb::storage::DiskManager;
using tinydb::storage::HeapFile;
using tinydb::storage::RecordId;

namespace
{

std::filesystem::path tempFilePath(const char* fileName)
{
    const auto filePath =
        std::filesystem::temp_directory_path() / fileName;

    std::filesystem::remove(filePath);

    return filePath;
}

std::vector<std::byte> makeRecord(const std::string& text)
{
    std::vector<std::byte> record;

    for (const char c : text)
    {
        record.push_back(static_cast<std::byte>(c));
    }

    return record;
}

std::string recordToString(
    const std::vector<std::byte>& record
)
{
    std::string text;

    for (const std::byte b : record)
    {
        text.push_back(static_cast<char>(b));
    }

    return text;
}

} // namespace

TEST(HeapFileTest, InsertsAndGetsRecord)
{
    const auto filePath =
        tempFilePath("tinydb_heap_insert_test.db");

    {
        DiskManager diskManager(filePath.string());
        BufferPoolManager bufferPool(4, diskManager);
        HeapFile heap(bufferPool, diskManager);

        const auto rid = heap.insertRecord(makeRecord("ola"));

        ASSERT_TRUE(rid.has_value());
        EXPECT_EQ(*rid, (RecordId{0, 0}));
        EXPECT_EQ(heap.numPages(), std::size_t{1});

        const auto record = heap.getRecord(*rid);

        ASSERT_TRUE(record.has_value());
        EXPECT_EQ(recordToString(*record), "ola");
    }

    std::filesystem::remove(filePath);
}

TEST(HeapFileTest, CreatesNewPageWhenCurrentIsFull)
{
    const auto filePath =
        tempFilePath("tinydb_heap_full_test.db");

    {
        DiskManager diskManager(filePath.string());
        BufferPoolManager bufferPool(4, diskManager);
        HeapFile heap(bufferPool, diskManager);

        const std::vector<std::byte> recordA(
            2000, std::byte{0x0A});
        const std::vector<std::byte> recordB(
            2000, std::byte{0x0B});
        const std::vector<std::byte> recordC(
            2000, std::byte{0x0C});

        const auto ridA = heap.insertRecord(recordA);
        const auto ridB = heap.insertRecord(recordB);
        const auto ridC = heap.insertRecord(recordC);

        ASSERT_TRUE(ridA.has_value());
        ASSERT_TRUE(ridB.has_value());
        ASSERT_TRUE(ridC.has_value());

        // Dois registros de 2000 bytes cabem na página 0.
        // O terceiro precisa de uma página nova.
        EXPECT_EQ(ridA->pageId, std::uint64_t{0});
        EXPECT_EQ(ridB->pageId, std::uint64_t{0});
        EXPECT_EQ(ridC->pageId, std::uint64_t{1});
        EXPECT_EQ(heap.numPages(), std::size_t{2});

        const auto loadedC = heap.getRecord(*ridC);

        ASSERT_TRUE(loadedC.has_value());
        EXPECT_EQ(*loadedC, recordC);
    }

    std::filesystem::remove(filePath);
}

TEST(HeapFileTest, GetAndDeleteUnknownRecord)
{
    const auto filePath =
        tempFilePath("tinydb_heap_unknown_test.db");

    {
        DiskManager diskManager(filePath.string());
        BufferPoolManager bufferPool(4, diskManager);
        HeapFile heap(bufferPool, diskManager);

        EXPECT_FALSE(heap.getRecord(RecordId{0, 0}).has_value());
        EXPECT_FALSE(heap.deleteRecord(RecordId{0, 0}));

        const auto rid = heap.insertRecord(makeRecord("ola"));

        ASSERT_TRUE(rid.has_value());
        EXPECT_FALSE(heap.getRecord(RecordId{0, 99}).has_value());
        EXPECT_FALSE(heap.deleteRecord(RecordId{0, 99}));
    }

    std::filesystem::remove(filePath);
}

TEST(HeapFileTest, DeletesRecord)
{
    const auto filePath =
        tempFilePath("tinydb_heap_delete_test.db");

    {
        DiskManager diskManager(filePath.string());
        BufferPoolManager bufferPool(4, diskManager);
        HeapFile heap(bufferPool, diskManager);

        const auto rid = heap.insertRecord(makeRecord("apagar"));

        ASSERT_TRUE(rid.has_value());
        EXPECT_TRUE(heap.deleteRecord(*rid));
        EXPECT_FALSE(heap.getRecord(*rid).has_value());
        EXPECT_FALSE(heap.deleteRecord(*rid));
    }

    std::filesystem::remove(filePath);
}

TEST(HeapFileTest, ScanReturnsLiveRecordsInOrder)
{
    const auto filePath =
        tempFilePath("tinydb_heap_scan_test.db");

    {
        DiskManager diskManager(filePath.string());
        BufferPoolManager bufferPool(4, diskManager);
        HeapFile heap(bufferPool, diskManager);

        const auto rid0 = heap.insertRecord(makeRecord("um"));
        const auto rid1 = heap.insertRecord(makeRecord("dois"));
        const auto rid2 = heap.insertRecord(makeRecord("tres"));

        ASSERT_TRUE(rid0.has_value());
        ASSERT_TRUE(rid1.has_value());
        ASSERT_TRUE(rid2.has_value());

        EXPECT_TRUE(heap.deleteRecord(*rid1));

        const auto entries = heap.scan();

        ASSERT_EQ(entries.size(), std::size_t{2});
        EXPECT_EQ(entries[0].rid, *rid0);
        EXPECT_EQ(recordToString(entries[0].record), "um");
        EXPECT_EQ(entries[1].rid, *rid2);
        EXPECT_EQ(recordToString(entries[1].record), "tres");
    }

    std::filesystem::remove(filePath);
}

TEST(HeapFileTest, RejectsRecordTooLargeForPage)
{
    const auto filePath =
        tempFilePath("tinydb_heap_large_test.db");

    {
        DiskManager diskManager(filePath.string());
        BufferPoolManager bufferPool(4, diskManager);
        HeapFile heap(bufferPool, diskManager);

        const std::vector<std::byte> tooLarge(
            4085, std::byte{0xAB});

        EXPECT_FALSE(heap.insertRecord(tooLarge).has_value());
        EXPECT_FALSE(
            heap.insertRecord(std::vector<std::byte>{})
                .has_value()
        );

        // Nenhuma página foi alocada à toa.
        EXPECT_EQ(diskManager.numPages(), std::uint64_t{0});
        EXPECT_EQ(heap.numPages(), std::size_t{0});
    }

    std::filesystem::remove(filePath);
}

TEST(HeapFileTest, SurvivesReopening)
{
    const auto filePath =
        tempFilePath("tinydb_heap_reopen_test.db");

    RecordId rid{};

    {
        DiskManager diskManager(filePath.string());
        BufferPoolManager bufferPool(4, diskManager);
        HeapFile heap(bufferPool, diskManager);

        const auto inserted =
            heap.insertRecord(makeRecord("persistente"));

        ASSERT_TRUE(inserted.has_value());
        rid = *inserted;

        bufferPool.flushAllPages();
    }

    {
        DiskManager diskManager(filePath.string());
        BufferPoolManager bufferPool(4, diskManager);
        HeapFile heap(bufferPool, diskManager);

        // O heap redescobriu a página existente.
        EXPECT_EQ(heap.numPages(), std::size_t{1});

        const auto record = heap.getRecord(rid);

        ASSERT_TRUE(record.has_value());
        EXPECT_EQ(recordToString(*record), "persistente");

        // E continua inserindo na mesma página.
        const auto ridNovo =
            heap.insertRecord(makeRecord("segundo"));

        ASSERT_TRUE(ridNovo.has_value());
        EXPECT_EQ(ridNovo->pageId, std::uint64_t{0});
        EXPECT_EQ(ridNovo->slotId, std::uint16_t{1});
    }

    std::filesystem::remove(filePath);
}