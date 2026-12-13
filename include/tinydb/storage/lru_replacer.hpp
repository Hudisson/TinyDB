#pragma once

#include <cstddef>
#include <list>
#include <unordered_map>

namespace tinydb::storage
{

class LruReplacer
{
public:
    explicit LruReplacer(std::size_t capacity);

    bool victim(std::size_t& frameId);

    void pin(std::size_t frameId);

    void unpin(std::size_t frameId);

    [[nodiscard]] std::size_t size() const;

private:
    std::size_t capacity_;

    // Frente da lista: usado mais recentemente.
    // Fundo da lista: usado menos recentemente (próxima vítima).
    std::list<std::size_t> lruList_;

    std::unordered_map<
        std::size_t,
        std::list<std::size_t>::iterator
    > positions_;
};

} // namespace tinydb::storage