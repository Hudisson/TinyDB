
#include "tinydb/storage/disk_manager.hpp"

#include <fstream>
#include <limits>
#include <stdexcept>

namespace tinydb::storage {

DiskManager::DiskManager(const std::string &filePath) : filePath_(filePath) {
  // Primeiro, tenta abrir um arquivo existente.
  file_.open(filePath_, std::ios::binary | std::ios::in | std::ios::out);

  // Se não existir, tenta criá-lo.
  if (!file_.is_open()) {
    file_.clear();

    std::ofstream createFile(filePath_,
                             std::ios::binary | std::ios::out | std::ios::app);

    if (!createFile.is_open()) {
      throw std::runtime_error("Failed to create database file: " + filePath_);
    }

    createFile.close();

    // Abre novamente para leitura e escrita.
    file_.open(filePath_, std::ios::binary | std::ios::in | std::ios::out);
  }

  if (!file_.is_open()) {
    throw std::runtime_error("Failed to open database file: " + filePath_);
  }
}

std::streamoff DiskManager::calculateOffset(std::uint64_t pageId) const {
  const auto maxOffset = std::numeric_limits<std::streamoff>::max();

  const auto maxPageId =
      static_cast<std::uint64_t>(maxOffset) / Page::kPageSize;

  if (pageId > maxPageId) {
    throw std::overflow_error("Page ID exceeds maximum supported offset.");
  }

  return static_cast<std::streamoff>(pageId * Page::kPageSize);
}

// Implementação do método de escrita
void DiskManager::writePage(
    std::uint64_t pageId,
    const Page& page
)
{
    const auto offset = calculateOffset(pageId);

    file_.clear();

    file_.seekp(offset, std::ios::beg);

    if (!file_)
    {
        throw std::runtime_error(
            "Failed to seek database file for writing."
        );
    }

    file_.write(
        reinterpret_cast<const char*>(page.data()),
        static_cast<std::streamsize>(page.size())
    );

    if (!file_)
    {
        throw std::runtime_error(
            "Failed to write page to database file."
        );
    }

    file_.flush();

    if (!file_)
    {
        throw std::runtime_error(
            "Failed to flush database file."
        );
    }
}

// Implementação do método de leitura 
void DiskManager::readPage(
    std::uint64_t pageId,
    Page& page
)
{
    const auto offset = calculateOffset(pageId);

    file_.clear();

    file_.seekg(offset, std::ios::beg);

    if (!file_)
    {
        throw std::runtime_error(
            "Failed to seek database file for reading."
        );
    }

    Page loadedPage;

    file_.read(
        reinterpret_cast<char*>(loadedPage.data()),
        static_cast<std::streamsize>(loadedPage.size())
    );

    if (file_.gcount() !=
        static_cast<std::streamsize>(loadedPage.size()))
    {
        throw std::runtime_error(
            "Failed to read complete page from database file."
        );
    }

    page = loadedPage;
}



} // namespace tinydb::storage
