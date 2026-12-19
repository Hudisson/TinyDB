#include "tinydb/database.hpp"

#include <algorithm>   // std::sort, para ordenar as chaves
#include <filesystem>  // criar a pasta do arquivo do banco
#include <stdexcept>   // exceções de erro

#include "tinydb/storage/page.hpp"
#include "tinydb/storage/slotted_page.hpp"

namespace tinydb
{

// Construtor: monta as camadas na ordem e, com o heap pronto,
// reconstrói o índice a partir dos registros que já estavam
// no disco.
Database::Database(
    const std::string& filePath,
    std::size_t bufferPoolSize
)
    : diskManager_(prepareFilePath(filePath)),
      bufferPool_(bufferPoolSize, diskManager_),
      heap_(bufferPool_, diskManager_)
{
    buildIndex();
}

// put: grava ou atualiza um par chave-valor.
//
// A ordem das operações protege o valor antigo: primeiro
// codifica e confere o tamanho; só depois apaga o registro
// antigo e insere o novo. Se o valor novo for grande demais,
// a exceção acontece antes de qualquer alteração e o valor
// antigo sobrevive.
void Database::put(const std::string& key, const std::string& value)
{
    // Transforma chave e valor em bytes, no formato do codec.
    // Chave vazia é rejeitada aqui dentro.
    const auto record = encodeKeyValue(KeyValue{key, value});

    // Maior registro que cabe numa página: a página inteira,
    // menos o cabeçalho e menos a entrada do diretório.
    const std::size_t maxRecordSize =
        storage::Page::kPageSize -
        storage::SlottedPage::kHeaderSize -
        storage::SlottedPage::kSlotSize;

    if (record.size() > maxRecordSize)
    {
        throw std::length_error(
            "Record is too large to fit in a page."
        );
    }

    // Se a chave já existe, apaga o registro antigo do heap
    // e tira a entrada do índice. A atualização é
    // apagar + inserir de novo, então o RID pode mudar.
    const auto existing = index_.find(key);

    if (existing != index_.end())
    {
        heap_.deleteRecord(existing->second);
        index_.erase(existing);
    }

    // Insere o registro novo no heap, que escolhe a página.
    const auto rid = heap_.insertRecord(record);

    if (!rid.has_value())
    {
        throw std::runtime_error(
            "Failed to insert record into heap."
        );
    }

    // Registra no índice onde o registro novo foi parar.
    // Sem esta linha, a chave existiria no disco mas seria
    // invisível para as buscas.
    index_[key] = *rid;
}

// get: busca o valor pelo índice, sem varrer o heap.
std::optional<std::string> Database::get(
    const std::string& key
)
{
    const auto found = findRecord(key);

    if (!found.has_value())
    {
        return std::nullopt;  // chave não existe
    }

    return found->keyValue.value;
}

// remove: apaga do heap e do índice, mantendo os dois em
// sincronia. Devolve false se a chave não existia.
bool Database::remove(const std::string& key)
{
    const auto it = index_.find(key);

    if (it == index_.end())
    {
        return false;
    }

    const bool deleted = heap_.deleteRecord(it->second);

    if (deleted)
    {
        index_.erase(it);
    }

    return deleted;
}

// exists: só consulta o índice, sem tocar no disco.
// É a resposta do comando EXISTS/EXISTE.
bool Database::exists(const std::string& key) const
{
    return index_.find(key) != index_.end();
}

// keys: lista as chaves do índice, ordenadas.
// O unordered_map não garante ordem nenhuma, então ordenamos
// para a listagem sair sempre igual: fácil de ler no terminal
// e de conferir nos testes. É a resposta do LIST/LISTAR.
std::vector<std::string> Database::keys() const
{
    std::vector<std::string> result;
    result.reserve(index_.size());

    for (const auto& [key, rid] : index_)
    {
        (void)rid;  // aqui só a chave interessa
        result.push_back(key);
    }

    std::sort(result.begin(), result.end());

    return result;
}

// flush: manda o buffer pool gravar no disco todas as
// páginas alteradas que ainda estão só na memória.
void Database::flush()
{
    bufferPool_.flushAllPages();
}

// size: quantidade de chaves no índice. Antes era uma
// varredura do heap; agora é uma consulta direta ao mapa.
std::size_t Database::size() const
{
    return index_.size();
}

// findRecord: o coração da busca com índice.
//
// Consulta o mapa, pega o RID e lê só aquele registro no
// heap. As duas validações são rede de segurança: se o índice
// apontar para um registro que não existe, ou cuja chave é
// outra, algo está inconsistente — e um erro claro é muito
// melhor do que devolver o valor de outra chave em silêncio.
std::optional<Database::FoundRecord> Database::findRecord(
    const std::string& key
)
{
    const auto it = index_.find(key);

    if (it == index_.end())
    {
        return std::nullopt;  // chave não está no índice
    }

    const auto record = heap_.getRecord(it->second);

    if (!record.has_value())
    {
        throw std::runtime_error(
            "Index points to a missing record."
        );
    }

    KeyValue keyValue = decodeKeyValue(*record);

    if (keyValue.key != key)
    {
        throw std::runtime_error(
            "Index points to a record with a different key."
        );
    }

    return FoundRecord{it->second, keyValue};
}

// buildIndex: monta o índice na abertura do banco.
//
// Varre todos os registros vivos do heap uma única vez,
// decodifica cada um para saber a chave e guarda o par
// chave -> RID no mapa. Custa uma varredura na abertura,
// mas economiza varredura em todas as operações seguintes.
void Database::buildIndex()
{
    index_.clear();

    for (const auto& entry : heap_.scan())
    {
        const KeyValue keyValue =
            decodeKeyValue(entry.record);

        // emplace só insere se a chave ainda não estiver no
        // mapa: se houver duplicada no heap, a primeira vence,
        // que era o comportamento da varredura antiga.
        index_.emplace(keyValue.key, entry.rid);
    }
}

// prepareFilePath: se o caminho tiver pasta (ex.: data/),
// cria a pasta antes de o DiskManager tentar abrir o arquivo.
std::string Database::prepareFilePath(
    const std::string& filePath
)
{
    const std::filesystem::path path(filePath);

    if (path.has_parent_path())
    {
        std::filesystem::create_directories(
            path.parent_path()
        );
    }

    return filePath;
}

} // namespace tinydb