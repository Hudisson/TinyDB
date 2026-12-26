#include "tinydb/document.hpp"

#include <cctype>
#include <charconv>
#include <cmath>
#include <sstream>

namespace tinydb
{
namespace
{

// Interpretador de documento: percorre o texto com um cursor
// (pos_) e consome pedaço por pedaço. Cada método lê uma
// parte da sintaxe e avança o cursor; quando algo não bate
// com o esperado, guarda o erro em português e devolve false.
//
// A sintaxe, em resumo:
//   documento := "{" [ campo { "," campo } ] "}"
//   campo     := nome ":" valor
//   valor     := texto | número | true | false | null | documento
class Parser
{
public:
    explicit Parser(const std::string& text) : text_(text) {}

    DocumentParseResult run()
    {
        Document document;

        if (!parseDocumentInto(document))
        {
            return {std::nullopt, error_};
        }

        skipSpaces();

        if (pos_ != text_.size())
        {
            return {std::nullopt,
                    "Erro: sobrou texto depois do documento. "
                    "Exemplo: {nome: \"Hudisson\"}"};
        }

        return {document, ""};
    }

private:
    const std::string& text_;
    std::size_t pos_ = 0;
    std::string error_;

    // Pula espaços, tabulações e quebras de linha.
    void skipSpaces()
    {
        while (pos_ < text_.size() &&
               std::isspace(
                   static_cast<unsigned char>(text_[pos_])))
        {
            ++pos_;
        }
    }

    // Olha o próximo caractere sem consumir. Devolve '\0'
    // quando o texto acabou.
    char peek()
    {
        skipSpaces();
        return pos_ < text_.size() ? text_[pos_] : '\0';
    }

    // Consome um caractere esperado, ex.: '{', ':', ','.
    bool expect(char expected, const std::string& message)
    {
        if (peek() != expected)
        {
            error_ = message;
            return false;
        }
        ++pos_;
        return true;
    }

    // Lê o nome de um campo: letra ou '_' no começo, depois
    // letras, números e '_'. Ex.: nome, cidade, UF, usuario_1.
    bool parseFieldName(std::string& name)
    {
        skipSpaces();

        if (pos_ >= text_.size() ||
            !(std::isalpha(
                  static_cast<unsigned char>(text_[pos_])) ||
              text_[pos_] == '_'))
        {
            error_ =
                "Erro: nome de campo inválido. "
                "Exemplo: {nome: \"Hudisson\"}";
            return false;
        }

        const std::size_t start = pos_;

        while (pos_ < text_.size() &&
               (std::isalnum(
                    static_cast<unsigned char>(text_[pos_])) ||
                text_[pos_] == '_'))
        {
            ++pos_;
        }

        name = text_.substr(start, pos_ - start);
        return true;
    }

    // Lê um texto entre aspas, com \" e \\ como escapes,
    // igual ao parser de comandos.
    bool parseString(std::string& out)
    {
        // O chamador já conferiu que o caractere é aspas.
        ++pos_;  // pula a aspa de abertura
        out.clear();

        while (pos_ < text_.size())
        {
            const char c = text_[pos_];

            if (c == '\\' && pos_ + 1 < text_.size() &&
                (text_[pos_ + 1] == '"' ||
                 text_[pos_ + 1] == '\\'))
            {
                out += text_[pos_ + 1];
                pos_ += 2;
            }
            else if (c == '"')
            {
                ++pos_;  // pula a aspa de fechamento
                return true;
            }
            else
            {
                out += c;
                ++pos_;
            }
        }

        error_ =
            "Erro: faltou fechar as aspas do texto. "
            "Exemplo: {nome: \"Hudisson Xavier\"}";
        return false;
    }

    // Lê um número: inteiro vira int64, com ponto vira double.
    // Ex.: 25, -3, 1.75.
    bool parseNumber(Value& out)
    {
        const std::size_t start = pos_;

        if (pos_ < text_.size() && text_[pos_] == '-')
        {
            ++pos_;
        }

        bool anyDigit = false;
        bool isDouble = false;

        while (pos_ < text_.size())
        {
            const char c = text_[pos_];

            if (std::isdigit(static_cast<unsigned char>(c)))
            {
                anyDigit = true;
                ++pos_;
            }
            else if (c == '.' && !isDouble)
            {
                isDouble = true;
                ++pos_;
            }
            else
            {
                break;
            }
        }

        if (!anyDigit)
        {
            error_ =
                "Erro: número inválido. "
                "Exemplo: {idade: 25}";
            return false;
        }

        const std::string token =
            text_.substr(start, pos_ - start);

        if (isDouble)
        {
            double value = 0.0;
            const auto result = std::from_chars(
                token.data(), token.data() + token.size(), value);

            if (result.ec != std::errc())
            {
                error_ = "Erro: número inválido: " + token;
                return false;
            }

            out = Value(value);
        }
        else
        {
            std::int64_t value = 0;
            const auto result = std::from_chars(
                token.data(), token.data() + token.size(), value);

            if (result.ec != std::errc())
            {
                error_ = "Erro: número inválido: " + token;
                return false;
            }

            out = Value(value);
        }

        return true;
    }

