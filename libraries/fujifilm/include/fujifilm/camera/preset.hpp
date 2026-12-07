#pragma once

#include "fujifilm/xt5.hpp"

#include <optional>


namespace fujifilm::camera {

    /**
     * @brief Reusable camera configuration bundle applied via `Camera::preset()`.
     */
    struct Preset {
        bool disable_long_exposure_noise_reduction{true};
        bool disable_in_body_image_stabilization{true};
        bool disable_auto_power_off{true};
        long recording_mode{XSDK_MEDIAREC_RAW};
        long image_quality{XT5_IMAGEQUALITY_RAW};
        std::optional<long> image_compression{XT5_RAW_COMPRESSION_LOSSLESS};
        long focus_mode{XT5_FOCUSMODE_MANUAL};


        /**
         * @brief Preset for long exposures.
         */
        [[nodiscard]] static Preset astrophotography(
        ) noexcept
        {
            return Preset{
            };
        }


        /**
         * @brief Preset for fast alignment and focusing.
         */
        [[nodiscard]] static Preset alignment(
        ) noexcept
        {
            return Preset{
                .recording_mode = XSDK_MEDIAREC_OFF,
                .image_quality = XT5_IMAGEQUALITY_FINE,
                .image_compression = std::nullopt,
            };
        }
    };

} // namespace fujifilm::camera
