#pragma once

#include <cstddef>
#include <optional>
#include <string>

#include "tinydb/key_value.hpp"
#include "tinydb/storage/buffer_pool_manager.hpp"
#include "tinydb/storage/disk_manager.hpp"
#include "tinydb/storage/heap_file.hpp"

namespace tinydb
{

class Database
{
public:
    explicit Database(
        const std::string& filePath,
        std::size_t bufferPoolSize = 16
    );

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    void put(
        const std::string& key,
        const std::string& value
    );

    std::optional<std::string> get(const std::string& key);

    bool remove(const std::string& key);

    void flush();

    [[nodiscard]] std::size_t size();

private:
    struct FoundRecord
    {
        storage::RecordId rid;
        KeyValue keyValue;
    };

    std::optional<FoundRecord> findRecord(
        const std::string& key
    );

    static std::string prepareFilePath(
        const std::string& filePath
    );

    storage::DiskManager diskManager_;
    storage::BufferPoolManager bufferPool_;
    storage::HeapFile heap_;
};

} // namespace tinydb