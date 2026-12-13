#include "tinydb/key_value.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace tinydb
{

namespace
{

void appendUint32(
    std::vector<std::byte>& output,
    std::uint32_t value
)
{
    std::array<std::byte, sizeof(value)> bytes{};

    std::memcpy(bytes.data(), &value, sizeof(value));

    output.insert(output.end(), bytes.begin(), bytes.end());
}

void appendString(
    std::vector<std::byte>& output,
    const std::string& text
)
{
    for (const char c : text)
    {
        output.push_back(static_cast<std::byte>(c));
    }
}

std::uint32_t readUint32(
    std::span<const std::byte> record,
    std::size_t& offset
)
{
    if (record.size() - offset < sizeof(std::uint32_t))
    {
        throw std::runtime_error(
            "Corrupted key-value record: truncated length."
        );
    }

    std::uint32_t value = 0;

    std::memcpy(
        &value,
        record.data() + offset,
        sizeof(value)
    );

    offset += sizeof(value);

    return value;
}

std::string readString(
    std::span<const std::byte> record,
    std::size_t& offset,
    std::uint32_t length
)
{
    if (record.size() - offset < length)
    {
        throw std::runtime_error(
            "Corrupted key-value record: truncated data."
        );
    }

    std::string text(
        reinterpret_cast<const char*>(record.data() + offset),
        length
    );

    offset += length;

    return text;
}

} // namespace

std::vector<std::byte> encodeKeyValue(
    const KeyValue& keyValue
)
{
    if (keyValue.key.empty())
    {
        throw std::invalid_argument(
            "Key must not be empty."
        );
    }

    const auto maxLength =
        std::numeric_limits<std::uint32_t>::max();

    if (keyValue.key.size() > maxLength ||
        keyValue.value.size() > maxLength)
    {
        throw std::invalid_argument(
            "Key or value is too large."
        );
    }

    std::vector<std::byte> record;

    record.reserve(
        sizeof(std::uint32_t) + keyValue.key.size() +
        sizeof(std::uint32_t) + keyValue.value.size()
    );

    appendUint32(
        record,
        static_cast<std::uint32_t>(keyValue.key.size())
    );
    appendString(record, keyValue.key);

    appendUint32(
        record,
        static_cast<std::uint32_t>(keyValue.value.size())
    );
    appendString(record, keyValue.value);

    return record;
}

KeyValue decodeKeyValue(std::span<const std::byte> record)
{
    std::size_t offset = 0;

    const std::uint32_t keyLength = readUint32(record, offset);

    if (keyLength == 0)
    {
        throw std::runtime_error(
            "Corrupted key-value record: empty key."
        );
    }

    std::string key = readString(record, offset, keyLength);

    const std::uint32_t valueLength =
        readUint32(record, offset);

    std::string value = readString(record, offset, valueLength);

    if (offset != record.size())
    {
        throw std::runtime_error(
            "Corrupted key-value record: trailing bytes."
        );
    }

    return KeyValue{key, value};
}

} // namespace tinydb