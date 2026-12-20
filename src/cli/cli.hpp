#pragma once

namespace sss {

// Returns >= 0 exit code if handled as a CLI command, or -1 if not a CLI command.
int try_run_cli(int argc, wchar_t** argv);

void print_cli_help();

} // namespace sss
