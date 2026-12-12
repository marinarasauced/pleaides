#pragma once

#include "cli.hpp"

#include <span>
#include <string_view>


namespace fujicli {

    inline constexpr std::string_view CAPTURE_READ_OPTIONS =
        "  --preview     read the embedded JPEG preview, not the full image\n"
        "  --out PATH    write the image to PATH\n"
        "  --timeout MS  wait MS milliseconds for the buffer (default : 15000)\n";


    /** @brief Returns the top-level command entries. */
    std::span<const Entry> top_commands();

    /** @brief Returns the `camera` group child entries. */
    std::span<const Entry> camera_commands();

    /** @brief Returns the `capture` group child entries. */
    std::span<const Entry> capture_commands();

    /** @brief Returns the `exposure` group child entries. */
    std::span<const Entry> exposure_commands();

    /** @brief Returns the `focus` group child entries. */
    std::span<const Entry> focus_commands();

    /** @brief Returns an SDK shutter speed value as text, e.g. `1/125 s (7812)`. */
    std::string shutter_text(long value);

    /** @brief Returns the seconds of an SDK shutter speed value. */
    double shutter_seconds(long value);

    /** @brief Returns settable attributes in explicit hardware application order. */
    std::span<const Setting> ordered_settings();


    /** @brief Prints all attributes of the `camera` group using a single `Camera::info()` query. */
    void print_camera_group(std::string_view prefix, fujifilm::Camera& camera);

    /** @brief Prints all attributes across every command group. */
    void print_all_groups(fujifilm::Camera& camera);


    void run_detect(Args& args);
    void run_info(Args& args);
    void run_smoke(Args& args);
    void run_shoot(Args& args);
    void run_expose(Args& args);

} // namespace fujicli
