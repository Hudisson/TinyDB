#include "tinydb/command_parser.hpp"

#include <gtest/gtest.h>

using tinydb::Command;
using tinydb::parseCommand;


// Valor com espaços entre aspas vira um token só.
TEST(CommandParserTest, PutComValorEntreAspas) {
    Command cmd = parseCommand("PUT nome \"Hudisson Xavier\"");
    EXPECT_EQ(cmd.type, Command::Type::Put);
    EXPECT_EQ(cmd.key, "nome");
    EXPECT_EQ(cmd.value, "Hudisson Xavier");
}

// Verbo em minúsculas funciona igual ao em maiúsculas.
TEST(CommandParserTest, VerboNaoDiferenciaMaiusculas) {
    Command cmd = parseCommand("put cidade Maceio");
    EXPECT_EQ(cmd.type, Command::Type::Put);
    EXPECT_EQ(cmd.key, "cidade");
    EXPECT_EQ(cmd.value, "Maceio");
}

// A chave mantém as maiúsculas: "Nome" e "nome" são diferentes.
TEST(CommandParserTest, ChaveDiferenciaMaiusculas) {
    EXPECT_EQ(parseCommand("GET Nome").key, "Nome");
    EXPECT_EQ(parseCommand("GET nome").key, "nome");
}

// Todos os verbos em português caem nos mesmos tipos.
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

// Valor vazio entre aspas é aceito e continua vazio.
TEST(CommandParserTest, ValorVazioEntreAspas) {
    Command cmd = parseCommand("PUT apelido \"\"");
    EXPECT_EQ(cmd.type, Command::Type::Put);
    EXPECT_EQ(cmd.value, "");
}

// Aspas escapadas dentro do valor viram aspas de verdade.
TEST(CommandParserTest, AspasEscapadasDentroDoValor) {
    Command cmd = parseCommand("PUT frase \"ele disse \\\"oi\\\"\"");
    EXPECT_EQ(cmd.type, Command::Type::Put);
    EXPECT_EQ(cmd.value, "ele disse \"oi\"");
}

// Linha em branco não é erro: é comando vazio.
TEST(CommandParserTest, LinhaEmBrancoEhEmpty) {
    EXPECT_EQ(parseCommand("").type, Command::Type::Empty);
    EXPECT_EQ(parseCommand("   ").type, Command::Type::Empty);
}

// Erros de sintaxe voltam como Invalid, com mensagem em português.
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