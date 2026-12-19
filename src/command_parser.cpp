#include "tinydb/command_parser.hpp"

#include <cctype>   // std::isspace e std::toupper
#include <vector>   // lista de tokens da linha

namespace tinydb {
namespace {

// ------------------------------------------------------------------
// Token: um pedaço da linha digitada.
//
// Exemplo: em  GRAVAR nome "Hudisson Xavier"
// os tokens são: "GRAVAR", "nome" e "Hudisson Xavier".
//
// O campo `quoted` guarda se o pedaço veio entre aspas. Isso
// importa para aceitar valor vazio: em  PUT apelido ""
// o valor é um token vazio, mas válido, porque veio entre aspas.
// ------------------------------------------------------------------
struct Token {
    std::string text;
    bool quoted = false;
};

// ------------------------------------------------------------------
// tokenize: quebra a linha em tokens, respeitando as aspas.
//
// Percorre a linha caractere por caractere:
// - espaços separam um token do outro;
// - se o token começa com aspas, tudo até a aspa de fechamento
//   é um token só, mesmo contendo espaços;
// - dentro das aspas, \" vira uma aspa de verdade e
//   \\ vira uma barra invertida de verdade.
//
// Devolve true se deu tudo certo. Se a pessoa esquecer de fechar
// as aspas, devolve false e preenche `error` com a explicação.
// ------------------------------------------------------------------
bool tokenize(const std::string& line, std::vector<Token>& tokens,
              std::string& error) {
    std::size_t i = 0;  // posição atual na linha

    while (i < line.size()) {
        // Pula os espaços entre um token e outro.
        // Assim, "  GET   nome  " funciona igual a "GET nome".
        while (i < line.size() &&
               std::isspace(static_cast<unsigned char>(line[i]))) {
            ++i;
        }
        if (i >= line.size()) break;  // só restavam espaços

        Token token;

        if (line[i] == '"') {
            // Token entre aspas: pode conter espaços.
            token.quoted = true;
            ++i;  // pula a aspa de abertura
            bool closed = false;

            while (i < line.size()) {
                if (line[i] == '\\' && i + 1 < line.size() &&
                    (line[i + 1] == '"' || line[i + 1] == '\\')) {
                    // Sequência de escape: \" ou \\
                    // Guarda só o caractere escapado.
                    token.text += line[i + 1];
                    i += 2;
                } else if (line[i] == '"') {
                    // Achou a aspa de fechamento: token pronto.
                    closed = true;
                    ++i;  // pula a aspa de fechamento
                    break;
                } else {
                    // Caractere comum dentro das aspas.
                    token.text += line[i];
                    ++i;
                }
            }

            if (!closed) {
                // Chegou ao fim da linha sem fechar as aspas.
                error = "Erro: faltou fechar as aspas do valor. "
                        "Exemplo: PUT nome \"Hudisson Xavier\"";
                return false;
            }
        } else {
            // Token sem aspas: vai até o próximo espaço.
            // É por isso que valor com espaços precisa de aspas.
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

// ------------------------------------------------------------------
// upper: devolve o texto em maiúsculas.
//
// Serve para o verbo não diferenciar maiúsculas de minúsculas:
// "put", "Put" e "PUT" viram todos "PUT" antes da comparação.
// Só mexe em letras ASCII, porque os verbos não têm acento.
// A chave NÃO passa por aqui: "nome" e "Nome" continuam sendo
// chaves diferentes.
// ------------------------------------------------------------------
std::string upper(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return out;
}

// ------------------------------------------------------------------
// invalid: monta um Command de erro, já com a mensagem pronta
// em português para ser mostrada no terminal.
// ------------------------------------------------------------------
Command invalid(const std::string& error) {
    Command cmd;
    cmd.type = Command::Type::Invalid;
    cmd.error = error;
    return cmd;
}

}  // namespace

// ------------------------------------------------------------------
// parseCommand: a função principal do parser.
//
// Recebe a linha digitada e devolve um Command preenchido.
// O caminho é:
//   1. quebra a linha em tokens (tokenize);
//   2. o primeiro token é o verbo (PUT, GRAVAR, GET...);
//   3. confere se a quantidade de argumentos está certa;
//   4. preenche type, key e value conforme o verbo.
//
// Se qualquer coisa estiver errada, devolve um Command do tipo
// Invalid com a mensagem de erro em português, em vez de lançar
// exceção: erro de digitação é esperado num terminal, não é
// falha do programa.
// ------------------------------------------------------------------
Command parseCommand(const std::string& line) {
    std::vector<Token> tokens;
    std::string error;

    // Passo 1: quebrar a linha em pedaços.
    if (!tokenize(line, tokens, error)) return invalid(error);

    // Linha em branco: não é erro, é só ignorar e mostrar o
    // prompt de novo.
    if (tokens.empty()) return Command{};  // Type::Empty

    // Passo 2: o verbo é o primeiro token, em maiúsculas.
    const std::string verb = upper(tokens[0].text);
    Command cmd;

    // Atalho para comandos que recebem só a chave:
    // GET, BUSCAR, REMOVE, REMOVER, EXISTS, EXISTE.
    // Confere se a chave veio, se não é vazia e se não sobrou
    // argumento a mais.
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

    // Atalho para comandos sem argumento nenhum:
    // COUNT, TOTAL, LIST, LISTAR, FLUSH, SALVAR, HELP, AJUDA,
    // EXIT, QUIT, SAIR.
    auto noArgs = [&](Command::Type type) {
        if (tokens.size() > 1) {
            return invalid("Erro: " + verb + " não recebe argumentos.");
        }
        cmd.type = type;
        return cmd;
    };

    // Passo 3 e 4: reconhecer o verbo e montar o Command.
    // Cada comando aceita o nome em inglês e em português:
    // os dois caem no mesmo tipo, então o resto do programa
    // nem fica sabendo em que idioma a pessoa digitou.

    // Gravar: PUT/SET/GRAVAR chave valor
    if (verb == "PUT" || verb == "SET" || verb == "GRAVAR") {
        if (tokens.size() < 3) {
            return invalid("Erro: " + verb + " precisa de chave e valor. "
                           "Exemplo: PUT nome \"Hudisson Xavier\"");
        }
        if (tokens.size() > 3) {
            // Sobrou pedaço: quase sempre é valor com espaços
            // digitado sem aspas.
            return invalid("Erro: valor com espaços precisa de aspas. "
                           "Exemplo: PUT nome \"Hudisson Xavier\"");
        }
        if (tokens[1].text.empty()) {
            return invalid("Erro: a chave não pode ser vazia.");
        }
        cmd.type = Command::Type::Put;
        cmd.key = tokens[1].text;
        cmd.value = tokens[2].text;
        return cmd;
    }

    // Buscar: GET/BUSCAR chave
    if (verb == "GET" || verb == "BUSCAR") {
        return needsKey(Command::Type::Get, "GET nome");
    }

    // Apagar: REMOVE/DEL/REMOVER/EXCLUIR chave
    if (verb == "REMOVE" || verb == "DEL" || verb == "REMOVER" ||
        verb == "EXCLUIR") {
        return needsKey(Command::Type::Remove, "REMOVE nome");
    }

    // Verificar existência: EXISTS/EXISTE chave
    if (verb == "EXISTS" || verb == "EXISTE") {
        return needsKey(Command::Type::Exists, "EXISTS nome");
    }

    // Contar registros: COUNT/TOTAL
    if (verb == "COUNT" || verb == "TOTAL") {
        return noArgs(Command::Type::Count);
    }

    // Listar chaves: LIST/LISTAR
    if (verb == "LIST" || verb == "LISTAR") {
        return noArgs(Command::Type::List);
    }

    // Salvar no disco agora: FLUSH/SALVAR
    if (verb == "FLUSH" || verb == "SALVAR") {
        return noArgs(Command::Type::Flush);
    }

    // Ajuda: HELP/AJUDA
    if (verb == "HELP" || verb == "AJUDA") {
        return noArgs(Command::Type::Help);
    }

    // Sair do terminal: EXIT/QUIT/SAIR
    if (verb == "EXIT" || verb == "QUIT" || verb == "SAIR") {
        return noArgs(Command::Type::Exit);
    }

    // Nenhum verbo conhecido: avisa e aponta para a ajuda.
    return invalid("Erro: comando desconhecido \"" + tokens[0].text +
                   "\". Digite HELP para ver os comandos.");
}

// ------------------------------------------------------------------
// helpText: o texto mostrado pelo comando HELP/AJUDA.
// Fica aqui, junto do parser, porque é ele quem conhece a lista
// de comandos aceitos.
// ------------------------------------------------------------------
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
        "Valor com espaços vai entre aspas: PUT nome \"Hudisson Xavier\"";
}

}  // namespace tinydb