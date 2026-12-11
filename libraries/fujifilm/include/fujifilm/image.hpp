#pragma once

#include "fujifilm/xt5.hpp"

#include <cstddef>
#include <string>
#include <vector>


namespace fujifilm {

    /**
     * @brief Captured data transferred from the camera buffer.
     */
    struct Image {

        static constexpr long FORMAT_NONE = 5;


        /**
         * @brief Image metadata describing the image at the head of the camera queue.
         * 
         * @details
         * The metadata contains the internal `filename`, the `format` flags, the `data_size` of the full image in bytes, the `preview_size` of the embedded JPEG in bytes, the image `width` in pixels, the image `height` in pixels, and the pixel `bit` depth.
         */
        struct Info {
            std::string filename;
            long format{FORMAT_NONE};
            std::size_t data_size{0};
            std::size_t preview_size{0};
            long width{0};
            long height{0};
            long bit{0};
        };


        Info info;
        std::vector<std::byte> data;

        /** @brief Returns the canonical uppercase extension for `info.format`. */
        [[nodiscard]] std::string extension() const;
    };

} // namespace fujifilm
