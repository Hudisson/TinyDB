#include "tinydb/storage/lru_replacer.hpp"

namespace tinydb::storage
{

LruReplacer::LruReplacer(std::size_t capacity)
    : capacity_(capacity)
{
}

bool LruReplacer::victim(std::size_t& frameId)
{
    if (lruList_.empty())
    {
        return false;
    }

    frameId = lruList_.back();

    positions_.erase(frameId);
    lruList_.pop_back();

    return true;
}

void LruReplacer::pin(std::size_t frameId)
{
    const auto it = positions_.find(frameId);

    if (it == positions_.end())
    {
        return;
    }

    lruList_.erase(it->second);
    positions_.erase(it);
}

void LruReplacer::unpin(std::size_t frameId)
{
    const auto it = positions_.find(frameId);

    if (it != positions_.end())
    {
        // Já era candidato: volta para a frente da fila,
        // pois acabou de ser usado.
        lruList_.splice(lruList_.begin(), lruList_, it->second);
        return;
    }

    if (lruList_.size() >= capacity_)
    {
        return;
    }

    lruList_.push_front(frameId);
    positions_[frameId] = lruList_.begin();
}

std::size_t LruReplacer::size() const
{
    return lruList_.size();
}

} // namespace tinydb::storage