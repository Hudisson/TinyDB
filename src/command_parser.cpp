#include "tinydb/command_parser.hpp"

#include "tinydb/document.hpp"

#include <cctype>
#include <vector>

namespace tinydb {

namespace {

// Um pedaço da linha: o texto e se ele veio entre aspas.
// Saber das aspas importa para aceitar valor vazio: PUT apelido ""
struct Token {
    std::string text;
    bool quoted = false;
};

// Quebra a linha em tokens respeitando as aspas.
// Devolve false (e preenche `error`) se uma aspa não for fechada.
bool tokenize(const std::string& line, std::vector<Token>& tokens,
              std::string& error) {
    std::size_t i = 0;
    while (i < line.size()) {
        // Pula espaços entre tokens.
        while (i < line.size() &&
               std::isspace(static_cast<unsigned char>(line[i]))) {
            ++i;
        }
        if (i >= line.size()) break;

        Token token;
        if (line[i] == '{') {
            // Documento: { ... } é um token só, mesmo com
            // espaços dentro. Contamos as chaves para aceitar
            // documento aninhado, e ignoramos chaves que
            // estejam dentro de um texto entre aspas.
            const std::size_t start = i;
            int depth = 0;
            bool inString = false;
            bool closed = false;
            while (i < line.size()) {
                const char c = line[i];
                if (inString) {
                    if (c == '\\' && i + 1 < line.size()) {
                        i += 2;  // escape dentro do texto
                        continue;
                    }
                    if (c == '"') inString = false;
                } else if (c == '"') {
                    inString = true;
                } else if (c == '{') {
                    ++depth;
                } else if (c == '}') {
                    --depth;
                    if (depth == 0) {
                        ++i;  // pula a chave de fechamento
                        closed = true;
                        break;
                    }
                }
                ++i;
            }
            if (!closed) {
                error = "Erro: faltou fechar o documento com }. "
                        "Exemplo: GRAVAR usuario:1 "
                        "{nome: \"Hudisson Xavier\"}";
                return false;
            }
            token.text = line.substr(start, i - start);
        } else if (line[i] == '"') {
            token.quoted = true;
            ++i;  // pula a aspa de abertura
            bool closed = false;
            while (i < line.size()) {
                if (line[i] == '\\' && i + 1 < line.size() &&
                    (line[i + 1] == '"' || line[i + 1] == '\\')) {
                    token.text += line[i + 1];
                    i += 2;
                } else if (line[i] == '"') {
                    closed = true;
                    ++i;  // pula a aspa de fechamento
                    break;
                } else {
                    token.text += line[i];
                    ++i;
                }
            }
            if (!closed) {
                error = "Erro: faltou fechar as aspas do valor. "
                        "Exemplo: PUT nome \"Hudisson Xavier\"";
                return false;
            }
        } else {
            while (i < line.size() &&
                   !std::isspace(static_cast<unsigned char>(line[i]))) {
                token.text += line[i];
                ++i;
            }
        }
        tokens.push_back(token);
    }
    return true;
}

// Verbo em maiúsculas, para PUT/put/Put caírem no mesmo caso.
// (Só ASCII: os verbos não têm acento.)
std::string upper(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return out;
}

Command invalid(const std::string& error) {
    Command cmd;
    cmd.type = Command::Type::Invalid;
    cmd.error = error;
    return cmd;
}

}  // namespace

Command parseCommand(const std::string& line) {
    std::vector<Token> tokens;
    std::string error;
    if (!tokenize(line, tokens, error)) return invalid(error);
    if (tokens.empty()) return Command{};  // Empty

    const std::string verb = upper(tokens[0].text);
    Command cmd;

    auto needsKey = [&](Command::Type type, const std::string& example) {
        if (tokens.size() < 2 || tokens[1].text.empty()) {
            return invalid("Erro: " + verb + " precisa de uma chave. "
                           "Exemplo: " + example);
        }
        if (tokens.size() > 2) {
            return invalid("Erro: " + verb + " recebe só a chave. "
                           "Exemplo: " + example);
        }
        cmd.type = type;
        cmd.key = tokens[1].text;
        return cmd;
    };

    auto noArgs = [&](Command::Type type) {
        if (tokens.size() > 1) {
            return invalid("Erro: " + verb + " não recebe argumentos.");
        }
        cmd.type = type;
        return cmd;
    };

    if (verb == "PUT" || verb == "SET" || verb == "GRAVAR") {
        if (tokens.size() < 3) {
            return invalid("Erro: " + verb + " precisa de chave e valor. "
                           "Exemplo: PUT nome \"Hudisson Xavier\"");
        }
        if (tokens.size() > 3) {
            return invalid("Erro: valor com espaços precisa de aspas. "
                           "Exemplo: PUT nome \"Hudisson Xavier\"");
        }
        if (tokens[1].text.empty()) {
            return invalid("Erro: a chave não pode ser vazia.");
        }
        cmd.type = Command::Type::Put;
        cmd.key = tokens[1].text;
        cmd.value = tokens[2].text;

        // Valor começando com { é documento: valida com o
        // parser de documento e guarda na forma canônica,
        // para o BUSCAR devolver sempre do mesmo jeito.
        // Por dentro, continua sendo o valor texto do par
        // chave-valor: o armazenamento não muda.
        if (!cmd.value.empty() && cmd.value.front() == '{') {
            const auto parsed = parseDocument(cmd.value);
            if (!parsed.document.has_value()) {
                return invalid(parsed.error);
            }
            cmd.value = toString(*parsed.document);
        }
        return cmd;
    }
    if (verb == "GET" || verb == "BUSCAR") {
        return needsKey(Command::Type::Get, "GET nome");
    }
    if (verb == "REMOVE" || verb == "DEL" || verb == "REMOVER" ||
        verb == "EXCLUIR") {
        return needsKey(Command::Type::Remove, "REMOVE nome");
    }
    if (verb == "EXISTS" || verb == "EXISTE") {
        return needsKey(Command::Type::Exists, "EXISTS nome");
    }
    if (verb == "COUNT" || verb == "TOTAL") {
        return noArgs(Command::Type::Count);
    }
    if (verb == "LIST" || verb == "LISTAR") {
        return noArgs(Command::Type::List);
    }
    if (verb == "FLUSH" || verb == "SALVAR") {
        return noArgs(Command::Type::Flush);
    }
    if (verb == "HELP" || verb == "AJUDA") {
        return noArgs(Command::Type::Help);
    }
    if (verb == "EXIT" || verb == "QUIT" || verb == "SAIR") {
        return noArgs(Command::Type::Exit);
    }

    return invalid("Erro: comando desconhecido \"" + tokens[0].text +
                   "\". Digite HELP para ver os comandos.");
}

std::string helpText() {
    return
        "Comandos do TinyDB (inglês e português funcionam):\n"
        "  PUT chave valor        GRAVAR chave valor\n"
        "  GET chave              BUSCAR chave\n"
        "  REMOVE chave           REMOVER chave\n"
        "  EXISTS chave           EXISTE chave\n"
        "  COUNT                  TOTAL\n"
        "  LIST                   LISTAR\n"
        "  FLUSH                  SALVAR\n"
        "  HELP                   AJUDA\n"
        "  EXIT                   SAIR\n"
        "Valor com espaços vai entre aspas: PUT nome \"Hudisson Xavier\"\n"
        "Documento: GRAVAR usuario:1 {nome: \"Hudisson Xavier\", cidade: \"Maceió\", UF: \"AL\"}";
}

}  // namespace tinydb
