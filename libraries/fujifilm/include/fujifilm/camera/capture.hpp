#pragma once

#include "fujifilm/image.hpp"

#include <chrono>
#include <optional>


namespace fujifilm {

    class Camera;


    namespace camera {

        /**
         * @brief Camera subcontroller for capture ; i.e., shutter, bulb, sd, and image transfer.
         */
        class Capture
        {
        public:

            /**
             * @brief Triggers a single shutter release with default release flags (`XSDK_RELEASE_SHOOT_S1OFF` : S1 on, S2 on, S1 off).
             * 
             * @details
             * The shutter release is non-blocking.
             * Poll the buffer with `wait_for_image()` or `read_image()` for completion of the capture.
             */
            void shoot();

            /**
             * @brief Triggers a single shutter release.
             * 
             * @param release_mode Raw SDK release flags.
             */
            void shoot(long release_mode);

            /**
             * @brief Opens the shutter for a bulb exposure with default flags (`XSDK_RELEASE_BULB_ON`).
             * 
             * @details
             * Requires `Exposure::set_bulb_mode()` before calling.
             */
            void bulb_start();

            /**
             * @brief Opens the shutter for a bulb exposure.
             * 
             * @param release_mode Raw SDK bulb-start flags.
             */
            void bulb_start(long release_mode);

            /**
             * @brief Closes the shutter for a bulb exposure with `XSDK_RELEASE_N_BULBS1OFF`, or `XSDK_RELEASE_N_BULBOFF` if the camera does not support it.
             */
            void bulb_stop();

            /**
             * @brief Closes the shutter for a bulb exposure.
             * 
             * @param release_mode Raw SDK bulb-stop flags.
             */
            void bulb_stop(long release_mode);

            /**
             * @brief Executes a timed bulb exposure of `duration`.
             * 
             * @param duration Exposure duration.
             */
            void expose(std::chrono::milliseconds duration);


            void set_recording_mode(long recording_mode);
            [[nodiscard]] long recording_mode() const;

            void set_image_quality(long image_quality);
            [[nodiscard]] long image_quality() const;


            /**
             * @brief Transfers the embedded preview of the image at the head of the queue.
             * 
             * @param discard Pops the image from the buffer after reading the preview.
             * 
             * @return Preview payload.
             */
            [[nodiscard]] std::optional<Image> read_preview(bool discard = true);

            /**
             * @brief Transfers the image at the head of the queue.
             * 
             * @return Image payload.
             */
            [[nodiscard]] std::optional<Image> read_image();

            /**
             * @brief Polls `read_preview()` until a preview arrives or `timeout` elapses.
             * 
             * @param timeout Maximum wait duration before throwing `Error`.
             * @param poll_interval Sleep duration between polls.
             * @param discard Pops the image from the buffer after reading the preview.
             */
            [[nodiscard]] Image wait_for_preview(
                std::chrono::milliseconds timeout,
                std::chrono::milliseconds poll_interval = std::chrono::milliseconds{100},
                bool discard = true
            );

            /**
             * @brief Polls `read_image()` until an image arrives or `timeout` elapses.
             * 
             * @param timeout Maximum wait duration before throwing `Error`.
             * @param poll_interval Sleep duration between polls.
             */
            [[nodiscard]] Image wait_for_image(
                std::chrono::milliseconds timeout,
                std::chrono::milliseconds poll_interval = std::chrono::milliseconds{100}
            );

            /**
             * @brief Drops the image at the head of the queue without touching the camera's sd card.
             */
            void discard();

        private:

            friend class fujifilm::Camera;
            explicit Capture(fujifilm::Camera& camera) noexcept : camera_(camera) {}

            fujifilm::Camera& camera_;
        };

    } // namespace camera

} // namespace fujifilm
