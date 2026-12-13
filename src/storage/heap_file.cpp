#include "tinydb/storage/heap_file.hpp"

#include <algorithm>
#include <stdexcept>

#include "tinydb/storage/slotted_page.hpp"

namespace tinydb::storage
{

HeapFile::HeapFile(
    BufferPoolManager& bufferPool,
    DiskManager& diskManager
)
    : bufferPool_(bufferPool)
{
    const std::uint64_t existingPages = diskManager.numPages();

    for (std::uint64_t pageId = 0;
         pageId < existingPages;
         ++pageId)
    {
        pageIds_.push_back(pageId);
    }
}

std::optional<RecordId> HeapFile::insertRecord(
    std::span<const std::byte> record
)
{
    const std::size_t maxRecordSize =
        Page::kPageSize - SlottedPage::kHeaderSize -
        SlottedPage::kSlotSize;

    if (record.empty() || record.size() > maxRecordSize)
    {
        return std::nullopt;
    }

    for (const std::uint64_t pageId : pageIds_)
    {
        const auto rid = tryInsertIntoPage(pageId, record);

        if (rid.has_value())
        {
            return rid;
        }
    }

    std::uint64_t newPageId = 0;
    Page* page = bufferPool_.newPage(newPageId);

    if (page == nullptr)
    {
        throw std::runtime_error(
            "Buffer pool exhausted: all frames are pinned."
        );
    }

    try
    {
        SlottedPage slottedPage(*page);
        slottedPage.initialize();

        const auto slotId = slottedPage.insertRecord(record);

        if (!slotId.has_value())
        {
            throw std::logic_error(
                "Record should fit in an empty page."
            );
        }

        bufferPool_.unpinPage(newPageId, true);

        pageIds_.push_back(newPageId);

        return RecordId{newPageId, *slotId};
    }
    catch (...)
    {
        bufferPool_.unpinPage(newPageId, true);
        throw;
    }
}

std::optional<std::vector<std::byte>> HeapFile::getRecord(
    RecordId rid
)
{
    if (!ownsPage(rid.pageId))
    {
        return std::nullopt;
    }

    Page* page = fetchPageOrThrow(rid.pageId);

    try
    {
        SlottedPage slottedPage(*page);

        const auto record = slottedPage.getRecord(rid.slotId);

        std::optional<std::vector<std::byte>> result;

        if (record.has_value())
        {
            result = std::vector<std::byte>(
                record->begin(),
                record->end()
            );
        }

        bufferPool_.unpinPage(rid.pageId, false);

        return result;
    }
    catch (...)
    {
        bufferPool_.unpinPage(rid.pageId, false);
        throw;
    }
}

bool HeapFile::deleteRecord(RecordId rid)
{
    if (!ownsPage(rid.pageId))
    {
        return false;
    }

    Page* page = fetchPageOrThrow(rid.pageId);

    try
    {
        SlottedPage slottedPage(*page);

        const bool deleted = slottedPage.deleteRecord(rid.slotId);

        bufferPool_.unpinPage(rid.pageId, deleted);

        return deleted;
    }
    catch (...)
    {
        bufferPool_.unpinPage(rid.pageId, false);
        throw;
    }
}

std::vector<HeapEntry> HeapFile::scan()
{
    std::vector<HeapEntry> entries;

    for (const std::uint64_t pageId : pageIds_)
    {
        Page* page = fetchPageOrThrow(pageId);

        try
        {
            SlottedPage slottedPage(*page);

            for (std::uint16_t slotId = 0;
                 slotId < slottedPage.numSlots();
                 ++slotId)
            {
                const auto record =
                    slottedPage.getRecord(slotId);

                if (record.has_value())
                {
                    entries.push_back(HeapEntry{
                        RecordId{pageId, slotId},
                        std::vector<std::byte>(
                            record->begin(),
                            record->end()
                        )
                    });
                }
            }

            bufferPool_.unpinPage(pageId, false);
        }
        catch (...)
        {
            bufferPool_.unpinPage(pageId, false);
            throw;
        }
    }

    return entries;
}

std::size_t HeapFile::numPages() const
{
    return pageIds_.size();
}

Page* HeapFile::fetchPageOrThrow(std::uint64_t pageId)
{
    Page* page = bufferPool_.fetchPage(pageId);

    if (page == nullptr)
    {
        throw std::runtime_error(
            "Buffer pool exhausted: all frames are pinned."
        );
    }

    return page;
}

bool HeapFile::ownsPage(std::uint64_t pageId) const
{
    return std::find(
               pageIds_.begin(),
               pageIds_.end(),
               pageId
           ) != pageIds_.end();
}

std::optional<RecordId> HeapFile::tryInsertIntoPage(
    std::uint64_t pageId,
    std::span<const std::byte> record
)
{
    Page* page = fetchPageOrThrow(pageId);

    try
    {
        SlottedPage slottedPage(*page);

        const auto slotId = slottedPage.insertRecord(record);

        bufferPool_.unpinPage(pageId, slotId.has_value());

        if (!slotId.has_value())
        {
            return std::nullopt;
        }

        return RecordId{pageId, *slotId};
    }
    catch (...)
    {
        bufferPool_.unpinPage(pageId, false);
        throw;
    }
}

} // namespace tinydb::storage