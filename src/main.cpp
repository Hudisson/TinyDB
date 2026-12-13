#include <exception>
#include <iostream>
#include <stdexcept>
#include <string>

#include "tinydb/database.hpp"
#include "tinydb/version.hpp"

int main()
{
    try
    {
        std::cout << "TinyDB iniciado!" << std::endl;
        std::cout << "Versao: " << tinydb::VERSION << std::endl;

        tinydb::Database database("data/tinydb.db");

        const auto existing = database.get("nome");

        if (existing.has_value())
        {
            std::cout
                << "Registro encontrado no disco: nome = "
                << *existing
                << std::endl;
        }
        else
        {
            std::string nome;

            std::cout << "\nDigite seu nome: " << std::flush;
            std::getline(std::cin, nome);

            if (nome.empty())
            {
                throw std::runtime_error(
                    "Nome nao pode ser vazio."
                );
            }

            database.put("nome", nome);
            database.flush();

            std::cout
                << "Registro gravado e lido de volta: nome = "
                << database.get("nome").value()
                << std::endl;
        }

        std::cout
            << "Total de registros: " << database.size()
            << std::endl;

        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "Erro: " << error.what() << std::endl;
        return 1;
    }
}