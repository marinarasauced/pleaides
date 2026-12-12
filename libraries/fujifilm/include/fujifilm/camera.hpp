#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>


namespace fujifilm {

    namespace impl {

        struct API;

    } // namespace impl

    namespace camera {

        class Capture;
        class Exposure;
        class Focus;
        struct Preset;
        class Properties;

    } // namespace camera

    class SDK;


    /**
     * @brief Thread-safe RAII handle to an open Fujifilm camera session.
     */
    class Camera
    {
    public:

        /**
         * @brief Camera metadata.
         * 
         * @details
         * The metadata contains the USB/PTB `vendor` name, the camera `manufacturer` and `product` name, the `firmware` version, and the camera's `serial` number.
         */
        struct Info {
            std::string vendor;
            std::string manufacturer;
            std::string product;
            std::string firmware;
            std::string serial;
        };


        ~Camera();

        Camera(const Camera&) = delete;
        Camera& operator=(const Camera&) = delete;
        Camera(Camera&& other) noexcept;
        Camera& operator=(Camera&& other) noexcept;


        /** @brief Returns the capability bitmask. */
        [[nodiscard]] long mode() const noexcept { return camera_mode_; }

        /** @brief Returns the camera identification, firmware, and serial number. */
        [[nodiscard]] Info info() const;


        void set_priority(long priority_mode);
        [[nodiscard]] long priority() const;


        /**
         * @brief Sets how long a call tries again while the camera is busy.
         *
         * @details
         * A call that fails with `XSDK_ERRCODE_BUSY` or `XSDK_ERRCODE_RUNNING_OTHER_FUNCTION` runs again every 200 ms until `timeout`.
         * Zero disables the retry. The default is 5 s.
         */
        void set_busy_timeout(std::chrono::milliseconds timeout) noexcept { busy_timeout_ = timeout; }

        /** @brief Returns how long a call tries again while the camera is busy. */
        [[nodiscard]] std::chrono::milliseconds busy_timeout() const noexcept { return busy_timeout_; }


        /** @brief Returns the camera subcontroller for capture. */
        [[nodiscard]] camera::Capture capture() noexcept;

        /** @brief Returns the camera subcontroller for exposure. */
        [[nodiscard]] camera::Exposure exposure() noexcept;

        /** @brief Returns the camera subcontroller for focusing. */
        [[nodiscard]] camera::Focus focus() noexcept;

        /**
         * @brief Applies a configuration `preset` to the camera.
         * 
         * @details
         * Sets the control priority to the remote device and applies any configured options from `preset`.
         */
        void preset(const camera::Preset& preset);

        /** @brief Returns the camera subcontroller for properties. */
        [[nodiscard]] camera::Properties properties() noexcept;

    private:

        friend class camera::Capture;
        friend class camera::Exposure;
        friend class camera::Focus;
        friend class camera::Properties;
        friend class SDK;

        Camera(std::shared_ptr<impl::API> api, void* handle, long camera_mode, int lock_fd);

        void close() noexcept;

        /**
         * @brief Runs the SDK call `fn` and throws `Error` if it fails.
         *
         * @details
         * Runs `fn` again while the camera is busy, for at most `timeout` (default : `busy_timeout()`).
         * The caller holds the camera mutex.
         */
        void call(const char* what, const std::function<long()>& fn, std::optional<std::chrono::milliseconds> timeout = std::nullopt) const;

        std::shared_ptr<impl::API> api_;
        void* handle_{nullptr};
        long camera_mode_{0};
        bool camera_bulb_active_{false};
        int lock_fd_{-1};
        std::chrono::milliseconds busy_timeout_{5000};
        mutable std::unique_ptr<std::mutex> mutex_;

        [[nodiscard]] std::mutex& mutex() const noexcept { return *mutex_; }
        [[nodiscard]] void* raw_handle() const noexcept { return handle_; }
        [[nodiscard]] void* raw_set_prop_fn() const noexcept;
        [[nodiscard]] void* raw_get_prop_fn() const noexcept;
        [[nodiscard]] void* raw_cap_prop_fn() const noexcept;
    };

} // namespace fujifilm
