#include <cstddef>
#include <stdexcept>

#include <gtest/gtest.h>

#include "tinydb/key_value.hpp"

using tinydb::decodeKeyValue;
using tinydb::encodeKeyValue;
using tinydb::KeyValue;

TEST(KeyValueTest, RoundTripPreservesKeyAndValue)
{
    const KeyValue original{"nome", "Hudisson"};

    const auto record = encodeKeyValue(original);

    EXPECT_EQ(
        record.size(),
        4 + original.key.size() + 4 + original.value.size()
    );
    EXPECT_EQ(decodeKeyValue(record), original);
}

TEST(KeyValueTest, AllowsEmptyValue)
{
    const KeyValue original{"chave", ""};

    const auto record = encodeKeyValue(original);

    EXPECT_EQ(decodeKeyValue(record), original);
}

TEST(KeyValueTest, PreservesSpecialCharacters)
{
    const KeyValue original{
        "cidade natal",
        "Maceió: capital de Alagoas\nBrasil"
    };

    const auto record = encodeKeyValue(original);

    EXPECT_EQ(decodeKeyValue(record), original);
}

TEST(KeyValueTest, RejectsEmptyKey)
{
    EXPECT_THROW(
        encodeKeyValue(KeyValue{"", "valor"}),
        std::invalid_argument
    );
}

TEST(KeyValueTest, RejectsTruncatedRecord)
{
    auto record = encodeKeyValue(KeyValue{"nome", "Hudisson"});

    record.pop_back();

    EXPECT_THROW(
        decodeKeyValue(record),
        std::runtime_error
    );
}

TEST(KeyValueTest, RejectsTrailingBytes)
{
    auto record = encodeKeyValue(KeyValue{"nome", "Hudisson"});

    record.push_back(std::byte{0xFF});

    EXPECT_THROW(
        decodeKeyValue(record),
        std::runtime_error
    );
}