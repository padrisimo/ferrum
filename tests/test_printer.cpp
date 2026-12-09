// AST printer tests: the exact text of --dump-ast for every node kind, type
// formatting, string escaping, float formatting and the depth limit.
// A plain main(): returns 0 on success, 1 on any failed check.

#include <cstddef>
#include <cstdio>
#include <sstream>
#include <string>

#include "ast/ASTPrinter.h"
#include "parser/Parser.h"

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

std::string dump(const std::string& source) {
    std::ostringstream out;
    printAst(out, parse(source));
    return out.str();
}

/// The dump of `fixum v = <expression>`, without the wrapper lines.
std::string dumpExpr(const std::string& expression) {
    const std::string full = dump("fixum v = " + expression);
    const std::string header = "Program\n  VarDecl fixum v\n    init: ";
    CHECK(full.compare(0, header.size(), header) == 0);
    // Re-indent: drop the 4 spaces of the wrapper from every line after the header.
    std::string out;
    std::istringstream lines(full.substr(header.size()));
    std::string line;
    bool first = true;
    while (std::getline(lines, line)) {
        out += first ? line : line.substr(line.size() >= 4 ? 4 : line.size());
        out += '\n';
        first = false;
    }
    return out;
}

void testEmptyAndSmall() {
    CHECK_TEXT(dump(""), "Program\n");
    CHECK_TEXT(dump("opus f() { }"),
               "Program\n"
               "  FuncDecl f()\n"
               "    body: Block\n");
    CHECK_TEXT(dump("opus suma(a: i32, b: i32) -> i32 { redde a + b }"),
               "Program\n"
               "  FuncDecl suma(a: i32, b: i32) -> i32\n"
               "    body: Block\n"
               "      Return\n"
               "        value: Binary +\n"
               "          Ident a\n"
               "          Ident b\n");
}

void testDeclarations() {
    CHECK_TEXT(dump("importa \"std/fs\"\n"
                    "palam forma Punto { x: f64, y: ?*f64 }\n"
                    "forma Vacia { }\n"
                    "foris opus abs(x: i32) -> i32\n"
                    "palam opus g() { }\n"
                    "palam fixum NOMBRE: str = \"ferrum\"\n"
                    "fixum MAX = 10\n"),
               "Program\n"
               "  ImportDecl \"std/fs\"\n"
               "  StructDecl public Punto\n"
               "    Field x: f64\n"
               "    Field y: ?*f64\n"
               "  StructDecl Vacia\n"
               "  FuncDecl extern abs(x: i32) -> i32\n"
               "  FuncDecl public g()\n"
               "    body: Block\n"
               "  VarDecl public fixum NOMBRE: str\n"
               "    init: StrLit \"ferrum\"\n"
               "  VarDecl fixum MAX\n"
               "    init: IntLit 10\n");
}

void testStatements() {
    CHECK_TEXT(dump("opus f() {\n"
                    "  mut n: i32 = 0\n"
                    "  x = 5\n"
                    "  a[0] = 1\n"
                    "  g(1)\n"
                    "  dum n < 3 { perge }\n"
                    "  per i in 0..10 { rumpe }\n"
                    "  audax { redde }\n"
                    "  { }\n"
                    "}"),
               "Program\n"
               "  FuncDecl f()\n"
               "    body: Block\n"
               "      VarDecl mut n: i32\n"
               "        init: IntLit 0\n"
               "      AssignOrDecl x\n"
               "        value: IntLit 5\n"
               "      Assign\n"
               "        target: Index\n"
               "          base: Ident a\n"
               "          index: IntLit 0\n"
               "        value: IntLit 1\n"
               "      ExprStmt\n"
               "        Call\n"
               "          callee: Ident g\n"
               "          arg: IntLit 1\n"
               "      While\n"
               "        cond: Binary <\n"
               "          Ident n\n"
               "          IntLit 3\n"
               "        body: Block\n"
               "          Continue\n"
               "      For i\n"
               "        iterable: Range ..\n"
               "          start: IntLit 0\n"
               "          end: IntLit 10\n"
               "        body: Block\n"
               "          Break\n"
               "      Audax\n"
               "        body: Block\n"
               "          Return\n"
               "      Block\n");

    CHECK_TEXT(dump("opus f() { si a { redde 1 } aliter si b { redde 2 } aliter { redde } }"),
               "Program\n"
               "  FuncDecl f()\n"
               "    body: Block\n"
               "      If\n"
               "        cond: Ident a\n"
               "        then: Block\n"
               "          Return\n"
               "            value: IntLit 1\n"
               "        else: If\n"
               "          cond: Ident b\n"
               "          then: Block\n"
               "            Return\n"
               "              value: IntLit 2\n"
               "          else: Block\n"
               "            Return\n");

    CHECK_TEXT(dump("opus f() { exitus libera(p)  exitus g(a, 1) }"),
               "Program\n"
               "  FuncDecl f()\n"
               "    body: Block\n"
               "      Exit\n"
               "        callee: Builtin libera\n"
               "        arg: Ident p\n"
               "      Exit\n"
               "        callee: Ident g\n"
               "        arg: Ident a\n"
               "        arg: IntLit 1\n");
}

