#include "highlight.hpp"

#include <array>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string_view>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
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

} // namespace

int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        std::cout << usage;
        return EXIT_SUCCESS;
    }

    const std::string_view format = argc == 3 ? argv[1] : "--ansi";
    if ((argc != 2 && argc != 3) || (format != "--ansi" && format != "--html") ||
        std::string_view(argv[argc - 1]).substr(0, 2) == "--") {
        std::cerr << usage;
        return EXIT_FAILURE;
    }
    bminor::Source source{argv[argc - 1], {}};
    std::ifstream input(source.file, std::ios::binary);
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
    const bool ansi = format == "--ansi";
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
