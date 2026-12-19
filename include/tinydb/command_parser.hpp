#pragma once

// Parser de comandos do TinyDB.
//
// O trabalho dele é traduzir a linha que a pessoa digita no
// terminal, por exemplo:
//
//     GRAVAR nome "Hudisson Xavier"
//
// em uma estrutura Command organizada:
//
//     type  = Put
//     key   = "nome"
//     value = "Hudisson Xavier"
//
// Repare: o parser só interpreta o texto. Ele NÃO grava, NÃO
// busca e NÃO apaga nada no banco. Quem executa o comando é o
// main, chamando os métodos da Database. Separar "interpretar"
// de "executar" deixa cada parte simples de entender e de
// testar sozinha.

#include <string>

namespace tinydb {

// Um comando já interpretado, pronto para virar uma chamada na Database.
// O parser NÃO conhece a Database: ele só traduz texto digitado em dados.
// Quem executa (put/get/remove/...) é o main. Isso deixa o parser fácil
// de testar sozinho, sem abrir arquivo nenhum.
struct Command {
    enum class Type {
        Put,     // PUT chave valor      | GRAVAR chave valor
        Get,     // GET chave            | BUSCAR chave
        Remove,  // REMOVE chave         | REMOVER chave
        Exists,  // EXISTS chave         | EXISTE chave
        Count,   // COUNT                | TOTAL
        List,    // LIST                 | LISTAR
        Flush,   // FLUSH                | SALVAR
        Help,    // HELP                 | AJUDA
        Exit,    // EXIT / QUIT          | SAIR
        Empty,   // linha em branco: ignorar
        Invalid  // erro de sintaxe: ver o campo `error`
    };

    Type type = Type::Empty;
    std::string key;    // só para Put/Get/Remove/Exists
    std::string value;  // só para Put
    std::string error;  // só para Invalid, já em português
};

// Interpreta uma linha digitada no terminal.
//
// Regras:
// - O verbo não diferencia maiúsculas: put, Put e PUT são o mesmo comando.
// - A chave diferencia: "nome" e "Nome" são chaves diferentes.
// - A chave é uma palavra só, sem espaços (ex.: usuario:1, config:tema).
// - O valor pode ter espaços se estiver entre aspas:
//       PUT nome "Hudisson Xavier"
//   Dentro das aspas, \" vira uma aspa e \\ vira uma barra invertida.
// - Verbos em inglês e em português funcionam ao mesmo tempo (aliases),
//   então a sintaxe do TinyDB não precisa escolher um idioma só.
Command parseCommand(const std::string& line);

// Texto do comando HELP/AJUDA, em português.
std::string helpText();

}  // namespace tinydb