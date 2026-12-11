#include "output.hpp"

#include <unistd.h>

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

    void print_image(const fujifilm::Image& image)
    {
        print("image.filename", image.info.filename);
        print("image.format", hex(image.info.format));
        print("image.extension", image.extension());
        print("image.data_size", std::to_string(image.info.data_size));
        print("image.preview_size", std::to_string(image.info.preview_size));
        print("image.width", std::to_string(image.info.width));
        print("image.height", std::to_string(image.info.height));
        print("image.bit", std::to_string(image.info.bit));
    }

} // namespace fujicli
