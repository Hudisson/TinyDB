#pragma once

#include <cstddef>
#include <cstdint>
#include <list>
#include <unordered_map>
#include <vector>

#include "tinydb/storage/disk_manager.hpp"
#include "tinydb/storage/lru_replacer.hpp"
#include "tinydb/storage/page.hpp"

namespace tinydb::storage
{

class BufferPoolManager
{
public:
    BufferPoolManager(
        std::size_t poolSize,
        DiskManager& diskManager
    );

    ~BufferPoolManager();

    BufferPoolManager(const BufferPoolManager&) = delete;
    BufferPoolManager& operator=(const BufferPoolManager&) = delete;

    Page* fetchPage(std::uint64_t pageId);

    Page* newPage(std::uint64_t& pageId);

    bool unpinPage(std::uint64_t pageId, bool isDirty);

    bool flushPage(std::uint64_t pageId);

    void flushAllPages();

private:
    struct Frame
    {
        Page page;
        std::uint64_t pageId = 0;
        int pinCount = 0;
        bool isDirty = false;
        bool isOccupied = false;
    };

    bool acquireFrame(std::size_t& frameId, bool& fromFreeList);

    void releaseFrame(std::size_t frameId, bool fromFreeList);

    void evictFrame(std::size_t frameId);

    Page* installPage(
        std::size_t frameId,
        std::uint64_t pageId,
        const Page& page
    );

    std::vector<Frame> frames_;

    std::unordered_map<std::uint64_t, std::size_t> pageTable_;

    std::list<std::size_t> freeList_;

    LruReplacer replacer_;

    DiskManager& diskManager_;
};

} // namespace tinydb::storage