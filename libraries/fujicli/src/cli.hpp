#pragma once

#include "fujifilm/camera.hpp"

#include <chrono>
#include <iostream>
#include <limits>
#include <ostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>


namespace fujicli {

    inline constexpr std::string_view PROGRAM = "fuji";
    inline constexpr std::size_t COLUMN = 24;

    inline constexpr long SPECIAL = std::numeric_limits<long>::min();

    enum class Style { run, ok, note, error };


    /**
     * @brief Command-line name for an SDK value.
     */
    struct Name {
        std::string_view name;
        long value;
    };


    /**
     * @brief Command-line arguments.
     */
    struct Args {
        std::span<char*> rest;
    };


    /**
     * @brief Options passed to `fujifilm::SDK` and `fujifilm::SDK::open()`.
     */
    struct Options {
        std::string library_path{"XAPI.so"};
        int index{0};
        long interface_type{XSDK_DSC_IF_USB};
    };


    /**
     * @brief Command or command group.
     */
    struct Command {
        std::span<const Name> names{};
        std::string_view name;
        std::string_view args{};
        std::string_view summary;
        std::string_view options{};
        void (*run)(const Options&, Args&){nullptr};
        std::string (*get)(fujifilm::Camera&){nullptr};
        void (*set)(fujifilm::Camera&, long){nullptr};
        bool setup{false};
    };


    /** @brief Returns `text` as a long. */
    long parse_long(std::string_view text, std::string_view label);

    /** @brief Returns `text` as a double. */
    double parse_double(std::string_view text, std::string_view label);

    /** @brief Returns `text` as a name in `attribute.names`. */
    long parse(std::string_view text, std::string_view label, const Command& attribute);


    /** @brief Prints `label : value`. */
    void print(std::string_view label, std::string_view value);

    /** @brief Prints `label : value` of `attribute` or `label : unavailable` if the camera does not give the value. */
    void print(std::string_view label, const Command& attribute, fujifilm::Camera& camera);

    /** @brief Prints the attributes of the children of each group `attribute`. */
    void print_group(std::string_view, const Command& attribute, fujifilm::Camera& camera);

    /** @brief Sets `attribute` to `value`. */
    void set(std::string_view label, const Command& attribute, fujifilm::Camera& camera, long value);


} // namespace fujicli
