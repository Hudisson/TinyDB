#include "tinydb/database.hpp"

#include <filesystem>
#include <stdexcept>

#include "tinydb/storage/page.hpp"
#include "tinydb/storage/slotted_page.hpp"

namespace tinydb
{

Database::Database(
    const std::string& filePath,
    std::size_t bufferPoolSize
)
    : diskManager_(prepareFilePath(filePath)),
      bufferPool_(bufferPoolSize, diskManager_),
      heap_(bufferPool_, diskManager_)
{
}

void Database::put(
    const std::string& key,
    const std::string& value
)
{
    const auto record = encodeKeyValue(KeyValue{key, value});

    const std::size_t maxRecordSize =
        storage::Page::kPageSize -
        storage::SlottedPage::kHeaderSize -
        storage::SlottedPage::kSlotSize;

    if (record.size() > maxRecordSize)
    {
        throw std::length_error(
            "Record is too large to fit in a page."
        );
    }

    const auto existing = findRecord(key);

    if (existing.has_value())
    {
        heap_.deleteRecord(existing->rid);
    }

    const auto rid = heap_.insertRecord(record);

    if (!rid.has_value())
    {
        throw std::runtime_error(
            "Failed to insert record into heap."
        );
    }
}

std::optional<std::string> Database::get(
    const std::string& key
)
{
    const auto found = findRecord(key);

    if (!found.has_value())
    {
        return std::nullopt;
    }

    return found->keyValue.value;
}

bool Database::remove(const std::string& key)
{
    const auto found = findRecord(key);

    if (!found.has_value())
    {
        return false;
    }

    return heap_.deleteRecord(found->rid);
}

void Database::flush()
{
    bufferPool_.flushAllPages();
}

std::size_t Database::size()
{
    return heap_.scan().size();
}

std::optional<Database::FoundRecord> Database::findRecord(
    const std::string& key
)
{
    for (const auto& entry : heap_.scan())
    {
        KeyValue keyValue = decodeKeyValue(entry.record);

        if (keyValue.key == key)
        {
            return FoundRecord{entry.rid, keyValue};
        }
    }

    return std::nullopt;
}

std::string Database::prepareFilePath(
    const std::string& filePath
)
{
    const std::filesystem::path path(filePath);

    if (path.has_parent_path())
    {
        std::filesystem::create_directories(
            path.parent_path()
        );
    }

    return filePath;
}

} // namespace tinydb