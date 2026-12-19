#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <unordered_map>  // o índice em memória
#include <vector>         // lista de chaves do keys()

#include "tinydb/key_value.hpp"
#include "tinydb/storage/buffer_pool_manager.hpp"
#include "tinydb/storage/disk_manager.hpp"
#include "tinydb/storage/heap_file.hpp"

namespace tinydb
{

// Database: a porta de entrada do TinyDB.
//
// Quem usa só conhece chave e valor: put, get, remove.
// Por dentro, ela organiza as camadas de armazenamento:
//   DiskManager       -> lê e grava páginas no arquivo
//   BufferPoolManager -> cache de páginas na memória
//   HeapFile          -> coleção de registros nas páginas
//   index_            -> mapa chave -> endereço do registro
class Database
{
public:
    // Abre o banco no arquivo indicado, criando o arquivo e as
    // pastas do caminho se ainda não existirem. Na abertura, o
    // índice é reconstruído varrendo os registros guardados.
    explicit Database(
        const std::string& filePath,
        std::size_t bufferPoolSize = 16
    );

    // Banco aberto não se copia: duas cópias teriam índices
    // divergentes sobre o mesmo arquivo.
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    // Grava o par chave-valor. Se a chave já existir, o valor
    // antigo é substituído (upsert).
    void put(
        const std::string& key,
        const std::string& value
    );

    // Busca o valor da chave. Devolve std::nullopt se a chave
    // não existir; valor vazio gravado volta como "" presente,
    // que é diferente de chave inexistente.
    std::optional<std::string> get(const std::string& key);

    // Apaga a chave. Devolve true se ela existia.
    bool remove(const std::string& key);

    // Diz se a chave existe, sem precisar ler o valor.
    // Alimenta o comando EXISTS/EXISTE do terminal.
    [[nodiscard]] bool exists(const std::string& key) const;

    // Todas as chaves guardadas, em ordem alfabética.
    // Alimenta o comando LIST/LISTAR do terminal.
    [[nodiscard]] std::vector<std::string> keys() const;

    // Força a gravação no disco de tudo que está no cache.
    void flush();

    // Quantidade de registros guardados.
    [[nodiscard]] std::size_t size() const;

private:
    // Um registro encontrado: onde ele mora (rid) e o conteúdo
    // já decodificado (keyValue).
    struct FoundRecord
    {
        storage::RecordId rid;
        KeyValue keyValue;
    };

    // Procura a chave pelo índice e lê o registro no heap.
    std::optional<FoundRecord> findRecord(
        const std::string& key
    );

    // Reconstrói o índice varrendo o heap uma única vez.
    // É a antiga busca por varredura, acontecendo só na
    // abertura em vez de em cada operação.
    void buildIndex();

    // Garante que a pasta do arquivo existe antes de abrir.
    static std::string prepareFilePath(
        const std::string& filePath
    );

    // A ordem de declaração importa: os membros nascem de cima
    // para baixo e morrem de baixo para cima. Assim, o heap
    // morre antes do buffer pool, que morre antes do disco —
    // ninguém usa um objeto já destruído.
    storage::DiskManager diskManager_;
    storage::BufferPoolManager bufferPool_;
    storage::HeapFile heap_;

    // Índice em memória: chave -> RID do registro.
    // Troca memória RAM por velocidade: cada chave ocupa um
    // espaço no mapa, mas a busca deixa de varrer o banco
    // inteiro. Precisa ser mantido em sincronia em toda
    // escrita: put registra, remove tira.
    std::unordered_map<std::string, storage::RecordId> index_;
};

} // namespace tinydb