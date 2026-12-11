#pragma once

#include <memory>
#include <mutex>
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

        Camera(std::shared_ptr<impl::API> api, void* handle, long camera_mode);

        void close() noexcept;

        std::shared_ptr<impl::API> api_;
        void* handle_{nullptr};
        long camera_mode_{0};
        bool camera_bulb_active_{false};
        mutable std::unique_ptr<std::mutex> mutex_;

        [[nodiscard]] std::mutex& mutex() const noexcept { return *mutex_; }
        [[nodiscard]] void* raw_handle() const noexcept { return handle_; }
        [[nodiscard]] void* raw_set_prop_fn() const noexcept;
        [[nodiscard]] void* raw_get_prop_fn() const noexcept;
        [[nodiscard]] void* raw_cap_prop_fn() const noexcept;
        [[noreturn]] void throw_last_error(const char* what) const;
    };

} // namespace fujifilm
