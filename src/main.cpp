#include <iostream>

#include "tinydb/version.hpp"

int main()
{
    std::cout << "TinyDB iniciado!" << std::endl;
    std::cout << "Versao: " << tinydb::VERSION << std::endl;

    return 0;
}