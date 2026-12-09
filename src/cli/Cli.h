#ifndef FERRUM_CLI_CLI_H
#define FERRUM_CLI_CLI_H

#include <istream>
#include <ostream>
#include <string>
#include <vector>

namespace ferrum {

/// The `ferrumc` command line, with its streams passed in so it can be tested
/// without spawning a process. `args` excludes the program name.
///
///     ferrumc [options] <file.fe>      ("-" reads standard input)
///       --dump-tokens   print the token stream
///       --dump-ast      print the syntax tree
///       --version       print the version
///       -h, --help      show the usage
///
/// Dumps go to `out`; diagnostics go to `err` as `file:line:column: error: message`.
///
/// Exit codes: 0 success; 1 the source has errors (or, for now, code
/// generation was requested: it does not exist before Phase 2); 2 bad usage or
/// an unreadable file; 3 internal error.
int runCli(const std::vector<std::string>& args, std::istream& in, std::ostream& out, std::ostream& err);

}  // namespace ferrum

#endif  // FERRUM_CLI_CLI_H
