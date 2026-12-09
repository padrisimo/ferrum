// Command-line tests: option handling, exit codes, the dumps and the
// diagnostics format, all in-process through runCli().
// A plain main(): returns 0 on success, 1 on any failed check.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "Version.h"
#include "cli/Cli.h"

using namespace ferrum;

namespace {

int failures = 0;

#define CHECK(cond)                                                                   \
    do {                                                                              \
        if (!(cond)) {                                                                \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                               \
        }                                                                             \
    } while (false)

#define CHECK_TEXT(actual, expected)                                                       \
    do {                                                                                   \
        const std::string actualValue = (actual);                                          \
        const std::string expectedValue = (expected);                                      \
        if (actualValue != expectedValue) {                                                \
            std::fprintf(stderr, "%s:%d: CHECK_TEXT failed: %s\n--- actual ---\n%s--- expected ---\n%s---\n", \
                         __FILE__, __LINE__, #actual, actualValue.c_str(), expectedValue.c_str()); \
            ++failures;                                                                    \
        }                                                                                  \
    } while (false)

struct Result {
    int code = 0;
    std::string out;
    std::string err;
};

Result cli(const std::vector<std::string>& args, const std::string& stdinText = "") {
    std::istringstream in(stdinText);
    std::ostringstream out;
    std::ostringstream err;
    Result result;
    result.code = runCli(args, in, out, err);
    result.out = out.str();
    result.err = err.str();
    return result;
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

void testInfo() {
    Result r = cli({"--version"});
    CHECK(r.code == 0);
    CHECK_TEXT(r.out, std::string("ferrumc ") + version() + "\n");
    CHECK(r.err.empty());

    for (const char* flag : {"--help", "-h"}) {
        r = cli({flag});
        CHECK(r.code == 0);
        CHECK(contains(r.out, "Usage: ferrumc"));
        CHECK(contains(r.out, "--dump-tokens"));
        CHECK(contains(r.out, "--dump-ast"));
        CHECK(r.err.empty());
    }

    // --help wins wherever it appears.
    r = cli({"--dump-ast", "--help", "file.fe"});
    CHECK(r.code == 0 && contains(r.out, "Usage: ferrumc"));
}

void testUsageErrors() {
    Result r = cli({});
    CHECK(r.code == 2);
    CHECK(contains(r.err, "Usage: ferrumc"));
    CHECK(r.out.empty());

    r = cli({"--dump-ast"});
    CHECK(r.code == 2 && contains(r.err, "no input file"));

    r = cli({"--nope", "x.fe"});
    CHECK(r.code == 2 && contains(r.err, "unknown option '--nope'"));

    r = cli({"a.fe", "b.fe"});
    CHECK(r.code == 2 && contains(r.err, "more than one input file ('a.fe' and 'b.fe')"));

    r = cli({"/definitely/not/here.fe", "--dump-ast"});
    CHECK(r.code == 2 && contains(r.err, "cannot read '/definitely/not/here.fe'"));

    const std::string dir = std::filesystem::temp_directory_path().string();
    r = cli({"--dump-ast", dir});
    CHECK(r.code == 2 && contains(r.err, "is a directory"));
}

void testDumpTokens() {
    Result r = cli({"--dump-tokens", "-"}, "opus f() { }");
    CHECK(r.code == 0);
    CHECK_TEXT(r.out,
               "1:1      KwOpus     opus\n"
               "1:6      Ident      f\n"
               "1:7      LParen     (\n"
               "1:8      RParen     )\n"
               "1:10     LBrace     {\n"
               "1:12     RBrace     }\n"
               "1:13     Eof\n");
    CHECK(r.err.empty());

    r = cli({"--dump-tokens", "-"}, "");
    CHECK(r.code == 0);
    CHECK_TEXT(r.out, "1:1      Eof\n");

    r = cli({"--dump-tokens", "-"}, "x = \"s\" 4.5 # c\n..=");
    CHECK(r.code == 0);
    CHECK_TEXT(r.out,
               "1:1      Ident      x\n"
               "1:3      Assign     =\n"
               "1:5      StrLit     \"s\"\n"
               "1:9      FloatLit   4.5\n"
               "2:1      DotDotEq   ..=\n"
               "2:4      Eof\n");

    // Tokens before a lexical error are still printed, then the error.
    r = cli({"--dump-tokens", "-"}, "x = @");
    CHECK(r.code == 1);
    CHECK_TEXT(r.out,
               "1:1      Ident      x\n"
               "1:3      Assign     =\n");
    CHECK_TEXT(r.err, "<stdin>:1:5: error: unexpected character '@'\n");
}

void testDumpAst() {
    Result r = cli({"--dump-ast", "-"}, "opus f() { redde 1 }");
    CHECK(r.code == 0);
    CHECK_TEXT(r.out,
               "Program\n"
               "  FuncDecl f()\n"
               "    body: Block\n"
               "      Return\n"
               "        value: IntLit 1\n");
    CHECK(r.err.empty());

    r = cli({"--dump-ast", "-"}, "");
    CHECK(r.code == 0);
    CHECK_TEXT(r.out, "Program\n");

    // Syntax error: nothing on stdout, a diagnostic on stderr.
    r = cli({"--dump-ast", "-"}, "opus f() {");
    CHECK(r.code == 1);
    CHECK(r.out.empty());
    CHECK_TEXT(r.err, "<stdin>:1:11: error: expected '}' to close the block opened at 1:10, found end of file\n");

    // Lexical error in the source of --dump-ast.
    r = cli({"--dump-ast", "-"}, "fixum v = \"abc");
    CHECK(r.code == 1 && r.out.empty());
    CHECK_TEXT(r.err, "<stdin>:1:11: error: unterminated string literal\n");
}

void testBothDumps() {
    const Result r = cli({"--dump-tokens", "--dump-ast", "-"}, "opus f() { }");
    CHECK(r.code == 0);
    CHECK(contains(r.out, "1:1      KwOpus     opus\n"));
    CHECK(contains(r.out, "1:13     Eof\n\nProgram\n  FuncDecl f()\n"));

    // A lexical error stops before the tree.
    const Result bad = cli({"--dump-ast", "--dump-tokens", "-"}, "x = @");
    CHECK(bad.code == 1);
    CHECK(!contains(bad.out, "Program"));
}

void testNoDump() {
    // Valid source: code generation does not exist yet.
    Result r = cli({"-"}, "opus main() { }");
    CHECK(r.code == 1);
    CHECK(r.out.empty());
    CHECK(contains(r.err, "code generation is not implemented yet"));

    // Syntax errors are still reported first.
    r = cli({"-"}, "opus main( { }");
    CHECK(r.code == 1);
    CHECK(contains(r.err, "<stdin>:1:12: error: expected a parameter name"));
    CHECK(!contains(r.err, "code generation"));
}

void testFiles() {
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "ferrum_test_cli_input.fe";
    {
        std::ofstream file(path, std::ios::binary);
        file << "opus f() { redde 1 }\n";
    }
    Result r = cli({"--dump-ast", path.string()});
    CHECK(r.code == 0);
    CHECK(contains(r.out, "FuncDecl f()"));

    {
        std::ofstream file(path, std::ios::binary);
        file << "opus f() {\n  redde 1 +\n}\n";
    }
    r = cli({path.string(), "--dump-ast"});
    CHECK(r.code == 1);
    CHECK_TEXT(r.err, path.string() + ":3:1: error: expected an expression, found '}'\n");

    // An empty file is a valid, empty program.
    {
        std::ofstream file(path, std::ios::binary);
    }
    r = cli({"--dump-ast", path.string()});
    CHECK(r.code == 0);
    CHECK_TEXT(r.out, "Program\n");

    // A UTF-8 byte order mark and CRLF line endings are accepted.
    {
        std::ofstream file(path, std::ios::binary);
        file << "\xEF\xBB\xBF" "opus f() {\r\n}\r\n";
    }
    r = cli({"--dump-ast", path.string()});
    CHECK(r.code == 0);

    std::filesystem::remove(path);
}

}  // namespace

int main() {
    testInfo();
    testUsageErrors();
    testDumpTokens();
    testDumpAst();
    testBothDumps();
    testNoDump();
    testFiles();

    if (failures != 0) {
        std::fprintf(stderr, "test_cli: %d check(s) failed\n", failures);
        return 1;
    }
    std::printf("test_cli: all checks passed\n");
    return 0;
}
