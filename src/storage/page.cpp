#include "tinydb/storage/page.hpp"

namespace tinydb::storage
{

Page::Page() noexcept = default;

std::byte* Page::data() noexcept
{
    return bytes_.data();
}

const std::byte* Page::data() const noexcept
{
    return bytes_.data();
}

std::size_t Page::size() const noexcept
{
    return bytes_.size();
}

} // namespace tinydb::storage (fim)