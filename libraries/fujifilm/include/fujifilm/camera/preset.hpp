#pragma once

#include <optional>


namespace fujifilm::camera {

    /**
     * @brief Reusable camera configuration bundle applied via `Camera::preset()`.
     */
    struct Preset {
        std::optional<bool> long_exposure_noise_reduction;
        std::optional<bool> in_body_image_stabilization;
        std::optional<bool> auto_power_off;
        std::optional<long> recording_mode;
        std::optional<long> image_quality;
        std::optional<long> raw_compression;
        std::optional<long> focus_mode;


        /**
         * @brief Preset for long exposures.
         */
        [[nodiscard]] static Preset astrophotography() noexcept;

        /**
         * @brief Preset for fast alignment and focusing.
         */
        [[nodiscard]] static Preset alignment() noexcept;
    };

} // namespace fujifilm::camera
