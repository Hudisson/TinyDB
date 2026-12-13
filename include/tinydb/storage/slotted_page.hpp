#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "tinydb/storage/page.hpp"

namespace tinydb::storage
{

class SlottedPage
{
public:
    static constexpr std::size_t kHeaderSize = 8;
    static constexpr std::size_t kSlotSize = 4;

    explicit SlottedPage(Page& page);

    void initialize();

    std::optional<std::uint16_t> insertRecord(
        std::span<const std::byte> record
    );

    std::optional<std::span<const std::byte>> getRecord(
        std::uint16_t slotId
    ) const;

    bool deleteRecord(std::uint16_t slotId);

    [[nodiscard]] std::uint16_t numSlots() const;

    [[nodiscard]] std::size_t freeSpace() const;

private:
    static constexpr std::uint32_t kMagic = 0x54444250;

    static constexpr std::size_t kMagicOffset = 0;
    static constexpr std::size_t kNumSlotsOffset = 4;
    static constexpr std::size_t kDataStartOffset = 6;

    void validateInitialized() const;

    [[nodiscard]] std::uint16_t readUint16(
        std::size_t offset
    ) const;

    void writeUint16(std::size_t offset, std::uint16_t value);

    [[nodiscard]] std::uint32_t readUint32(
        std::size_t offset
    ) const;

    void writeUint32(std::size_t offset, std::uint32_t value);

    [[nodiscard]] std::size_t slotOffset(
        std::uint16_t slotId
    ) const;

    Page& page_;
};

} // namespace tinydb::storage