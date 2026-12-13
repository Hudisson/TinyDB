#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "tinydb/storage/buffer_pool_manager.hpp"
#include "tinydb/storage/disk_manager.hpp"

namespace tinydb::storage
{

struct RecordId
{
    std::uint64_t pageId = 0;
    std::uint16_t slotId = 0;

    bool operator==(const RecordId&) const = default;
};

struct HeapEntry
{
    RecordId rid;
    std::vector<std::byte> record;
};

class HeapFile
{
public:
    HeapFile(
        BufferPoolManager& bufferPool,
        DiskManager& diskManager
    );

    HeapFile(const HeapFile&) = delete;
    HeapFile& operator=(const HeapFile&) = delete;

    std::optional<RecordId> insertRecord(
        std::span<const std::byte> record
    );

    std::optional<std::vector<std::byte>> getRecord(
        RecordId rid
    );

    bool deleteRecord(RecordId rid);

    [[nodiscard]] std::vector<HeapEntry> scan();

    [[nodiscard]] std::size_t numPages() const;

private:
    Page* fetchPageOrThrow(std::uint64_t pageId);

    [[nodiscard]] bool ownsPage(std::uint64_t pageId) const;

    std::optional<RecordId> tryInsertIntoPage(
        std::uint64_t pageId,
        std::span<const std::byte> record
    );

    BufferPoolManager& bufferPool_;

    std::vector<std::uint64_t> pageIds_;
};

} // namespace tinydb::storage