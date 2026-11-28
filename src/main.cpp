#include "highlight.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string_view>
#include <vector>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#ifdef _MSC_VER
#pragma comment(lib, "Shell32.lib")
#endif
#endif

namespace {

constexpr std::string_view usage =
    "Usage: bminor [--ansi | --html] SOURCE\n"
    "Writes highlighted source to stdout and diagnostics to stderr.\n";

void prepare_stdout([[maybe_unused]] bool ansi) {
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
    const auto console = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (ansi && GetConsoleMode(console, &mode)) {
        SetConsoleMode(console, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif
}

void print_diagnostics(const std::vector<bminor::Diagnostic>& diagnostics) {
    for (const auto& diagnostic : diagnostics) {
        const auto& at = diagnostic.location;
        const char* stage = diagnostic.stage == bminor::DiagnosticStage::Lexer ? "lexer" : "parser";
        std::cerr << at.file << ':' << at.line << ':' << at.column
                  << ": " << stage << " error: " << diagnostic.message << '\n';
    }
}

int run(const std::vector<std::filesystem::path>& arguments) {
    if (arguments.size() == 1 && arguments.front() == "--help") {
        std::cout << usage;
        return EXIT_SUCCESS;
    }

    const bool ansi = arguments.size() != 2 || arguments.front() == "--ansi";
    if ((arguments.size() != 1 && arguments.size() != 2) ||
        (!ansi && arguments.front() != "--html") ||
        arguments.back().u8string().compare(0, 2, "--") == 0) {
        std::cerr << usage;
        return EXIT_FAILURE;
    }
    const auto& path = arguments.back();
    bminor::Source source{path.u8string(), {}};
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        std::cerr << "Cannot read " << source.file << '\n';
        return EXIT_FAILURE;
    }
    std::array<char, 4096> buffer;
    while (input.read(buffer.data(), buffer.size())) {
        source.text.append(buffer.data(), buffer.size());
    }
    if (!input.eof() || input.bad()) {
        std::cerr << "Cannot finish reading " << source.file << '\n';
        return EXIT_FAILURE;
    }
    source.text.append(buffer.data(), static_cast<std::size_t>(input.gcount()));

    const auto lexed = bminor::lex(source);
    const auto parsed = bminor::parse(lexed);
    print_diagnostics(lexed.diagnostics);
    print_diagnostics(parsed.diagnostics);
    prepare_stdout(ansi);
    if (ansi) {
        bminor::render_ansi(std::cout, lexed, parsed);
    } else {
        bminor::render_html(std::cout, lexed, parsed);
    }
    std::cout.flush();
    if (!std::cout) {
        std::cerr << "Cannot write highlighted output\n";
        return EXIT_FAILURE;
    }
    return lexed.diagnostics.empty() && parsed.diagnostics.empty() ? EXIT_SUCCESS : EXIT_FAILURE;
}

} // namespace

#ifdef _WIN32
int main() {
    int count = 0;
    // The narrow CRT arguments can lose characters outside the Windows code page.
    std::unique_ptr<wchar_t*, decltype(&LocalFree)> arguments(
        CommandLineToArgvW(GetCommandLineW(), &count), &LocalFree);
    if (!arguments) {
        std::cerr << "Cannot read command-line arguments\n";
        return EXIT_FAILURE;
    }
    return run(std::vector<std::filesystem::path>(arguments.get() + 1, arguments.get() + count));
}
#else
int main(int argc, char** argv) {
    return run(std::vector<std::filesystem::path>(argv + 1, argv + argc));
}
#endif
