#include "tinydb/storage/slotted_page.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace tinydb::storage
{

SlottedPage::SlottedPage(Page& page)
    : page_(page)
{
}

void SlottedPage::initialize()
{
    std::fill_n(page_.data(), page_.size(), std::byte{0});

    writeUint32(kMagicOffset, kMagic);
    writeUint16(kNumSlotsOffset, 0);
    writeUint16(
        kDataStartOffset,
        static_cast<std::uint16_t>(Page::kPageSize)
    );
}

std::optional<std::uint16_t> SlottedPage::insertRecord(
    std::span<const std::byte> record
)
{
    validateInitialized();

    if (record.empty() ||
        record.size() >
            std::numeric_limits<std::uint16_t>::max())
    {
        return std::nullopt;
    }

    const std::uint16_t currentNumSlots = numSlots();

    std::optional<std::uint16_t> reusableSlot;

    for (std::uint16_t slotId = 0;
         slotId < currentNumSlots;
         ++slotId)
    {
        if (readUint16(slotOffset(slotId)) == 0)
        {
            reusableSlot = slotId;
            break;
        }
    }

    const std::size_t neededSpace =
        record.size() + (reusableSlot.has_value() ? 0 : kSlotSize);

    if (neededSpace > freeSpace())
    {
        return std::nullopt;
    }

    const std::uint16_t dataStart =
        readUint16(kDataStartOffset);

    const auto newDataStart = static_cast<std::uint16_t>(
        dataStart - record.size()
    );

    std::memcpy(
        page_.data() + newDataStart,
        record.data(),
        record.size()
    );

    writeUint16(kDataStartOffset, newDataStart);

    const std::uint16_t slotId =
        reusableSlot.value_or(currentNumSlots);

    writeUint16(slotOffset(slotId), newDataStart);
    writeUint16(
        slotOffset(slotId) + 2,
        static_cast<std::uint16_t>(record.size())
    );

    if (!reusableSlot.has_value())
    {
        writeUint16(
            kNumSlotsOffset,
            static_cast<std::uint16_t>(currentNumSlots + 1)
        );
    }

    return slotId;
}

std::optional<std::span<const std::byte>>
SlottedPage::getRecord(std::uint16_t slotId) const
{
    validateInitialized();

    if (slotId >= numSlots())
    {
        return std::nullopt;
    }

    const std::uint16_t offset =
        readUint16(slotOffset(slotId));
    const std::uint16_t length =
        readUint16(slotOffset(slotId) + 2);

    if (offset == 0)
    {
        return std::nullopt;
    }

    if (static_cast<std::size_t>(offset) + length >
        Page::kPageSize)
    {
        throw std::runtime_error(
            "Corrupted slotted page: record exceeds page size."
        );
    }

    return std::span<const std::byte>(
        page_.data() + offset,
        length
    );
}

bool SlottedPage::deleteRecord(std::uint16_t slotId)
{
    validateInitialized();

    if (slotId >= numSlots())
    {
        return false;
    }

    if (readUint16(slotOffset(slotId)) == 0)
    {
        return false;
    }

    writeUint16(slotOffset(slotId), 0);
    writeUint16(slotOffset(slotId) + 2, 0);

    return true;
}

std::uint16_t SlottedPage::numSlots() const
{
    validateInitialized();

    return readUint16(kNumSlotsOffset);
}

std::size_t SlottedPage::freeSpace() const
{
    validateInitialized();

    const std::size_t directoryEnd =
        kHeaderSize + numSlots() * kSlotSize;

    const std::size_t dataStart =
        readUint16(kDataStartOffset);

    return dataStart - directoryEnd;
}

void SlottedPage::validateInitialized() const
{
    if (readUint32(kMagicOffset) != kMagic)
    {
        throw std::runtime_error(
            "Page is not an initialized slotted page."
        );
    }

    const std::size_t directoryEnd =
        kHeaderSize + readUint16(kNumSlotsOffset) * kSlotSize;

    const std::size_t dataStart =
        readUint16(kDataStartOffset);

    if (dataStart < directoryEnd ||
        dataStart > Page::kPageSize)
    {
        throw std::runtime_error(
            "Corrupted slotted page header."
        );
    }
}

std::uint16_t SlottedPage::readUint16(std::size_t offset) const
{
    std::uint16_t value = 0;
    std::memcpy(&value, page_.data() + offset, sizeof(value));
    return value;
}

void SlottedPage::writeUint16(
    std::size_t offset,
    std::uint16_t value
)
{
    std::memcpy(page_.data() + offset, &value, sizeof(value));
}

std::uint32_t SlottedPage::readUint32(std::size_t offset) const
{
    std::uint32_t value = 0;
    std::memcpy(&value, page_.data() + offset, sizeof(value));
    return value;
}

void SlottedPage::writeUint32(
    std::size_t offset,
    std::uint32_t value
)
{
    std::memcpy(page_.data() + offset, &value, sizeof(value));
}

std::size_t SlottedPage::slotOffset(std::uint16_t slotId) const
{
    return kHeaderSize + slotId * kSlotSize;
}

} // namespace tinydb::storage