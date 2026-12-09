#include "ast/ASTPrinter.h"

#include <cstdio>
#include <cstdlib>

namespace ferrum {

namespace {

constexpr int kMaxPrintDepth = 300;

/// A decoded string value in double quotes, with control characters and the
/// quote/backslash escaped so that every value fits on one line.
std::string quote(const std::string& value) {
    static const char digits[] = "0123456789ABCDEF";
    std::string out = "\"";
    for (const char c : value) {
        const auto byte = static_cast<unsigned char>(c);
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\t':
            out += "\\t";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\0':
            out += "\\0";
            break;
        default:
            if (byte < 0x20 || byte == 0x7F) {
                out += "\\x";
                out += digits[byte >> 4];
                out += digits[byte & 0x0F];
            } else {
                out += c;  // printable ASCII and UTF-8 bytes
            }
        }
    }
    return out + "\"";
}

/// The shortest "%g" form that reads back as exactly the same double.
std::string formatDouble(double value) {
    char buffer[40];
    for (int precision = 6; precision <= 17; ++precision) {
        std::snprintf(buffer, sizeof buffer, "%.*g", precision, value);
        if (std::strtod(buffer, nullptr) == value) {
            break;
        }
    }
    return buffer;
}

class Printer {
public:
    explicit Printer(std::ostream& out) : out_(out) {}

    void program(const Program& program) {
        line(0, nullptr, "Program");
        for (const StmtPtr& item : program.items) {
            stmt(*item, 1, nullptr);
        }
    }

private:
    void line(int depth, const char* label, const std::string& text) {
        out_ << std::string(static_cast<std::size_t>(depth) * 2, ' ');
        if (label != nullptr) {
            out_ << label << ": ";
        }
        out_ << text << '\n';
    }

    /// True (after printing a marker) if `depth` is past the limit.
    bool tooDeep(int depth, const char* label) {
        if (depth <= kMaxPrintDepth) {
            return false;
        }
        line(kMaxPrintDepth, label, "<nested too deeply to print>");
        return true;
    }

    void block(const BlockStmt& b, int depth, const char* label) {
        if (tooDeep(depth, label)) {
            return;
        }
        line(depth, label, "Block");
        for (const StmtPtr& s : b.stmts) {
            stmt(*s, depth + 1, nullptr);
        }
    }

    void stmt(const Stmt& s, int depth, const char* label) {
        if (tooDeep(depth, label)) {
            return;
        }
        switch (s.kind) {
        case StmtKind::VarDecl: {
            const auto& v = cast<VarDecl>(s);
            std::string head = std::string("VarDecl ") + (v.isPublic ? "public " : "") +
                               (v.varKind == VarKind::Mut ? "mut " : "fixum ") + v.name;
            if (v.type) {
                head += ": " + typeToString(*v.type);
            }
            line(depth, label, head);
            expr(*v.init, depth + 1, "init");
            break;
        }
        case StmtKind::AssignOrDecl: {
            const auto& a = cast<AssignOrDeclStmt>(s);
            line(depth, label, "AssignOrDecl " + a.name);
            expr(*a.value, depth + 1, "value");
            break;
        }
        case StmtKind::Assign: {
            const auto& a = cast<AssignStmt>(s);
            line(depth, label, "Assign");
            expr(*a.target, depth + 1, "target");
            expr(*a.value, depth + 1, "value");
            break;
        }
        case StmtKind::Return: {
            const auto& r = cast<ReturnStmt>(s);
            line(depth, label, "Return");
            if (r.value) {
                expr(*r.value, depth + 1, "value");
            }
            break;
        }
        case StmtKind::Exit: {
            const auto& x = cast<ExitStmt>(s);
            line(depth, label, "Exit");
            expr(*x.callee, depth + 1, "callee");
            for (const ExprPtr& arg : x.args) {
                expr(*arg, depth + 1, "arg");
            }
            break;
        }
        case StmtKind::Break:
            line(depth, label, "Break");
            break;
        case StmtKind::Continue:
            line(depth, label, "Continue");
            break;
        case StmtKind::If: {
            const auto& i = cast<IfStmt>(s);
            line(depth, label, "If");
            expr(*i.cond, depth + 1, "cond");
            block(*i.thenBlock, depth + 1, "then");
            if (i.elseBranch) {
                stmt(*i.elseBranch, depth + 1, "else");
            }
            break;
        }
        case StmtKind::While: {
            const auto& w = cast<WhileStmt>(s);
            line(depth, label, "While");
            expr(*w.cond, depth + 1, "cond");
            block(*w.body, depth + 1, "body");
            break;
        }
        case StmtKind::For: {
            const auto& f = cast<ForStmt>(s);
            line(depth, label, "For " + f.var);
            expr(*f.iterable, depth + 1, "iterable");
            block(*f.body, depth + 1, "body");
            break;
        }
        case StmtKind::Block:
            block(cast<BlockStmt>(s), depth, label);
            break;
        case StmtKind::Audax:
            line(depth, label, "Audax");
            block(*cast<AudaxStmt>(s).body, depth + 1, "body");
            break;
        case StmtKind::Expr:
            line(depth, label, "ExprStmt");
            expr(*cast<ExprStmt>(s).expr, depth + 1, nullptr);
            break;
        case StmtKind::FuncDecl: {
            const auto& f = cast<FuncDecl>(s);
            std::string head = "FuncDecl ";
            head += f.isPublic ? "public " : "";
            head += f.isExtern ? "extern " : "";
            head += f.name + "(";
            for (std::size_t i = 0; i < f.params.size(); ++i) {
                head += (i == 0 ? "" : ", ") + f.params[i].name + ": " + typeToString(*f.params[i].type);
            }
            head += ")";
            if (f.returnType) {
                head += " -> " + typeToString(*f.returnType);
            }
            line(depth, label, head);
            if (f.body) {
                block(*f.body, depth + 1, "body");
            }
            break;
        }
        case StmtKind::StructDecl: {
            const auto& d = cast<StructDecl>(s);
            line(depth, label, std::string("StructDecl ") + (d.isPublic ? "public " : "") + d.name);
            for (const Field& field : d.fields) {
                line(depth + 1, nullptr, "Field " + field.name + ": " + typeToString(*field.type));
            }
            break;
        }
        case StmtKind::ImportDecl:
            line(depth, label, "ImportDecl " + quote(cast<ImportDecl>(s).path));
            break;
        }
    }

