
#pragma once

#include <cstdint>
#include <fstream>
#include <string>

#include "tinydb/storage/page.hpp"

namespace tinydb::storage
{

class DiskManager
{
public:
    explicit DiskManager(const std::string& filePath);

    //~DiskManager();

    void writePage(std::uint64_t pageId, const Page& page);

    void readPage(std::uint64_t pageId, Page& page);

    [[nodiscard]] std::uint64_t numPages() const; // número de páginas atual

    [[nodiscard]] std::uint64_t allocatePage(); // acrescenta uma página em branco no fim e diz o número dela

private:
    std::fstream file_;
    std::string filePath_;

    [[nodiscard]] std::streamoff calculateOffset( 
        std::uint64_t pageId
    ) const;
};

} // namespace tinydb::storage (fim)

