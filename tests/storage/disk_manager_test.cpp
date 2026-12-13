
#include <filesystem>

#include <gtest/gtest.h>
#include <stdexcept>

#include "tinydb/storage/disk_manager.hpp"

using tinydb::storage::DiskManager;
using tinydb::storage::Page;

TEST(DiskManagerTest, CreatesFileWhenItDoesNotExist)
{
    const auto filePath =
        std::filesystem::temp_directory_path()
        / "tinydb_disk_manager_test.db";

    std::filesystem::remove(filePath);

    {
        DiskManager diskManager(filePath.string());

        EXPECT_TRUE(std::filesystem::exists(filePath));
    }

    std::filesystem::remove(filePath);
}

TEST(DiskManagerTest, WritesPageToFile)
{
    const auto filePath =
        std::filesystem::temp_directory_path()
        / "tinydb_write_page_test.db";

    std::filesystem::remove(filePath);

    {
        DiskManager diskManager(filePath.string());

        Page page;
        page.data()[0] = std::byte{0x42};
        page.data()[1] = std::byte{0xAB};

        diskManager.writePage(0, page);
    }

    ASSERT_TRUE(std::filesystem::exists(filePath));

    EXPECT_EQ(
        std::filesystem::file_size(filePath),
        Page::kPageSize
    );

    std::filesystem::remove(filePath);
}

TEST(DiskManagerTest, ReadsWrittenPageAfterReopeningFile)
{
    const auto filePath =
        std::filesystem::temp_directory_path()
        / "tinydb_persistence_test.db";

    std::filesystem::remove(filePath);

    {
        DiskManager diskManager(filePath.string());

        Page page;
        page.data()[0] = std::byte{0x42};
        page.data()[1] = std::byte{0xAB};
        page.data()[Page::kPageSize - 1] = std::byte{0x7F};

        diskManager.writePage(2, page);
    }

    {
        DiskManager diskManager(filePath.string());

        Page loadedPage;
        diskManager.readPage(2, loadedPage);

        EXPECT_EQ(loadedPage.data()[0], std::byte{0x42});
        EXPECT_EQ(loadedPage.data()[1], std::byte{0xAB});
        EXPECT_EQ(
            loadedPage.data()[Page::kPageSize - 1],
            std::byte{0x7F}
        );
    }

    std::filesystem::remove(filePath);
}

TEST(DiskManagerTest, ThrowsWhenReadingPageBeyondEndOfFile)
{
    const auto filePath =
        std::filesystem::temp_directory_path()
        / "tinydb_read_beyond_eof_test.db";

    std::filesystem::remove(filePath);

    {
        DiskManager diskManager(filePath.string());

        Page page;

        EXPECT_THROW(
            diskManager.readPage(0, page),
            std::runtime_error
        );

        // Depois do erro, o DiskManager continua utilizável.
        page.data()[0] = std::byte{0x42};
        diskManager.writePage(0, page);

        Page loadedPage;
        diskManager.readPage(0, loadedPage);

        EXPECT_EQ(loadedPage.data()[0], std::byte{0x42});
    }

    std::filesystem::remove(filePath);
}

TEST(DiskManagerTest, AllocatesSequentialPageIds)
{
    const auto filePath =
        std::filesystem::temp_directory_path()
        / "tinydb_allocate_page_test.db";

    std::filesystem::remove(filePath);

    {
        DiskManager diskManager(filePath.string());

        EXPECT_EQ(diskManager.numPages(), std::uint64_t{0});

        EXPECT_EQ(diskManager.allocatePage(), std::uint64_t{0});
        EXPECT_EQ(diskManager.allocatePage(), std::uint64_t{1});
        EXPECT_EQ(diskManager.allocatePage(), std::uint64_t{2});

        EXPECT_EQ(diskManager.numPages(), std::uint64_t{3});
    }

    EXPECT_EQ(
        std::filesystem::file_size(filePath),
        static_cast<std::uintmax_t>(3 * Page::kPageSize)
    );

    std::filesystem::remove(filePath);
}

TEST(DiskManagerTest, AllocationSurvivesReopeningFile)
{
    const auto filePath =
        std::filesystem::temp_directory_path()
        / "tinydb_allocate_reopen_test.db";

    std::filesystem::remove(filePath);

    {
        DiskManager diskManager(filePath.string());

        const auto pageId = diskManager.allocatePage();

        Page page;
        page.data()[0] = std::byte{0x42};

        diskManager.writePage(pageId, page);
    }

    {
        DiskManager diskManager(filePath.string());

        EXPECT_EQ(diskManager.numPages(), std::uint64_t{1});

        // A próxima alocação não pode reutilizar a página 0.
        EXPECT_EQ(diskManager.allocatePage(), std::uint64_t{1});

        Page loadedPage;
        diskManager.readPage(0, loadedPage);

        EXPECT_EQ(loadedPage.data()[0], std::byte{0x42});
    }

    std::filesystem::remove(filePath);
}


