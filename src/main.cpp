#include "highlight.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string_view>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {

constexpr std::string_view usage = "Usage: bminor [--ansi] SOURCE\n";

void prepare_stdout() {
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
    const auto console = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(console, &mode)) {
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

} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        std::cout << usage;
        return EXIT_SUCCESS;
    }

    if (!(argc == 2 || (argc == 3 && std::string_view(argv[1]) == "--ansi"))) {
        std::cerr << usage;
        return EXIT_FAILURE;
    }
    const std::string path = argv[argc - 1];
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        std::cerr << "Cannot read " << path << '\n';
        return EXIT_FAILURE;
    }
    const bminor::Source source{
        path, std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>())
    };

    const auto lexed = bminor::lex(source);
    const auto parsed = bminor::parse(lexed);
    print_diagnostics(lexed.diagnostics);
    print_diagnostics(parsed.diagnostics);
    prepare_stdout();
    bminor::render_ansi(std::cout, lexed, parsed);
    std::cout.flush();
    if (!std::cout) {
        std::cerr << "Cannot write highlighted output\n";
        return EXIT_FAILURE;
    }
    return lexed.diagnostics.empty() && parsed.diagnostics.empty() ? EXIT_SUCCESS : EXIT_FAILURE;
}
