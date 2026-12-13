#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>

#include "tinydb/key_value.hpp"
#include "tinydb/storage/buffer_pool_manager.hpp"
#include "tinydb/storage/disk_manager.hpp"
#include "tinydb/storage/heap_file.hpp"
#include "tinydb/version.hpp"

int main()
{
    try
    {
        std::cout << "TinyDB iniciado!" << std::endl;
        std::cout << "Versao: " << tinydb::VERSION << std::endl;

        std::filesystem::create_directories("data");

        const std::filesystem::path databasePath =
            "data/tinydb.db";

        tinydb::storage::DiskManager diskManager(
            databasePath.string()
        );

        tinydb::storage::BufferPoolManager bufferPool(
            16,
            diskManager
        );

        tinydb::storage::HeapFile heap(
            bufferPool,
            diskManager
        );

        const auto entries = heap.scan();

        std::optional<tinydb::storage::RecordId> foundRid;
        std::optional<tinydb::KeyValue> foundRecord;

        for (const auto& entry : entries)
        {
            const auto keyValue =
                tinydb::decodeKeyValue(entry.record);

            if (keyValue.key == "nome")
            {
                foundRid = entry.rid;
                foundRecord = keyValue;
                break;
            }
        }

        if (foundRecord.has_value())
        {
            std::cout
                << "Registro encontrado no disco: "
                << foundRecord->key << " = "
                << foundRecord->value
                << " (pagina " << foundRid->pageId
                << ", slot " << foundRid->slotId << ")"
                << std::endl;
        }
        else
        {
            std::cout
                << "Nenhum registro 'nome' encontrado. "
                << "Gravando..."
                << std::endl;

            std::string nome;

            std::cout << "\nDigite seu nome: " << std::flush;
            std::getline(std::cin, nome);
            if (nome.empty())
            {
                throw std::runtime_error(
                    "Nome nao pode ser vazio."
                );
            }
            const tinydb::KeyValue keyValue{
                "nome",
                nome
            };

            const auto rid = heap.insertRecord(
                tinydb::encodeKeyValue(keyValue)
            );

            if (!rid.has_value())
            {
                throw std::runtime_error(
                    "Nao foi possivel gravar o registro."
                );
            }

            bufferPool.flushAllPages();

            std::cout
                << "Registro gravado: "
                << keyValue.key << " = " << keyValue.value
                << " (pagina " << rid->pageId
                << ", slot " << rid->slotId << ")"
                << std::endl;

            const auto storedRecord = heap.getRecord(*rid);

            if (!storedRecord.has_value())
            {
                throw std::runtime_error(
                    "Registro gravado nao foi encontrado."
                );
            }

            const auto recovered =
                tinydb::decodeKeyValue(*storedRecord);

            std::cout
                << "Lido de volta do heap: "
                << recovered.key << " = " << recovered.value
                << std::endl;
        }

        const std::size_t totalRecords =
            entries.size() + (foundRecord.has_value() ? 0 : 1);

        std::cout
            << "Total de registros: " << totalRecords
            << " | Paginas: " << heap.numPages()
            << std::endl;

        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "Erro: " << error.what() << std::endl;
        return 1;
    }
}