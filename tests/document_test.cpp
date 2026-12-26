#include "tinydb/document.hpp"

#include <memory>

#include <gtest/gtest.h>

using tinydb::Document;
using tinydb::parseDocument;
using tinydb::toString;
using tinydb::Value;

// O documento do exemplo: três campos de texto, na ordem.
TEST(DocumentTest, ParsesTextFields)
{
    const auto result = parseDocument(
        "{nome: \"Hudisson Xavier\", cidade: \"Maceió\", UF: \"AL\"}");

    ASSERT_TRUE(result.document.has_value()) << result.error;
    EXPECT_EQ(result.document->fields.size(), std::size_t{3});

    const Value* nome = result.document->find("nome");
    ASSERT_NE(nome, nullptr);
    EXPECT_EQ(*nome, Value("Hudisson Xavier"));

    const Value* uf = result.document->find("UF");
    ASSERT_NE(uf, nullptr);
    EXPECT_EQ(*uf, Value("AL"));

    EXPECT_EQ(result.document->find("idade"), nullptr);
}

// Espaços livres não mudam o documento.
TEST(DocumentTest, IgnoresExtraSpaces)
{
    const auto result = parseDocument(
        "  {  nome :  \"Hudisson\" ,  cidade:\"Maceió\" }  ");

    ASSERT_TRUE(result.document.has_value()) << result.error;
    EXPECT_EQ(result.document->fields.size(), std::size_t{2});
}

// Número inteiro, decimal, booleano e nulo têm tipos próprios.
TEST(DocumentTest, ParsesNumbersBoolAndNull)
{
    const auto result = parseDocument(
        "{idade: 25, altura: 1.75, ativo: true, apelido: null}");

    ASSERT_TRUE(result.document.has_value()) << result.error;
    EXPECT_EQ(*result.document->find("idade"), Value(25));
    EXPECT_EQ(*result.document->find("altura"), Value(1.75));
    EXPECT_EQ(*result.document->find("ativo"), Value(true));
    EXPECT_EQ(*result.document->find("apelido"), Value(nullptr));
}

// Documento dentro de documento: endereço aninhado.
TEST(DocumentTest, ParsesNestedDocument)
{
    const auto result = parseDocument(
        "{nome: \"Hudisson\", "
        "endereco: {cidade: \"Maceió\", UF: \"AL\"}}");

    ASSERT_TRUE(result.document.has_value()) << result.error;

    const Value* endereco = result.document->find("endereco");
    ASSERT_NE(endereco, nullptr);

    const auto* nested =
        std::get_if<std::shared_ptr<Document>>(&endereco->data);
    ASSERT_NE(nested, nullptr);
    EXPECT_EQ(*(*nested)->find("cidade"), Value("Maceió"));
}

// Documento vazio é válido e tem zero campos.
TEST(DocumentTest, ParsesEmptyDocument)
{
    const auto result = parseDocument("{}");

    ASSERT_TRUE(result.document.has_value()) << result.error;
    EXPECT_TRUE(result.document->fields.empty());
    EXPECT_EQ(toString(*result.document), "{}");
}

// Ler e escrever de volta devolve o mesmo documento:
// é a garantia de que guardar como texto não perde nada.
TEST(DocumentTest, RoundTripPreservesDocument)
{
    const std::string text =
        "{nome: \"Hudisson Xavier\", cidade: \"Maceió\", UF: \"AL\"}";

    const auto result = parseDocument(text);

    ASSERT_TRUE(result.document.has_value()) << result.error;
    EXPECT_EQ(toString(*result.document), text);
}

// Campo repetido é erro, com mensagem em português.
TEST(DocumentTest, RejectsDuplicateField)
{
    const auto result = parseDocument(
        "{nome: \"Hudisson\", nome: \"Outro\"}");

    EXPECT_FALSE(result.document.has_value());
    EXPECT_NE(result.error.find("repetido"), std::string::npos);
}

// Erros de sintaxe voltam como erro, não como exceção:
// falta de aspas, falta de fechar chave e texto sem aspas.
TEST(DocumentTest, RejectsInvalidSyntax)
{
    EXPECT_FALSE(parseDocument("{nome: Hudisson}")
                     .document.has_value());
    EXPECT_FALSE(parseDocument("{nome: \"Hudisson\"")
                     .document.has_value());
    EXPECT_FALSE(parseDocument("nome: \"Hudisson\"")
                     .document.has_value());
    EXPECT_FALSE(parseDocument("{nome \"Hudisson\"}")
                     .document.has_value());
    EXPECT_FALSE(parseDocument("{nome: \"Hudisson\"} sobra")
                     .document.has_value());
}
