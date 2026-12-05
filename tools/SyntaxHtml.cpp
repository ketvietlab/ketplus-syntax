// Prints a file's lines as HTML with token classes, as JSON, so design fixtures show exactly
// what the highlighter produces.
//
//   ketplus-syntax-html <file> [--as <path>] [--syntax <name>]
//
// --as names the path the syntax is picked for when it differs from the file read.

#include "ketplus/syntax/Highlighter.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

using namespace ketplus::syntax;

namespace {

const char* tokenName(const Token token) {
    switch (token) {
    case Token::plain: return "plain";
    case Token::keyword: return "keyword";
    case Token::string: return "string";
    case Token::number: return "number";
    case Token::type: return "type";
    case Token::comment: return "comment";
    case Token::attribute: return "attribute";
    case Token::danger: return "danger";
    case Token::added: return "added";
    case Token::changed: return "changed";
    case Token::strong: return "strong";
    case Token::secondary: return "secondary";
    case Token::declaration: return "declaration";
    case Token::function: return "function";
    case Token::property: return "property";
    case Token::constant: return "constant";
    case Token::parameter: return "parameter";
    }
    return "plain";
}

void appendEscaped(std::string& out, const std::string_view text) {
    for (const char ch : text) {
        switch (ch) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\r': break;
        default: out += ch;
        }
    }
}

void appendSpan(std::string& out, const std::string_view text, const TokenStyle& style) {
    if (text.empty()) {
        return;
    }
    if (style.token == Token::plain) {
        appendEscaped(out, text);
        return;
    }
    out += "<span class=\"tok-";
    out += tokenName(style.token);
    out += style.bold ? " tok-bold" : "";
    out += style.italic ? " tok-italic" : "";
    out += "\">";
    appendEscaped(out, text);
    out += "</span>";
}

void appendJSONString(std::string& out, const std::string_view text) {
    out += '"';
    for (const char ch : text) {
        switch (ch) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\t': out += "\\t"; break;
        default: out += ch;
        }
    }
    out += '"';
}

} // namespace

int main(int argc, char** argv) {
    std::string file;
    std::string as;
    std::string syntax;
    for (int index = 1; index < argc; ++index) {
        const std::string_view argument = argv[index];
        if (argument == "--as" && index + 1 < argc) {
            as = argv[++index];
        } else if (argument == "--syntax" && index + 1 < argc) {
            syntax = argv[++index];
        } else if (file.empty()) {
            file = argument;
        } else {
            std::cerr << "usage: ketplus-syntax-html <file> [--as <path>] [--syntax <name>]\n";
            return 2;
        }
    }
    std::ifstream input(file, std::ios::binary);
    if (file.empty() || !input) {
        std::cerr << "cannot read " << file << '\n';
        return 1;
    }
    const std::string text{std::istreambuf_iterator<char>(input), {}};
    const SyntaxDefinition* definition =
        syntax.empty() ? &definitionForPath(as.empty() ? file : as) : definitionByName(syntax);
    if (definition == nullptr) {
        std::cerr << "unknown syntax " << syntax << '\n';
        return 1;
    }

    const std::vector<TokenRun> runs = highlight(*definition, text);
    std::vector<std::string> lines(1);
    std::size_t position = 0;
    const auto emit = [&](const std::size_t end, const TokenStyle& style) {
        while (position < end) {
            const std::size_t newline = text.find('\n', position);
            const std::size_t stop = newline == std::string::npos ? end : std::min(end, newline);
            appendSpan(lines.back(), std::string_view(text).substr(position, stop - position), style);
            position = stop;
            if (position < end && text[position] == '\n') {
                lines.emplace_back();
                ++position;
            }
        }
    };
    for (const TokenRun& run : runs) {
        emit(run.start, {});
        emit(run.start + run.length, run.style);
    }
    emit(text.size(), {});
    if (lines.size() > 1 && lines.back().empty()) {
        lines.pop_back();
    }

    std::string out = "{\"syntax\":";
    appendJSONString(out, definition->name);
    out += ",\"lines\":[";
    for (std::size_t index = 0; index < lines.size(); ++index) {
        out += index == 0 ? "\n  " : ",\n  ";
        appendJSONString(out, lines[index]);
    }
    out += "\n]}\n";
    std::cout << out;
    return 0;
}
