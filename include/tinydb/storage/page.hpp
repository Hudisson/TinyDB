#pragma once

#include <array>
#include <cstddef>

namespace tinydb::storage
{

class Page
{
public:
    static constexpr std::size_t kPageSize = 4096;

    Page() noexcept;

    [[nodiscard]] std::byte* data() noexcept;

    [[nodiscard]] const std::byte* data() const noexcept;

    [[nodiscard]] std::size_t size() const noexcept;

private:
    std::array<std::byte, kPageSize> bytes_{};
};

} // namespace tinydb::storage  (fim)