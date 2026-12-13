#include "tinydb/storage/buffer_pool_manager.hpp"

#include <stdexcept>

namespace tinydb::storage
{

BufferPoolManager::BufferPoolManager(
    std::size_t poolSize,
    DiskManager& diskManager
)
    : frames_(poolSize),
      replacer_(poolSize),
      diskManager_(diskManager)
{
    if (poolSize == 0)
    {
        throw std::invalid_argument(
            "Buffer pool size must be greater than zero."
        );
    }

    for (std::size_t frameId = 0; frameId < poolSize; ++frameId)
    {
        freeList_.push_back(frameId);
    }
}

BufferPoolManager::~BufferPoolManager()
{
    try
    {
        flushAllPages();
    }
    catch (...)
    {
        // Um destrutor não pode lançar exceção.
        // Quem precisa de garantia deve chamar flushAllPages()
        // explicitamente, onde o erro pode ser tratado.
    }
}

Page* BufferPoolManager::fetchPage(std::uint64_t pageId)
{
    const auto it = pageTable_.find(pageId);

    if (it != pageTable_.end())
    {
        Frame& frame = frames_[it->second];

        ++frame.pinCount;
        replacer_.pin(it->second);

        return &frame.page;
    }

    // Lê do disco antes de mexer na mesa: se a leitura falhar,
    // o BufferPool continua exatamente como estava.
    Page loadedPage;
    diskManager_.readPage(pageId, loadedPage);

    std::size_t frameId = 0;
    bool fromFreeList = false;

    if (!acquireFrame(frameId, fromFreeList))
    {
        return nullptr;
    }

    try
    {
        evictFrame(frameId);
    }
    catch (...)
    {
        releaseFrame(frameId, fromFreeList);
        throw;
    }

    return installPage(frameId, pageId, loadedPage);
}

Page* BufferPoolManager::newPage(std::uint64_t& pageId)
{
    std::size_t frameId = 0;
    bool fromFreeList = false;

    if (!acquireFrame(frameId, fromFreeList))
    {
        return nullptr;
    }

    std::uint64_t allocatedPageId = 0;

    try
    {
        evictFrame(frameId);
        allocatedPageId = diskManager_.allocatePage();
    }
    catch (...)
    {
        releaseFrame(frameId, fromFreeList);
        throw;
    }

    pageId = allocatedPageId;

    Page emptyPage;

    return installPage(frameId, allocatedPageId, emptyPage);
}

bool BufferPoolManager::unpinPage(
    std::uint64_t pageId,
    bool isDirty
)
{
    const auto it = pageTable_.find(pageId);

    if (it == pageTable_.end())
    {
        return false;
    }

    Frame& frame = frames_[it->second];

    if (frame.pinCount <= 0)
    {
        return false;
    }

    --frame.pinCount;

    if (isDirty)
    {
        frame.isDirty = true;
    }

    if (frame.pinCount == 0)
    {
        replacer_.unpin(it->second);
    }

    return true;
}

bool BufferPoolManager::flushPage(std::uint64_t pageId)
{
    const auto it = pageTable_.find(pageId);

    if (it == pageTable_.end())
    {
        return false;
    }

    Frame& frame = frames_[it->second];

    if (frame.isDirty)
    {
        diskManager_.writePage(frame.pageId, frame.page);
        frame.isDirty = false;
    }

    return true;
}

void BufferPoolManager::flushAllPages()
{
    for (Frame& frame : frames_)
    {
        if (frame.isOccupied && frame.isDirty)
        {
            diskManager_.writePage(frame.pageId, frame.page);
            frame.isDirty = false;
        }
    }
}

bool BufferPoolManager::acquireFrame(
    std::size_t& frameId,
    bool& fromFreeList
)
{
    if (!freeList_.empty())
    {
        frameId = freeList_.front();
        freeList_.pop_front();
        fromFreeList = true;
        return true;
    }

    fromFreeList = false;

    return replacer_.victim(frameId);
}

void BufferPoolManager::releaseFrame(
    std::size_t frameId,
    bool fromFreeList
)
{
    if (fromFreeList)
    {
        freeList_.push_front(frameId);
    }
    else
    {
        replacer_.unpin(frameId);
    }
}

void BufferPoolManager::evictFrame(std::size_t frameId)
{
    Frame& frame = frames_[frameId];

    if (!frame.isOccupied)
    {
        return;
    }

    if (frame.isDirty)
    {
        // A folha foi rabiscada: grava no caderno antes
        // de liberar o lugar, senão o dado se perde.
        diskManager_.writePage(frame.pageId, frame.page);
    }

    pageTable_.erase(frame.pageId);

    frame.page = Page{};
    frame.pageId = 0;
    frame.pinCount = 0;
    frame.isDirty = false;
    frame.isOccupied = false;
}

Page* BufferPoolManager::installPage(
    std::size_t frameId,
    std::uint64_t pageId,
    const Page& page
)
{
    Frame& frame = frames_[frameId];

    frame.page = page;
    frame.pageId = pageId;
    frame.pinCount = 1;
    frame.isDirty = false;
    frame.isOccupied = true;

    pageTable_[pageId] = frameId;
    replacer_.pin(frameId);

    return &frame.page;
}

} // namespace tinydb::storage