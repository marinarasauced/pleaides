#include "output.hpp"

#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>


namespace fujicli {

    namespace {

        constexpr std::string_view style_code(Style style) noexcept
        {
            switch (style) {
                case Style::run:   return "1;36";
                case Style::ok:    return "32";
                case Style::note:  return "36";
                case Style::error: return "1;31";
                case Style::heading:      return "1;34";
                case Style::program:      return "1;35";
                case Style::action:       return "1;32";
                case Style::long_option:  return "1;36";
                case Style::short_option: return "1;32";
                case Style::label:        return "1;33";
                case Style::usage_action:       return "32";
                case Style::usage_long_option:  return "36";
                case Style::usage_short_option: return "32";
                case Style::usage_label:        return "33";
            }
            return "0";
        }

        bool colored(int fd)
        {
            const char* colored_env = std::getenv("COLORED");
            const char* term_env = std::getenv("TERM");
            return ::isatty(fd) != 0
                && !(colored_env && std::string_view(colored_env) == "0")
                && !(term_env && std::string_view(term_env) == "dumb");
        }

    } // namespace


    std::string paint(std::string_view text, Style style, int fd)
    {
        if (!colored(fd)) {
            return std::string(text);
        }
        return "\033[" + std::string(style_code(style)) + "m" + std::string(text) + "\033[0m";
    }

    void say(Style style, std::string_view text)
    {
        std::cout << paint(text, style, STDOUT_FILENO) << std::endl;
    }

    void print_error(std::string_view message)
    {
        std::cout.flush();
        std::cerr << paint(std::string(PROGRAM) + " : " + std::string(message), Style::error, STDERR_FILENO) << '\n';
    }

    std::string pad(std::string_view text, std::size_t width)
    {
        return std::string(text) + std::string(text.size() < width ? width - text.size() : 1, ' ');
    }

    std::string hex(long value)
    {
        std::ostringstream out;
        out << "0x" << std::hex << std::uppercase << value;
        return out.str();
    }

    void print(std::string_view label, std::string_view value)
    {
        std::cout << pad(label, COLUMN) << ": " << value << '\n';
    }

    namespace {

        std::string bytes(std::size_t n)
        {
            char buf[48];
            if (n >= 1000000) {
                std::snprintf(buf, sizeof buf, "%.1f MB (%zu)", static_cast<double>(n) / 1e6, n);
            } else if (n >= 1000) {
                std::snprintf(buf, sizeof buf, "%.1f kB (%zu)", static_cast<double>(n) / 1e3, n);
            } else {
                std::snprintf(buf, sizeof buf, "%zu B", n);
            }
            return buf;
        }

    } // namespace

    void print_image(const fujifilm::Image& image)
    {
        print("image.filename", image.info.filename);
        const long base = image.info.format & 0x00FF;
        const char* format = base == 1 ? "raw" : base == 7 ? "jpeg" : base == 0x12 ? "heif" : base == 4 ? "live" : "unknown";
        print("image.format", std::string(format) + " (" + hex(image.info.format) + ")");
        print("image.extension", image.extension());
        print("image.data_size", bytes(image.info.data_size));
        print("image.preview_size", bytes(image.info.preview_size));
        if (image.info.width > 0 && image.info.height > 0) {
            print("image.size", std::to_string(image.info.width) + " x " + std::to_string(image.info.height));
        }
        if (image.info.bit > 0) {
            print("image.bit", std::to_string(image.info.bit));
        }
    }

} // namespace fujicli
