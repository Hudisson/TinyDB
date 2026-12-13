#include <cstdint>
#include <filesystem>
#include <stdexcept>

#include <gtest/gtest.h>

#include "tinydb/storage/buffer_pool_manager.hpp"
#include "tinydb/storage/disk_manager.hpp"

using tinydb::storage::BufferPoolManager;
using tinydb::storage::DiskManager;
using tinydb::storage::Page;

namespace
{

std::filesystem::path tempFilePath(const char* fileName)
{
    const auto filePath =
        std::filesystem::temp_directory_path() / fileName;

    std::filesystem::remove(filePath);

    return filePath;
}

} // namespace

TEST(BufferPoolManagerTest, RejectsZeroPoolSize)
{
    const auto filePath =
        tempFilePath("tinydb_buffer_pool_zero_test.db");

    {
        DiskManager diskManager(filePath.string());

        EXPECT_THROW(
            BufferPoolManager(0, diskManager),
            std::invalid_argument
        );
    }

    std::filesystem::remove(filePath);
}

TEST(BufferPoolManagerTest, FetchPageReadsFromDiskAndCachesIt)
{
    const auto filePath =
        tempFilePath("tinydb_buffer_pool_fetch_test.db");

    {
        DiskManager diskManager(filePath.string());

        const auto pageId = diskManager.allocatePage();

        Page page;
        page.data()[0] = std::byte{0x42};
        diskManager.writePage(pageId, page);

        BufferPoolManager bufferPool(2, diskManager);

        Page* fetched = bufferPool.fetchPage(pageId);

        ASSERT_NE(fetched, nullptr);
        EXPECT_EQ(fetched->data()[0], std::byte{0x42});
        EXPECT_TRUE(bufferPool.unpinPage(pageId, false));

        // Segunda busca: a página continua na mesa,
        // no mesmo lugar de antes.
        Page* fetchedAgain = bufferPool.fetchPage(pageId);

        EXPECT_EQ(fetchedAgain, fetched);
        EXPECT_TRUE(bufferPool.unpinPage(pageId, false));
    }

    std::filesystem::remove(filePath);
}

TEST(BufferPoolManagerTest, NewPagePersistsAfterFlush)
{
    const auto filePath =
        tempFilePath("tinydb_buffer_pool_new_test.db");

    {
        DiskManager diskManager(filePath.string());
        BufferPoolManager bufferPool(2, diskManager);

        std::uint64_t pageId = 0;
        Page* page = bufferPool.newPage(pageId);

        ASSERT_NE(page, nullptr);
        EXPECT_EQ(pageId, std::uint64_t{0});

        page->data()[0] = std::byte{0xAB};

        EXPECT_TRUE(bufferPool.unpinPage(pageId, true));
        EXPECT_TRUE(bufferPool.flushPage(pageId));

        Page loadedPage;
        diskManager.readPage(pageId, loadedPage);

        EXPECT_EQ(loadedPage.data()[0], std::byte{0xAB});

        EXPECT_FALSE(bufferPool.unpinPage(999, false));
        EXPECT_FALSE(bufferPool.flushPage(999));
    }

    std::filesystem::remove(filePath);
}

TEST(BufferPoolManagerTest, EvictsLeastRecentlyUsedDirtyPage)
{
    const auto filePath =
        tempFilePath("tinydb_buffer_pool_evict_test.db");

    {
        DiskManager diskManager(filePath.string());
        BufferPoolManager bufferPool(2, diskManager);

        std::uint64_t pageId0 = 0;
        Page* page0 = bufferPool.newPage(pageId0);
        ASSERT_NE(page0, nullptr);
        page0->data()[0] = std::byte{0x10};
        EXPECT_TRUE(bufferPool.unpinPage(pageId0, true));

        std::uint64_t pageId1 = 0;
        Page* page1 = bufferPool.newPage(pageId1);
        ASSERT_NE(page1, nullptr);
        page1->data()[0] = std::byte{0x20};
        EXPECT_TRUE(bufferPool.unpinPage(pageId1, true));

        // Usa a página 0 de novo: a página 1 vira
        // a menos usada recentemente.
        Page* fetched0 = bufferPool.fetchPage(pageId0);
        ASSERT_NE(fetched0, nullptr);
        EXPECT_TRUE(bufferPool.unpinPage(pageId0, false));

        // Mesa cheia: criar a página 2 despeja a página 1.
        std::uint64_t pageId2 = 0;
        Page* page2 = bufferPool.newPage(pageId2);
        ASSERT_NE(page2, nullptr);
        page2->data()[0] = std::byte{0x30};
        EXPECT_TRUE(bufferPool.unpinPage(pageId2, true));

        // A página 1 estava suja, então o despejo
        // precisou gravar ela no disco.
        Page loadedPage1;
        diskManager.readPage(pageId1, loadedPage1);

        EXPECT_EQ(loadedPage1.data()[0], std::byte{0x20});
    }

    std::filesystem::remove(filePath);
}

TEST(BufferPoolManagerTest, ReturnsNullptrWhenAllPagesPinned)
{
    const auto filePath =
        tempFilePath("tinydb_buffer_pool_pinned_test.db");

    {
        DiskManager diskManager(filePath.string());
        BufferPoolManager bufferPool(1, diskManager);

        std::uint64_t pageId0 = 0;
        Page* page0 = bufferPool.newPage(pageId0);
        ASSERT_NE(page0, nullptr);

        // A única vaga da mesa está em uso:
        // não dá para criar outra página agora.
        std::uint64_t pageId1 = 0;
        EXPECT_EQ(bufferPool.newPage(pageId1), nullptr);

        // E nenhuma página foi alocada à toa no arquivo.
        EXPECT_EQ(diskManager.numPages(), std::uint64_t{1});

        EXPECT_TRUE(bufferPool.unpinPage(pageId0, false));

        Page* page1 = bufferPool.newPage(pageId1);
        ASSERT_NE(page1, nullptr);
        EXPECT_EQ(pageId1, std::uint64_t{1});
        EXPECT_TRUE(bufferPool.unpinPage(pageId1, false));
    }

    std::filesystem::remove(filePath);
}

TEST(BufferPoolManagerTest, FlushesDirtyPagesOnDestruction)
{
    const auto filePath =
        tempFilePath("tinydb_buffer_pool_destructor_test.db");

    {
        DiskManager diskManager(filePath.string());

        std::uint64_t pageId = 0;

        {
            BufferPoolManager bufferPool(1, diskManager);

            Page* page = bufferPool.newPage(pageId);
            ASSERT_NE(page, nullptr);

            page->data()[0] = std::byte{0x7F};

            EXPECT_TRUE(bufferPool.unpinPage(pageId, true));
        }
        // O BufferPool morreu aqui e gravou a página suja.

        Page loadedPage;
        diskManager.readPage(pageId, loadedPage);

        EXPECT_EQ(loadedPage.data()[0], std::byte{0x7F});
    }

    std::filesystem::remove(filePath);
}