    // Lê uma palavra reservada: true, false ou null.
    bool parseKeyword(Value& out)
    {
        std::string word;

        if (!parseFieldName(word))
        {
            return false;
        }

        if (word == "true")
        {
            out = Value(true);
            return true;
        }
        if (word == "false")
        {
            out = Value(false);
            return true;
        }
        if (word == "null")
        {
            out = Value(nullptr);
            return true;
        }

        error_ =
            "Erro: valor inválido \"" + word +
            "\". Texto precisa de aspas. "
            "Exemplo: {cidade: \"Maceió\"}";
        return false;
    }

    // Lê um valor qualquer, decidindo pelo primeiro caractere:
    // aspas -> texto, '{' -> documento aninhado,
    // dígito ou '-' -> número, letra -> true/false/null.
    bool parseValue(Value& out)
    {
        const char c = peek();

        if (c == '"')
        {
            std::string text;
            if (!parseString(text))
            {
                return false;
            }
            out = Value(std::move(text));
            return true;
        }

        if (c == '{')
        {
            Document nested;
            if (!parseDocumentInto(nested))
            {
                return false;
            }
            out = Value(std::move(nested));
            return true;
        }

        if (std::isdigit(static_cast<unsigned char>(c)) ||
            c == '-')
        {
            return parseNumber(out);
        }

        if (std::isalpha(static_cast<unsigned char>(c)))
        {
            return parseKeyword(out);
        }

        error_ =
            "Erro: valor inválido. "
            "Exemplo: {nome: \"Hudisson\", idade: 25}";
        return false;
    }

    // Lê um documento inteiro: '{' campos separados por
    // vírgula '}'. Documento vazio {} também é aceito.
    bool parseDocumentInto(Document& document)
    {
        if (!expect('{',
                    "Erro: documento precisa começar com {. "
                    "Exemplo: {nome: \"Hudisson\"}"))
        {
            return false;
        }

        if (peek() == '}')
        {
            ++pos_;  // documento vazio
            return true;
        }

        while (true)
        {
            std::string name;
            if (!parseFieldName(name))
            {
                return false;
            }

            // Campo repetido é erro: guardar dois "nome"
            // criaria ambiguidade na hora de buscar.
            if (document.find(name) != nullptr)
            {
                error_ =
                    "Erro: campo repetido \"" + name + "\".";
                return false;
            }

            if (!expect(':',
                        "Erro: faltou ':' depois do campo \"" +
                            name +
                            "\". Exemplo: {nome: \"Hudisson\"}"))
            {
                return false;
            }

            Value value;
            if (!parseValue(value))
            {
                return false;
            }

            document.fields.emplace_back(
                std::move(name), std::move(value));

            const char next = peek();

            if (next == ',')
            {
                ++pos_;  // próximo campo
                continue;
            }

            if (next == '}')
            {
                ++pos_;  // fim do documento
                return true;
            }

            error_ =
                "Erro: esperava ',' ou '}' no documento. "
                "Exemplo: {nome: \"Hudisson\", cidade: \"Maceió\"}";
            return false;
        }
    }
};

// Escreve um texto entre aspas, escapando aspas e barras
// para o documento poder ser lido de volta igual.
std::string quoteString(const std::string& text)
{
    std::string out = "\"";

    for (const char c : text)
    {
        if (c == '"' || c == '\\')
        {
            out += '\\';
        }
        out += c;
    }

    out += '"';
    return out;
}

} // namespace

const Value* Document::find(const std::string& field) const
{
    for (const auto& [name, value] : fields)
    {
        if (name == field)
        {
            return &value;
        }
    }
    return nullptr;
}

DocumentParseResult parseDocument(const std::string& text)
{
    Parser parser(text);
    return parser.run();
}

std::string toString(const Value& value)
{
    // std::visit chama a função certa para o tipo guardado
    // no variant: é um switch de tipos, sem if encadeado.
    return std::visit(
        [](const auto& stored) -> std::string
        {
            using T = std::decay_t<decltype(stored)>;

            if constexpr (std::is_same_v<T, std::nullptr_t>)
            {
                return "null";
            }
            else if constexpr (std::is_same_v<T, bool>)
            {
                return stored ? "true" : "false";
            }
            else if constexpr (std::is_same_v<T, std::int64_t>)
            {
                return std::to_string(stored);
            }
            else if constexpr (std::is_same_v<T, double>)
            {
                std::ostringstream out;
                out << stored;
                return out.str();
            }
            else if constexpr (std::is_same_v<T, std::string>)
            {
                return quoteString(stored);
            }
            else
            {
                return toString(*stored);  // documento aninhado
            }
        },
        value.data);
}

std::string toString(const Document& document)
{
    std::string out = "{";

    bool first = true;
    for (const auto& [name, value] : document.fields)
    {
        if (!first)
        {
            out += ", ";
        }
        first = false;

        out += name;
        out += ": ";
        out += toString(value);
    }

    out += "}";
    return out;
}

} // namespace tinydb
