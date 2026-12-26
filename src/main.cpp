#include <exception>
#include <iostream>
#include <string>

#include "tinydb/command_parser.hpp"
#include "tinydb/database.hpp"
#include "tinydb/version.hpp"

// Terminal interativo do TinyDB.
//
// Uso: ./build/tinydb [arquivo-do-banco]
// Sem argumento, usa data/tinydb.db.
//
// O laço principal é simples:
//   1. mostra o prompt "tinydb> ";
//   2. lê a linha inteira que a pessoa digitou;
//   3. o parser traduz a linha em um Command;
//   4. o switch executa o comando chamando a Database;
//   5. volta ao passo 1.
//
// O laço só termina com EXIT/SAIR ou Ctrl+D, e nos dois
// casos o banco é salvo no disco antes de fechar.
int main(int argc, char* argv[])
{
    try
    {
        // Caminho do arquivo: argumento da linha de comando
        // ou o padrão data/tinydb.db.
        const std::string filePath =
            argc > 1 ? argv[1] : "data/tinydb.db";

        tinydb::Database database(filePath);

        std::cout << "TinyDB iniciado!" << std::endl;
        std::cout << "Versao: " << tinydb::VERSION << std::endl;
        std::cout << "Arquivo: " << filePath << std::endl;
        std::cout
            << "Total de registros: " << database.size()
            << std::endl;
        std::cout
            << "Digite HELP ou AJUDA para ver os comandos."
            << std::endl;

        std::string line;

        while (true)
        {
            std::cout << "tinydb> " << std::flush;

            if (!std::getline(std::cin, line))
            {
                // Ctrl+D: salva e fecha.
                database.flush();
                std::cout << std::endl;
                break;
            }

            // O parser interpreta; quem executa é o switch.
            const tinydb::Command command =
                tinydb::parseCommand(line);

            try
            {
                switch (command.type)
                {
                case tinydb::Command::Type::Empty:
                    // Linha em branco: só mostra o prompt de novo.
                    break;

                case tinydb::Command::Type::Invalid:
                    // Erro de sintaxe: a mensagem já vem pronta
                    // do parser, em português.
                    std::cout << command.error << std::endl;
                    break;

                case tinydb::Command::Type::Help:
                    std::cout
                        << tinydb::helpText() << std::endl;
                    break;

                case tinydb::Command::Type::Put:
                    database.put(command.key, command.value);
                    std::cout << "OK" << std::endl;
                    break;

                case tinydb::Command::Type::Get:
                {
                    const auto value =
                        database.get(command.key);

                    // Documento começa com {: mostra como documento, sem aspas
                    // ao redor. Texto comum continua entre aspas.
                    if (!value->empty() && value->front() == '{')
                    {
                        std::cout << *value << '\n';
                    }
                    else
                    {
                        std::cout << '"' << *value << "\"\n";
                    }
                    break;
                }

                case tinydb::Command::Type::Remove:
                    // 1 se apagou, 0 se a chave não existia.
                    std::cout
                        << (database.remove(command.key)
                                ? 1
                                : 0)
                        << std::endl;
                    break;

                case tinydb::Command::Type::Exists:
                    // Consulta só o índice, sem ler o valor.
                    std::cout
                        << (database.exists(command.key)
                             ? 1
                            : 0)
                    << std::endl;
                    break;

                case tinydb::Command::Type::Count:
                    std::cout
                        << database.size() << std::endl;
                    break;



                case tinydb::Command::Type::List:
                {
                    // Chaves em ordem alfabética, vindas
                    // do índice em memória.
                    const auto keys = database.keys();

                    if (keys.empty())
                    {
                        std::cout << "(vazio)" << std::endl;
                    }

                    for (const auto& key : keys)
                    {
                        std::cout << key << std::endl;
                    }
                    break;
                }

                case tinydb::Command::Type::Flush:
                    database.flush();
                    std::cout << "OK" << std::endl;
                    break;

                case tinydb::Command::Type::Exit:
                    database.flush();
                    std::cout << "Até logo!" << std::endl;
                    return 0;
                }
            }
            catch (const std::exception& error)
            {
                // Um comando com erro não derruba a sessão:
                // mostra o erro e o prompt volta.
                std::cout
                    << "Erro: " << error.what()
                    << std::endl;
            }
        }

        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "Erro: " << error.what() << std::endl;
        return 1;
    }
}