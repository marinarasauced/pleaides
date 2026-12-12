#pragma once

#include <chrono>
#include <string>
#include <string_view>


namespace fujifilm::units {

    /**
     * @brief Returns an SDK aperture value (F-number x 100) as text, e.g. `F4.0` for `400`.
     */
    [[nodiscard]] std::string aperture_text(long value);

    /**
     * @brief Parses `F4`, `f/5.6`, or a raw SDK value (`400`) into an SDK aperture value.
     *
     * @throws std::invalid_argument if `text` is not an aperture.
     */
    [[nodiscard]] long aperture_from_text(std::string_view text);

    /**
     * @brief Returns an SDK sensitivity value as text, e.g. `400`, `auto` (`-10`), or `auto 1` (`-1`).
     */
    [[nodiscard]] std::string iso_text(long value);

    /**
     * @brief Returns an SDK shutter speed value as text in seconds, e.g. `1/125 s` for `7812`, or `unknown`.
     */
    [[nodiscard]] std::string shutter_text(long value);

    /**
     * @brief Parses a shutter speed into an SDK shutter speed value.
     *
     * @details
     * Accepts seconds as `1/125`, `0.5`, `2`, or `30`, with or without a trailing `s`, and takes the nearest X-T5 speed within 3 %.
     * An integer above 3600 is a raw SDK value, e.g. `62500`.
     *
     * @throws std::invalid_argument if `text` is not a shutter speed.
     */
    [[nodiscard]] long shutter_from_text(std::string_view text);

    /**
     * @brief Returns the seconds of an SDK shutter speed value.
     */
    [[nodiscard]] double shutter_seconds(long value);

    /**
     * @brief Returns how long to wait for the image of an exposure of `exposure_seconds`.
     *
     * @details
     * From 1 s up, it adds two times the exposure to `base`, for a long exposure noise reduction dark frame.
     */
    [[nodiscard]] std::chrono::milliseconds image_timeout(
        double exposure_seconds,
        std::chrono::milliseconds base = std::chrono::milliseconds{15000}
    );

} // namespace fujifilm::units
