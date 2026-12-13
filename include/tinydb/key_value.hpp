#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace tinydb
{

struct KeyValue
{
    std::string key;
    std::string value;

    bool operator==(const KeyValue&) const = default;
};

[[nodiscard]] std::vector<std::byte> encodeKeyValue(
    const KeyValue& keyValue
);

[[nodiscard]] KeyValue decodeKeyValue(
    std::span<const std::byte> record
);

} // namespace tinydb