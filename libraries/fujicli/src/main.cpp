
#include "fujifilm/camera.hpp"

#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>


namespace {

    constexpr std::string_view PROG = "fuji";
    constexpr std::size_t COLUMN = 24;

    enum class Style { run, ok, note, error };

    constexpr std::string_view style(Style style) noexcept
    {
        switch (style) {
            case Style::run:   return "1;36";
            case Style::ok:    return "32";
            case Style::note:  return "36";
            case Style::error: return "1;31";
        }
        return "0";
    }

    constexpr std::string_view OPTIONS = R"(options:
-h, --help        show this help message and exit
)";
// --index N         camera index (default : 0)
// --wifi            use the local Wi-Fi interface, not USB
// --lib PATH        path to XAPI.so (default : XAPI.so)

    struct Command {
        std::string_view name;
        std::string_view args;
        std::string_view summary;
        std::string_view flags;
    };

    constexpr Command COMMANDS[] = {
        {"detect", "detect", "Detect connected cameras", ""},
        {"info"}
    };

//     constexpr std::string_view COMMAND_OPTIONS = R"(
//   --index <N>       Camera index (default : 0)
//   --lib <path>      Path to XAPI.so (default : XAPI.so)
//   -h, --help        SHow this help message
// )";

}
