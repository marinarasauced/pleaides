#pragma once

#include "fujifilm/camera.hpp"
#include "fujifilm/xt5.hpp"

#include <mutex>


namespace fujifilm::camera {

    /**
     * @brief SDK properties escape hatch.
     */
    class Properties
    {
    public:

        /**
         * @brief Calls `XSDK_SetProp` under the camera mutex.
         *
         * @param api_code Property API code.
         * @param param_count Expected parameter count.
         * @param args Property arguments.
         */
        template <typename... Args>
        void set(
            long api_code,
            long param_count,
            Args... args
        ) const
        {
            std::scoped_lock lock(camera_.mutex());
            auto fn = reinterpret_cast<_XSDK_SetProp>(camera_.raw_set_prop_fn());
            if (fn(static_cast<XSDK_HANDLE>(camera_.raw_handle()), api_code, param_count, args...) != XSDK_COMPLETE) {
                camera_.throw_last_error("XSDK_SetProp");
            }
        }

        /**
         * @brief Calls `XSDK_GetProp` under the camera mutex.
         *
         * @param api_code Property API code.
         * @param param_count Expected parameter count.
         * @param args Output pointer arguments.
         */
        template <typename... Args>
        void get(
            long api_code,
            long param_count,
            Args... args
        ) const
        {
            std::scoped_lock lock(camera_.mutex());
            auto fn = reinterpret_cast<_XSDK_GetProp>(camera_.raw_get_prop_fn());
            if (fn(static_cast<XSDK_HANDLE>(camera_.raw_handle()), api_code, param_count, args...) != XSDK_COMPLETE) {
                camera_.throw_last_error("XSDK_GetProp");
            }
        }

        /**
         * @brief Calls `XSDK_CapProp` under the camera mutex.
         *
         * @param api_code Capability API code.
         * @param param_count Expected parameter count.
         * @param args Output pointer arguments.
         */
        template <typename... Args>
        void cap(
            long api_code,
            long param_count,
            Args... args
        ) const
        {
            std::scoped_lock lock(camera_.mutex());
            auto fn = reinterpret_cast<_XSDK_CapProp>(camera_.raw_cap_prop_fn());
            if (fn(static_cast<XSDK_HANDLE>(camera_.raw_handle()), api_code, param_count, args...) != XSDK_COMPLETE) {
                camera_.throw_last_error("XSDK_CapProp");
            }
        }

    private:

        friend class fujifilm::Camera;
        explicit Properties(fujifilm::Camera& camera) noexcept : camera_(camera) {}

        fujifilm::Camera& camera_;
    };

} // namespace fujifilm::camera
