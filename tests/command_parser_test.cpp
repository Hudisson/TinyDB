#include "tinydb/command_parser.hpp"

#include <gtest/gtest.h>

using tinydb::Command;
using tinydb::parseCommand;

TEST(CommandParserTest, PutComValorEntreAspas) {
    Command cmd = parseCommand("PUT nome \"Hudisson Xavier\"");
    EXPECT_EQ(cmd.type, Command::Type::Put);
    EXPECT_EQ(cmd.key, "nome");
    EXPECT_EQ(cmd.value, "Hudisson Xavier");
}

TEST(CommandParserTest, VerboNaoDiferenciaMaiusculas) {
    Command cmd = parseCommand("put cidade Maceio");
    EXPECT_EQ(cmd.type, Command::Type::Put);
    EXPECT_EQ(cmd.key, "cidade");
    EXPECT_EQ(cmd.value, "Maceio");
}

TEST(CommandParserTest, ChaveDiferenciaMaiusculas) {
    EXPECT_EQ(parseCommand("GET Nome").key, "Nome");
    EXPECT_EQ(parseCommand("GET nome").key, "nome");
}

TEST(CommandParserTest, AliasEmPortugues) {
    EXPECT_EQ(parseCommand("GRAVAR nome Hudisson").type, Command::Type::Put);
    EXPECT_EQ(parseCommand("BUSCAR nome").type, Command::Type::Get);
    EXPECT_EQ(parseCommand("REMOVER nome").type, Command::Type::Remove);
    EXPECT_EQ(parseCommand("EXISTE nome").type, Command::Type::Exists);
    EXPECT_EQ(parseCommand("TOTAL").type, Command::Type::Count);
    EXPECT_EQ(parseCommand("LISTAR").type, Command::Type::List);
    EXPECT_EQ(parseCommand("SALVAR").type, Command::Type::Flush);
    EXPECT_EQ(parseCommand("AJUDA").type, Command::Type::Help);
    EXPECT_EQ(parseCommand("SAIR").type, Command::Type::Exit);
}

TEST(CommandParserTest, ValorVazioEntreAspas) {
    Command cmd = parseCommand("PUT apelido \"\"");
    EXPECT_EQ(cmd.type, Command::Type::Put);
    EXPECT_EQ(cmd.value, "");
}

TEST(CommandParserTest, AspasEscapadasDentroDoValor) {
    Command cmd = parseCommand("PUT frase \"ele disse \\\"oi\\\"\"");
    EXPECT_EQ(cmd.type, Command::Type::Put);
    EXPECT_EQ(cmd.value, "ele disse \"oi\"");
}

TEST(CommandParserTest, LinhaEmBrancoEhEmpty) {
    EXPECT_EQ(parseCommand("").type, Command::Type::Empty);
    EXPECT_EQ(parseCommand("   ").type, Command::Type::Empty);
}

TEST(CommandParserTest, ErrosEmPortugues) {
    Command semValor = parseCommand("PUT nome");
    EXPECT_EQ(semValor.type, Command::Type::Invalid);
    EXPECT_NE(semValor.error.find("chave e valor"), std::string::npos);

    Command semAspas = parseCommand("PUT nome Hudisson Xavier");
    EXPECT_EQ(semAspas.type, Command::Type::Invalid);
    EXPECT_NE(semAspas.error.find("aspas"), std::string::npos);

    Command naoFechou = parseCommand("PUT nome \"Hudisson");
    EXPECT_EQ(naoFechou.type, Command::Type::Invalid);

    Command desconhecido = parseCommand("SELECT nome");
    EXPECT_EQ(desconhecido.type, Command::Type::Invalid);
    EXPECT_NE(desconhecido.error.find("HELP"), std::string::npos);
}


// Documento como valor: os espaços dentro de { } não quebram
// o comando, e o valor guardado é a forma canônica.
TEST(CommandParserTest, PutDocumento)
{
    const auto cmd = tinydb::parseCommand(
        "GRAVAR usuario:1 "
        "{nome: \"Hudisson Xavier\", cidade: \"Maceió\", UF: \"AL\"}");

    EXPECT_EQ(cmd.type, tinydb::Command::Type::Put);
    EXPECT_EQ(cmd.key, "usuario:1");
    EXPECT_EQ(cmd.value,
              "{nome: \"Hudisson Xavier\", cidade: \"Maceió\", "
              "UF: \"AL\"}");
}

// Documento aninhado também é um valor só.
TEST(CommandParserTest, PutDocumentoAninhado)
{
    const auto cmd = tinydb::parseCommand(
        "PUT usuario:1 {nome: \"Hudisson\", "
        "endereco: {cidade: \"Maceió\"}}");

    EXPECT_EQ(cmd.type, tinydb::Command::Type::Put);
    EXPECT_EQ(cmd.value,
              "{nome: \"Hudisson\", "
              "endereco: {cidade: \"Maceió\"}}");
}

// Documento com erro de sintaxe vira Invalid, com o erro
// do parser de documento em português.
TEST(CommandParserTest, PutDocumentoInvalido)
{
    const auto semAspas =
        tinydb::parseCommand("GRAVAR usuario:1 {nome: Hudisson}");
    EXPECT_EQ(semAspas.type, tinydb::Command::Type::Invalid);
    EXPECT_FALSE(semAspas.error.empty());

    const auto semFechar =
        tinydb::parseCommand("GRAVAR usuario:1 {nome: \"Hudisson\"");
    EXPECT_EQ(semFechar.type, tinydb::Command::Type::Invalid);
    EXPECT_FALSE(semFechar.error.empty());
}
