#ifndef FERRUM_AST_ASTPRINTER_H
#define FERRUM_AST_ASTPRINTER_H

#include <ostream>
#include <string>

#include "ast/AST.h"

namespace ferrum {

/// Writes an indented dump of the tree, one node per line, two spaces per
/// level (this is what `ferrumc --dump-ast` prints). Children that play a
/// specific role carry a label:
///
///     Program
///       FuncDecl suma(a: i32, b: i32) -> i32
///         body: Block
///           Return
///             value: Binary +
///               Ident a
///               Ident b
///
/// Positions are not printed. Nodes nested deeper than 300 levels are
/// replaced by a single "<nested too deeply to print>" line.
void printAst(std::ostream& out, const Program& program);

/// A type as written in source: "i32", "*u8", "?*Punto", "[]str".
std::string typeToString(const TypeNode& type);

}  // namespace ferrum

#endif  // FERRUM_AST_ASTPRINTER_H
