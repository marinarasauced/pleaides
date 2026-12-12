#pragma once

#include <fujifilm/image.hpp>

#include <cstddef>
#include <string>
#include <string_view>


namespace fujicli {

    inline constexpr std::string_view PROGRAM = "fuji";
    inline constexpr std::size_t COLUMN = 24;

    enum class Style {
        run, ok, note, error,
        heading, program,
        action, long_option, short_option, label,
        usage_action, usage_long_option, usage_short_option, usage_label,
    };


    /** @brief Returns `text` in the ANSI color of `style`, or plain `text` if `fd` has no color. */
    std::string paint(std::string_view text, Style style, int fd);

    /** @brief Prints `text` to stdout in the color of `style`. */
    void say(Style style, std::string_view text);

    /** @brief Flushes stdout and prints `fuji : <message>` to stderr in error color. */
    void print_error(std::string_view message);

    /** @brief Pads `text` on the right with spaces to at least `width` characters. */
    std::string pad(std::string_view text, std::size_t width);

    /** @brief Returns `value` formatted as `0x` uppercase hexadecimal. */
    std::string hex(long value);

    /** @brief Prints `label : value` aligned to `COLUMN`. */
    void print(std::string_view label, std::string_view value);

    /** @brief Prints the `Image::Info` fields and extension of `image`. */
    void print_image(const fujifilm::Image& image);

} // namespace fujicli
