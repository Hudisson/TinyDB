# TinyDB — banco de dados NoSQL em C++

> **Em desenvolvimento.** Projeto pessoal de estudo: um banco de dados NoSQL
> chave-valor construído do zero em C++20 para entender, na prática, como
> sistemas de armazenamento funcionam por dentro.

Em vez de usar um banco pronto, o TinyDB implementa cada camada manualmente:
as páginas gravadas em disco, o cache de páginas em memória, a organização
dos registros dentro de cada página e a API chave-valor que fica por cima de
tudo isso.

## O que já funciona

- **Camada de disco** — páginas fixas de 4096 bytes, leitura e escrita por ID
  de página, alocação de páginas novas no fim do arquivo.
- **Buffer pool com LRU** — cache de páginas em memória com pin/unpin,
  despejo da página menos recentemente usada e escrita de volta (writeback)
  das páginas modificadas.
- **Slotted pages** — registros de tamanho variável dentro da página, com
  diretório de slots, inserção, leitura, remoção e reuso de slot apagado.
- **Heap file** — arquivo de registros sobre o buffer pool, com inserção
  first-fit, leitura e remoção por RID (pageId + slotId) e varredura dos
  registros vivos.
- **Codec chave-valor** — serialização binária de pares chave-valor com
  validação de tamanho e de dados truncados.
- **API `Database`** — `put`, `get`, `remove`, `flush` e `size`, escondendo
  todas as camadas abaixo de quem usa o banco.

## Arquitetura

```
Database            API chave-valor: put / get / remove / flush / size
   │
HeapFile            registros por RID, varredura, inserção first-fit
   │
SlottedPage         registros de tamanho variável dentro da página
   │
BufferPoolManager   cache de páginas em memória, despejo LRU, writeback
   │
DiskManager         páginas de 4096 bytes no arquivo em disco
```

## Como compilar e testar

Requisitos: compilador com suporte a C++20 e CMake.

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Para rodar a demonstração:

```bash
./build/tinydb
```

## Tecnologias

- C++20
- CMake
- GoogleTest

## Próximos passos

- [x] Índice em memória (chave → RID), reconstruído ao abrir o banco
- [x] Parser de comandos no terminal (estilo `PUT` / `GET` / `REMOVE`)
- [ ] Compactação de páginas com registros removidos
- [ ] Índice persistente em disco (árvore B+)
- [ ] Durabilidade com `fsync` e recuperação após falha
