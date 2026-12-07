#pragma once

#include "fujifilm/camera/capture.hpp"
#include "fujifilm/camera/exposure.hpp"
#include "fujifilm/camera/focus.hpp"
#include "fujifilm/camera/preset.hpp"
#include "fujifilm/camera/properties.hpp"
#include "fujifilm/error.hpp"
#include "fujifilm/image.hpp"
#include "fujifilm/xt5.hpp"

#include <chrono>
#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>


namespace fujifilm {

    namespace impl {
        
        /**
         * @brief Access Point Interface for Fujifilm cameras.
         */
        struct API;

    } // namespace impl


    /**
     * @brief Software Development Kit for Fujifilm cameras.
     */
    class SDK
    {
    public:
    
        explicit SDK(const std::string& library_path = "XAPI.so");
        ~SDK();

        SDK(const SDK&) = delete;
        SDK& operator=(const SDK&) = delete;
        SDK(SDK&&) noexcept = default;
        SDK& operator=(SDK&&) noexcept = default;


        /**
         * @brief Detects connected Fujifilm cameras on the specified interface.
         * 
         * @param interface_type Interface flag.
         * 
         * @return Number of detected cameras.
         */
        [[nodiscard]] long detect(long interface_type = XSDK_DSC_IF_USB) const;


        /**
         * @brief Detects and opens a session to a Fujifilm camera by index.
         * 
         * @param index Camera index.
         * @param interface_type Interface flag passed to `detect()`.
         * 
         * @return Opened `Camera` session if detected.
         */
        [[nodiscard]] Camera open(int index = 0, long interface_type = XSDK_DSC_IF_USB);

    private:

        std::shared_ptr<impl::API> api_;
    };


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
        [[nodiscard]] camera::Capture capture() noexcept { return camera::Capture{*this}; }

        /** @brief Returns the camera subcontroller for exposure. */
        [[nodiscard]] camera::Exposure exposure() noexcept { return camera::Exposure{*this}; }

        /** @brief Returns the camera subcontroller for focusing. */
        [[nodiscard]] camera::Focus focus() noexcept { return camera::Focus{*this}; }

        /**
         * @brief Applies a configuration `preset` to the camera.
         * 
         * @details
         * Sets the control priority to the remote device and applies the long exposure noise reduction, in-body image stabilization, auto power-off, recording mode, image quality, optional raw compression, and focus mode.
         */
        void preset(const camera::Preset& preset);

        /** @brief Returns the camera subcontroller for properties. */
        [[nodiscard]] camera::Properties properties() const noexcept { return camera::Properties{*this}; }

    private:

        friend class camera::Capture;
        friend class camera::Exposure;
        friend class camera::Focus;
        friend class camera::Properties;
        friend class SDK;

        Camera(std::shared_ptr<impl::API> api, XSDK_HANDLE handle, long camera_mode);

        std::shared_ptr<impl::API> api_;
        XSDK_HANDLE handle_{nullptr};
        long camera_mode_{0};
        bool camera_bulb_active_{false};
        mutable std::unique_ptr<std::mutex> mutex_;

        [[nodiscard]] std::mutex& mutex() const noexcept { return *mutex_; }
        [[nodiscard]] XSDK_HANDLE raw_handle() const noexcept { return handle_; }
        [[nodiscard]] _XSDK_SetProp raw_set_prop_fn() const noexcept;
        [[nodiscard]] _XSDK_GetProp raw_get_prop_fn() const noexcept;
        [[nodiscard]] _XSDK_CapProp raw_cap_prop_fn() const noexcept;
        [[noreturn]] void throw_last_error(const char* what) const;
    };


    namespace camera {

        template <typename... Args>
        void Properties::set(
            long api_code,
            long param_count,
            Args... args
        ) const
        {
            std::scoped_lock lock(camera_.mutex());
            if (camera_.raw_set_prop_fn()(camera_.raw_handle(), api_code, param_count, args...) != XSDK_COMPLETE) {
                camera_.throw_last_error("XSDK_SetProp");
            }
        }

        template <typename... Args>
        void Properties::get(
            long api_code,
            long param_count,
            Args... args
        ) const
        {
            std::scoped_lock lock(camera_.mutex());
            if (camera_.raw_get_prop_fn()(camera_.raw_handle(), api_code, param_count, args...) != XSDK_COMPLETE) {
                camera_.throw_last_error("XSDK_GetProp");
            }
        }

        template <typename... Args>
        void Properties::cap(
            long api_code,
            long param_count,
            Args... args
        ) const
        {
            std::scoped_lock lock(camera_.mutex());
            if (camera_.raw_cap_prop_fn()(camera_.raw_handle(), api_code, param_count, args...) != XSDK_COMPLETE) {
                camera_.throw_last_error("XSDK_CapProp");
            }
        }

    } // namespace camera

} // namespace fujifilm