    void expr(const Expr& e, int depth, const char* label) {
        if (tooDeep(depth, label)) {
            return;
        }
        switch (e.kind) {
        case ExprKind::IntLit:
            line(depth, label, "IntLit " + std::to_string(cast<IntLitExpr>(e).value));
            break;
        case ExprKind::FloatLit:
            line(depth, label, "FloatLit " + formatDouble(cast<FloatLitExpr>(e).value));
            break;
        case ExprKind::StrLit:
            line(depth, label, "StrLit " + quote(cast<StrLitExpr>(e).value));
            break;
        case ExprKind::BoolLit:
            line(depth, label, std::string("BoolLit ") + (cast<BoolLitExpr>(e).value ? "verum" : "falsum"));
            break;
        case ExprKind::NihilLit:
            line(depth, label, "NihilLit");
            break;
        case ExprKind::Ident:
            line(depth, label, "Ident " + cast<IdentExpr>(e).name);
            break;
        case ExprKind::Builtin:
            line(depth, label, std::string("Builtin ") + builtinName(cast<BuiltinExpr>(e).which));
            break;
        case ExprKind::Unary: {
            const auto& u = cast<UnaryExpr>(e);
            line(depth, label, std::string("Unary ") + unaryOpSpelling(u.op));
            expr(*u.operand, depth + 1, nullptr);
            break;
        }
        case ExprKind::Binary: {
            const auto& b = cast<BinaryExpr>(e);
            line(depth, label, std::string("Binary ") + binaryOpSpelling(b.op));
            expr(*b.lhs, depth + 1, nullptr);
            expr(*b.rhs, depth + 1, nullptr);
            break;
        }
        case ExprKind::Cast: {
            const auto& c = cast<CastExpr>(e);
            line(depth, label, "Cast -> " + typeToString(*c.target));
            expr(*c.operand, depth + 1, nullptr);
            break;
        }
        case ExprKind::Call: {
            const auto& c = cast<CallExpr>(e);
            line(depth, label, "Call");
            expr(*c.callee, depth + 1, "callee");
            for (const ExprPtr& arg : c.args) {
                expr(*arg, depth + 1, "arg");
            }
            break;
        }
        case ExprKind::Index: {
            const auto& i = cast<IndexExpr>(e);
            line(depth, label, "Index");
            expr(*i.base, depth + 1, "base");
            expr(*i.index, depth + 1, "index");
            break;
        }
        case ExprKind::Member: {
            const auto& m = cast<MemberExpr>(e);
            line(depth, label, "Member ." + m.member);
            expr(*m.base, depth + 1, nullptr);
            break;
        }
        case ExprKind::Propagate:
            line(depth, label, "Propagate");
            expr(*cast<PropagateExpr>(e).operand, depth + 1, nullptr);
            break;
        case ExprKind::Alloc: {
            const auto& a = cast<AllocExpr>(e);
            line(depth, label, "Alloc " + typeToString(*a.elementType));
            expr(*a.count, depth + 1, "count");
            break;
        }
        case ExprKind::Range: {
            const auto& r = cast<RangeExpr>(e);
            line(depth, label, r.inclusive ? "Range ..=" : "Range ..");
            expr(*r.start, depth + 1, "start");
            expr(*r.end, depth + 1, "end");
            break;
        }
        }
    }

    std::ostream& out_;
};

}  // namespace

std::string typeToString(const TypeNode& type) {
    switch (type.kind) {
    case TypeKind::Named:
        return cast<NamedType>(type).name;
    case TypeKind::Pointer:
        return "*" + typeToString(*cast<PointerType>(type).pointee);
    case TypeKind::Optional:
        return "?" + typeToString(*cast<OptionalType>(type).inner);
    case TypeKind::Slice:
        return "[]" + typeToString(*cast<SliceType>(type).element);
    }
    return "<type?>";
}

void printAst(std::ostream& out, const Program& program) {
    Printer(out).program(program);
}

}  // namespace ferrum
