// Running another program without a shell (PLAN §7.2).
#pragma once

#include <functional>
#include <span>
#include <string>
#include <string_view>

namespace cxxman::sys {

// Runs argv[0] (looked up in PATH) with `input` on its stdin and its
// stdout/stderr sent to the null device, and waits for it. Returns its exit
// code, or -1 when it could not be started. On Windows, `input` must be
// empty (stdin is the null device) or -1 is returned.
int run(std::span<const std::string> argv, std::string_view input = {});

// Starts argv[0] and does not wait (the Windows setup, PLAN §9). Windows
// only; false elsewhere or when it could not be started.
bool start(std::span<const std::string> argv);

// Runs argv[0] (looked up in PATH) with stdin and stderr on the null device
// and hands its stdout to `on_output` as it arrives. Returns its exit code,
// or -1 when it could not be started. POSIX only: -1 on Windows.
int capture(std::span<const std::string> argv,
            const std::function<void(std::string_view)>& on_output);

}  // namespace cxxman::sys
