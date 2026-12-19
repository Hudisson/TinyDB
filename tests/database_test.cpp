#include <cstddef>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "tinydb/database.hpp"

using tinydb::Database;

namespace
{

std::string tempFilePath(const char* fileName)
{
    const auto filePath =
        std::filesystem::temp_directory_path() / fileName;

    std::filesystem::remove(filePath);

    return filePath.string();
}

void removeFile(const std::string& filePath)
{
    std::filesystem::remove(filePath);
}

} // namespace

TEST(DatabaseTest, PutAndGet)
{
    const auto filePath =
        tempFilePath("tinydb_database_put_get_test.db");

    {
        Database database(filePath);

        database.put("nome", "Hudisson");
        database.put("cidade", "Maceió");

        EXPECT_EQ(database.get("nome"), "Hudisson");
        EXPECT_EQ(database.get("cidade"), "Maceió");
        EXPECT_EQ(database.size(), std::size_t{2});
    }

    removeFile(filePath);
}

TEST(DatabaseTest, GetMissingKeyReturnsNullopt)
{
    const auto filePath =
        tempFilePath("tinydb_database_missing_test.db");

    {
        Database database(filePath);

        EXPECT_FALSE(database.get("inexistente").has_value());
    }

    removeFile(filePath);
}

TEST(DatabaseTest, PutUpdatesExistingKey)
{
    const auto filePath =
        tempFilePath("tinydb_database_update_test.db");

    {
        Database database(filePath);

        database.put("nome", "Hudisson");
        database.put("nome", "Hudisson Xavier");

        EXPECT_EQ(database.get("nome"), "Hudisson Xavier");
        EXPECT_EQ(database.size(), std::size_t{1});
    }

    removeFile(filePath);
}

TEST(DatabaseTest, RemoveExistingAndMissingKey)
{
    const auto filePath =
        tempFilePath("tinydb_database_remove_test.db");

    {
        Database database(filePath);

        database.put("nome", "Hudisson");

        EXPECT_TRUE(database.remove("nome"));
        EXPECT_FALSE(database.get("nome").has_value());
        EXPECT_FALSE(database.remove("nome"));
        EXPECT_EQ(database.size(), std::size_t{0});
    }

    removeFile(filePath);
}

TEST(DatabaseTest, EmptyValueIsDifferentFromMissingKey)
{
    const auto filePath =
        tempFilePath("tinydb_database_empty_value_test.db");

    {
        Database database(filePath);

        database.put("chave", "");

        const auto value = database.get("chave");

        ASSERT_TRUE(value.has_value());
        EXPECT_EQ(*value, "");
    }

    removeFile(filePath);
}

TEST(DatabaseTest, RejectsEmptyKeyAndTooLargeValue)
{
    const auto filePath =
        tempFilePath("tinydb_database_reject_test.db");

    {
        Database database(filePath);

        database.put("nome", "Hudisson");

        EXPECT_THROW(
            database.put("", "valor"),
            std::invalid_argument
        );

        EXPECT_THROW(
            database.put("nome", std::string(5000, 'x')),
            std::length_error
        );

        // O valor antigo sobreviveu à tentativa inválida.
        EXPECT_EQ(database.get("nome"), "Hudisson");
    }

    removeFile(filePath);
}

TEST(DatabaseTest, PersistsAfterReopening)
{
    const auto filePath =
        tempFilePath("tinydb_database_reopen_test.db");

    {
        Database database(filePath);

        database.put("nome", "Hudisson");
        database.put("projeto", "TinyDB");
        database.flush();
    }

    {
        Database database(filePath);

        EXPECT_EQ(database.get("nome"), "Hudisson");
        EXPECT_EQ(database.get("projeto"), "TinyDB");
        EXPECT_EQ(database.size(), std::size_t{2});
    }

    removeFile(filePath);
}

// Muitas chaves espalhadas por várias páginas: grava 200,
// lê todas de volta pelo índice e apaga metade.
TEST(DatabaseTest, HandlesManyKeys)
{
    const auto filePath =
        tempFilePath("tinydb_database_many_keys_test.db");

    {
        Database database(filePath);

        for (int i = 0; i < 200; ++i)
        {
            database.put(
                "chave-" + std::to_string(i),
                "valor-" + std::to_string(i)
            );
        }

        EXPECT_EQ(database.size(), std::size_t{200});

        for (int i = 0; i < 200; ++i)
        {
            EXPECT_EQ(
                database.get("chave-" + std::to_string(i)),
                "valor-" + std::to_string(i)
            );
        }

        for (int i = 0; i < 200; i += 2)
        {
            EXPECT_TRUE(
                database.remove("chave-" + std::to_string(i))
            );
        }

        EXPECT_EQ(database.size(), std::size_t{100});
        EXPECT_FALSE(database.get("chave-0").has_value());
        EXPECT_EQ(database.get("chave-1"), "valor-1");
    }

    removeFile(filePath);
}

// O índice é reconstruído ao reabrir: o que foi gravado numa
// abertura é encontrado na seguinte, e atualização e remoção
// continuam consistentes depois de reabrir de novo.
TEST(DatabaseTest, IndexIsRebuiltAfterReopening)
{
    const auto filePath =
        tempFilePath("tinydb_database_index_reopen_test.db");

    {
        Database database(filePath);

        database.put("nome", "Hudisson");
        database.put("cidade", "Maceió");
        database.put("projeto", "TinyDB");
        database.flush();
    }

    {
        Database database(filePath);

        EXPECT_EQ(database.size(), std::size_t{3});
        EXPECT_EQ(database.get("nome"), "Hudisson");
        EXPECT_EQ(database.get("cidade"), "Maceió");

        database.put("nome", "Hudisson Xavier");
        EXPECT_TRUE(database.remove("projeto"));
        database.flush();
    }

    {
        Database database(filePath);

        EXPECT_EQ(database.size(), std::size_t{2});
        EXPECT_EQ(database.get("nome"), "Hudisson Xavier");
        EXPECT_FALSE(database.get("projeto").has_value());
    }

    removeFile(filePath);
}

// exists responde sem ler o valor, e keys lista as chaves
// em ordem alfabética, acompanhando inserções e remoções.
TEST(DatabaseTest, ExistsAndKeys)
{
    const auto filePath =
        tempFilePath("tinydb_database_keys_test.db");

    {
        Database database(filePath);

        EXPECT_FALSE(database.exists("nome"));
        EXPECT_TRUE(database.keys().empty());

        database.put("projeto", "TinyDB");
        database.put("nome", "Hudisson");
        database.put("cidade", "Maceió");

        EXPECT_TRUE(database.exists("nome"));
        EXPECT_FALSE(database.exists("idade"));

        const std::vector<std::string> expected{
            "cidade", "nome", "projeto"
        };
        EXPECT_EQ(database.keys(), expected);

        EXPECT_TRUE(database.remove("cidade"));
        EXPECT_FALSE(database.exists("cidade"));
        EXPECT_EQ(database.keys().size(), std::size_t{2});
    }

    removeFile(filePath);
}