void testExpressions() {
    CHECK_TEXT(dumpExpr("-a"), "Unary -\n  Ident a\n");
    CHECK_TEXT(dumpExpr("!a"), "Unary !\n  Ident a\n");
    CHECK_TEXT(dumpExpr("~a"), "Unary ~\n  Ident a\n");
    CHECK_TEXT(dumpExpr("*p"), "Unary *\n  Ident p\n");
    CHECK_TEXT(dumpExpr("&x"), "Unary &\n  Ident x\n");
    CHECK_TEXT(dumpExpr("a + b * c"),
               "Binary +\n"
               "  Ident a\n"
               "  Binary *\n"
               "    Ident b\n"
               "    Ident c\n");
    CHECK_TEXT(dumpExpr("a && b || c"),
               "Binary ||\n"
               "  Binary &&\n"
               "    Ident a\n"
               "    Ident b\n"
               "  Ident c\n");
    CHECK_TEXT(dumpExpr("n ut *u8"), "Cast -> *u8\n  Ident n\n");
    CHECK_TEXT(dumpExpr("f(x)?"),
               "Propagate\n"
               "  Call\n"
               "    callee: Ident f\n"
               "    arg: Ident x\n");
    CHECK_TEXT(dumpExpr("a.b[i]"),
               "Index\n"
               "  base: Member .b\n"
               "    Ident a\n"
               "  index: Ident i\n");
    CHECK_TEXT(dumpExpr("cofre(?*u8, n)"), "Alloc ?*u8\n  count: Ident n\n");
    CHECK_TEXT(dumpExpr("libera(p)"),
               "Call\n"
               "  callee: Builtin libera\n"
               "  arg: Ident p\n");
    CHECK_TEXT(dumpExpr("verum"), "BoolLit verum\n");
    CHECK_TEXT(dumpExpr("falsum"), "BoolLit falsum\n");
    CHECK_TEXT(dumpExpr("nihil"), "NihilLit\n");
    CHECK_TEXT(dumpExpr("42"), "IntLit 42\n");
    CHECK_TEXT(dumpExpr("18446744073709551615"), "IntLit 18446744073709551615\n");
}

void testRanges() {
    const std::string inclusive = dump("opus f() { per i in a..=b { } }");
    CHECK(inclusive.find("iterable: Range ..=\n") != std::string::npos);
    CHECK(inclusive.find("start: Ident a\n") != std::string::npos);
    CHECK(inclusive.find("end: Ident b\n") != std::string::npos);
}

void testFloats() {
    CHECK_TEXT(dumpExpr("2.5"), "FloatLit 2.5\n");
    CHECK_TEXT(dumpExpr("0.1"), "FloatLit 0.1\n");
    CHECK_TEXT(dumpExpr("1e3"), "FloatLit 1000\n");
    CHECK_TEXT(dumpExpr("3.141592653589793"), "FloatLit 3.141592653589793\n");
    CHECK_TEXT(dumpExpr("1e300"), "FloatLit 1e+300\n");
    CHECK_TEXT(dumpExpr("1e-7"), "FloatLit 1e-07\n");
    // The text always reads back as the same double.
    CHECK_TEXT(dumpExpr("0.30000000000000004"), "FloatLit 0.30000000000000004\n");
}

void testStrings() {
    CHECK_TEXT(dumpExpr(R"fe("hola")fe"), "StrLit \"hola\"\n");
    CHECK_TEXT(dumpExpr(R"fe("")fe"), "StrLit \"\"\n");
    // Escapes are decoded by the parser and re-escaped by the printer.
    CHECK_TEXT(dumpExpr(R"fe("a\tb\nc\r\0")fe"), "StrLit \"a\\tb\\nc\\r\\0\"\n");
    CHECK_TEXT(dumpExpr(R"fe("q\"b\\")fe"), "StrLit \"q\\\"b\\\\\"\n");
    CHECK_TEXT(dumpExpr(R"fe("\x01\x7f\x41")fe"), "StrLit \"\\x01\\x7FA\"\n");
    CHECK_TEXT(dumpExpr(R"fe("\{x\}")fe"), "StrLit \"{x}\"\n");
    // UTF-8 text is shown as is.
    CHECK_TEXT(dumpExpr("\"se\xC3\xB1" "or\""), "StrLit \"se\xC3\xB1" "or\"\n");
}

void testTypeToString() {
    const Program program = parse("fixum a: []?*Punto = 0 fixum b: *[]str = 0 fixum c: vacuum = 0");
    const char* expected[] = {"[]?*Punto", "*[]str", "vacuum"};
    for (std::size_t i = 0; i < 3; ++i) {
        CHECK_TEXT(typeToString(*cast<VarDecl>(*program.items[i]).type), expected[i]);
    }
}

void testDepthLimit() {
    // 160 nested `si` blocks print 2 levels each, past the 300-level limit.
    std::string source = "opus f() { ";
    for (int i = 0; i < 160; ++i) {
        source += "si a { ";
    }
    for (int i = 0; i < 160; ++i) {
        source += "} ";
    }
    source += "}";

    const std::string out = dump(source);
    CHECK(out.find("<nested too deeply to print>") != std::string::npos);

    std::size_t lines = 0;
    std::size_t longest = 0;
    std::size_t current = 0;
    for (const char c : out) {
        if (c == '\n') {
            ++lines;
            longest = current > longest ? current : longest;
            current = 0;
        } else {
            ++current;
        }
    }
    CHECK(lines < 700);
    CHECK(longest < 700);  // indentation is capped, so lines stay short
}

}  // namespace

int main() {
    testEmptyAndSmall();
    testDeclarations();
    testStatements();
    testExpressions();
    testRanges();
    testFloats();
    testStrings();
    testTypeToString();
    testDepthLimit();

    if (failures != 0) {
        std::fprintf(stderr, "test_printer: %d check(s) failed\n", failures);
        return 1;
    }
    std::printf("test_printer: all checks passed\n");
    return 0;
}
