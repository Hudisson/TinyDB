/**
 * Esses testes verificam três propriedades fundamentais:
 * 1. A página possui exatamente 4096 bytes.
 * 2. Todos os bytes começam zerados.
 * 3. Consegue modificar um byte.
 */


#include <gtest/gtest.h>

#include "tinydb/storage/page.hpp"

using tinydb::storage::Page;

TEST(PageTest, HasCorrectSize)
{
    Page page;

    EXPECT_EQ(page.size(), 4096);
}

TEST(PageTest, InitializesWithZeros)
{
    Page page;

    for (std::size_t i = 0; i < page.size(); ++i)
    {
        EXPECT_EQ(page.data()[i], std::byte{0});
    }
}

TEST(PageTest, AllowsWritingBytes)
{
    Page page;

    page.data()[0] = std::byte{0x42};

    EXPECT_EQ(page.data()[0], std::byte{0x42});
}