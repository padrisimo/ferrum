#include "cli/Cli.h"

#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "Version.h"
#include "ast/ASTPrinter.h"
#include "lexer/Lexer.h"
#include "parser/Parser.h"

namespace ferrum {

namespace {

constexpr int kExitOk = 0;
constexpr int kExitSourceError = 1;
constexpr int kExitUsage = 2;
constexpr int kExitInternal = 3;

void printUsage(std::ostream& out) {
    out << "Usage: ferrumc [options] <file.fe>\n"
           "\n"
           "Options:\n"
           "  --dump-tokens   Print the token stream\n"
           "  --dump-ast      Print the syntax tree\n"
           "  --version       Print the version\n"
           "  -h, --help      Show this help\n"
           "\n"
           "Use '-' as the file to read standard input.\n"
           "Code generation is not implemented yet (Phase 2).\n";
}

std::string padRight(std::string text, std::size_t width) {
    if (text.size() < width) {
        text.append(width - text.size(), ' ');
    }
    return text;
}

/// "line:col    KindName    lexeme"
void printToken(std::ostream& out, const Token& token) {
    out << padRight(std::to_string(token.line) + ":" + std::to_string(token.column), 8) << ' ';
    if (token.kind == TokKind::Eof) {
        out << tokKindName(token.kind) << '\n';
        return;
    }
    out << padRight(tokKindName(token.kind), 10) << ' ' << token.lexeme << '\n';
}

void reportSourceError(std::ostream& err, const std::string& file, std::uint32_t line, std::uint32_t column,
                       const std::string& message) {
    err << file << ':' << line << ':' << column << ": error: " << message << '\n';
}

struct Options {
    bool dumpTokens = false;
    bool dumpAst = false;
    bool hasInput = false;
    std::string input;
};

int run(const std::vector<std::string>& args, std::istream& in, std::ostream& out, std::ostream& err) {
    if (args.empty()) {
        printUsage(err);
        return kExitUsage;
    }

    Options options;
    for (const std::string& arg : args) {
        if (arg == "-h" || arg == "--help") {
            printUsage(out);
            return kExitOk;
        }
        if (arg == "--version") {
            out << "ferrumc " << version() << '\n';
            return kExitOk;
        }
        if (arg == "--dump-tokens") {
            options.dumpTokens = true;
        } else if (arg == "--dump-ast") {
            options.dumpAst = true;
        } else if (arg.size() > 1 && arg[0] == '-') {
            err << "ferrumc: error: unknown option '" << arg << "' (see --help)\n";
            return kExitUsage;
        } else if (options.hasInput) {
            err << "ferrumc: error: more than one input file ('" << options.input << "' and '" << arg << "')\n";
            return kExitUsage;
        } else {
            options.hasInput = true;
            options.input = arg;
        }
    }
    if (!options.hasInput) {
        err << "ferrumc: error: no input file (see --help)\n";
        return kExitUsage;
    }

    // Read the source.
    const bool fromStdin = options.input == "-";
    const std::string fileName = fromStdin ? "<stdin>" : options.input;
    std::string source;
    if (fromStdin) {
        source.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    } else {
        std::error_code ec;
        if (std::filesystem::is_directory(options.input, ec)) {
            err << "ferrumc: error: '" << options.input << "' is a directory\n";
            return kExitUsage;
        }
        std::ifstream file(options.input, std::ios::binary);
        if (!file) {
            err << "ferrumc: error: cannot read '" << options.input << "'\n";
            return kExitUsage;
        }
        source.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        if (file.bad()) {
            err << "ferrumc: error: failed while reading '" << options.input << "'\n";
            return kExitUsage;
        }
    }

    // --dump-tokens: each token is printed as it is produced, so a lexical
    // error leaves the tokens before it on the screen.
    if (options.dumpTokens) {
        Lexer lexer(source);
        try {
            for (;;) {
                const Token token = lexer.next();
                printToken(out, token);
                if (token.kind == TokKind::Eof) {
                    break;
                }
            }
        } catch (const LexError& e) {
            reportSourceError(err, fileName, e.line(), e.column(), e.message());
            return kExitSourceError;
        }
    }

    // Parse for --dump-ast, and also when no dump was asked for, so that
    // syntax errors are reported either way.
    if (options.dumpAst || !options.dumpTokens) {
        try {
            const Program program = parse(source);
            if (options.dumpAst) {
                if (options.dumpTokens) {
                    out << '\n';
                }
                printAst(out, program);
            }
        } catch (const LexError& e) {
            reportSourceError(err, fileName, e.line(), e.column(), e.message());
            return kExitSourceError;
        } catch (const ParseError& e) {
            reportSourceError(err, fileName, e.line(), e.column(), e.message());
            return kExitSourceError;
        }
    }

    if (!options.dumpTokens && !options.dumpAst) {
        err << "ferrumc: error: code generation is not implemented yet (Phase 2); "
               "use --dump-tokens or --dump-ast\n";
        return kExitSourceError;
    }
    return kExitOk;
}

}  // namespace

int runCli(const std::vector<std::string>& args, std::istream& in, std::ostream& out, std::ostream& err) {
    try {
        return run(args, in, out, err);
    } catch (const std::exception& e) {
        err << "ferrumc: internal error: " << e.what() << '\n';
        return kExitInternal;
    }
}

}  // namespace ferrum
