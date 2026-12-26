#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace tinydb
{

// Documento: o valor estruturado do TinyDB, estilo MongoDB.
//
// Exemplo da sintaxe que quero aceitar no terminal:
//   {nome: "Hudisson Xavier", cidade: "Maceió", uf: "AL"}


struct Document;

// Value: um valor dentro do documento. Pode ser texto, número
// inteiro, número decimal, verdadeiro/falso, nulo ou outro
// documento aninhado. O std::variant guarda exatamente um
// desses tipos por vez, e o programa sempre sabe qual é.
struct Value
{
    using Storage = std::variant<
        std::nullptr_t,  // nulo: null
        bool,            // true / false
        std::int64_t,    // número inteiro: 25
        double,          // número decimal: 1.75
        std::string,     // texto: "Maceió"
        // Documento aninhado vai por ponteiro compartilhado:
        // um documento dentro do outro, sem tamanho infinito.
        std::shared_ptr<Document>>;

    Storage data;

    // Construtores de conveniência, para montar valores no
    // código e nos testes sem escrever std::variant toda vez.
    Value() : data(nullptr) {}
    Value(std::nullptr_t) : data(nullptr) {}
    Value(bool v) : data(v) {}
    Value(int v) : data(static_cast<std::int64_t>(v)) {}
    Value(std::int64_t v) : data(v) {}
    Value(double v) : data(v) {}
    Value(const char* v) : data(std::string(v)) {}
    Value(std::string v) : data(std::move(v)) {}
    Value(Document v);

    bool operator==(const Value& other) const;
};

// Document: lista de campos nome -> valor, na ordem em que
// foram escritos. Guardar a ordem importa para mostrar o
// documento de volta do mesmo jeito que a pessoa digitou.
struct Document
{
    std::vector<std::pair<std::string, Value>> fields;

    // Procura um campo pelo nome. Devolve nullptr se não
    // existir, para quem chama decidir o que fazer.
    const Value* find(const std::string& field) const;

    bool operator==(const Document& other) const
    {
        return fields == other.fields;
    }
};

inline Value::Value(Document v)
    : data(std::make_shared<Document>(std::move(v))) {}

inline bool Value::operator==(const Value& other) const
{
    // Documento aninhado compara o conteúdo, não o ponteiro.
    const auto* mine =
        std::get_if<std::shared_ptr<Document>>(&data);
    const auto* theirs =
        std::get_if<std::shared_ptr<Document>>(&other.data);

    if (mine != nullptr && theirs != nullptr)
    {
        return **mine == **theirs;
    }

    return data == other.data;
}

// Resultado da interpretação de um documento em texto:
// ou vem o documento pronto, ou vem o erro em português.
struct DocumentParseResult
{
    std::optional<Document> document;
    std::string error;
};

// Interpreta o texto de um documento.
// Aceita espaços livres, campos sem aspas no nome, texto entre
// aspas, números, true/false, null e documento aninhado.
// Campo repetido é erro, para não guardar ambiguidade.
DocumentParseResult parseDocument(const std::string& text);

// Escreve o documento de volta em texto, na forma canônica:
// {nome: "Hudisson Xavier", cidade: "Maceió", uf: "AL"}
std::string toString(const Document& document);
std::string toString(const Value& value);

} // namespace tinydb
