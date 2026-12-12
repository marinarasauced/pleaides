#pragma once

#include "fujifilm/image.hpp"

#include <atomic>
#include <chrono>
#include <optional>
#include <string>


namespace fujifilm {

    class Camera;


    namespace camera {

        /**
         * @brief Result of `Capture::expose()`.
         */
        struct ExposeResult {
            /** Time the shutter was open. */
            std::chrono::milliseconds elapsed{0};
            /** The exposure ended early because `cancel` became true. */
            bool interrupted{false};
            /** The AE mode was not manual, so `expose()` set it to manual. */
            bool set_manual{false};
            /** The shutter speed that `expose()` replaced with bulb, if it was not bulb. */
            std::optional<long> replaced_shutter;
            /** `replaced_shutter` was set back after the exposure. */
            bool restored{false};
            /** Why `replaced_shutter` was not set back, if it failed. */
            std::optional<std::string> restore_error;
        };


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
             * Throws `Error` if the shutter speed is bulb ; use `expose()` for a bulb exposure.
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
             * @details
             * If the shutter speed is not bulb, it sets manual AE and bulb first.
             * After the exposure it sets the replaced shutter speed back if `restore_shutter` is true.
             * The exposure ends early when `cancel` becomes true ; the shutter always closes.
             * Read the image after it with `wait_for_image()`.
             * 
             * @param duration Exposure duration.
             * @param cancel Optional flag that ends the exposure early ; it can be set from a signal handler or another thread.
             * @param restore_shutter Sets the replaced shutter speed back after the exposure.
             */
            ExposeResult expose(
                std::chrono::milliseconds duration,
                const std::atomic<bool>* cancel = nullptr,
                bool restore_shutter = true
            );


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
             * 
             * @details
             * Throws `Error` (`XSDK_ERRCODE_SEQUENCE`) if the buffer is empty.
             */
            void discard();

            /**
             * @brief Waits up to `timeout` for an image in the buffer, then drops it.
             * 
             * @return `true` if an image was dropped, `false` if the buffer stayed empty.
             */
            bool discard(std::chrono::milliseconds timeout);

        private:

            friend class fujifilm::Camera;
            explicit Capture(fujifilm::Camera& camera) noexcept : camera_(camera) {}

            fujifilm::Camera& camera_;
        };

    } // namespace camera

} // namespace fujifilm
