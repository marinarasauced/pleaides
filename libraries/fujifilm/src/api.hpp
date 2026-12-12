#pragma once

#include "fujifilm/xt5.hpp"

#include <cstddef>
#include <string>


namespace fujifilm::impl {

    std::string fixed_cstr(const char* s, std::size_t n);
    std::string format_error(const char* what, long api_code, long error_code, bool hint = true);

    struct API {
        void* handle{nullptr};
        bool initialized{false};

        _XSDK_Init init{nullptr};
        _XSDK_Exit exit{nullptr};
        _XSDK_Detect detect{nullptr};
        _XSDK_OpenEx open_ex{nullptr};
        _XSDK_Close close{nullptr};
        _XSDK_GetErrorNumber get_error_number{nullptr};
        _XSDK_GetDeviceInfo get_device_info{nullptr};
        _XSDK_SetPriorityMode set_priority_mode{nullptr};
        _XSDK_GetPriorityMode get_priority_mode{nullptr};
        _XSDK_SetAEMode set_ae_mode{nullptr};
        _XSDK_GetAEMode get_ae_mode{nullptr};
        _XSDK_SetShutterSpeed set_shutter_speed{nullptr};
        _XSDK_GetShutterSpeed get_shutter_speed{nullptr};
        _XSDK_SetSensitivity set_sensitivity{nullptr};
        _XSDK_GetSensitivity get_sensitivity{nullptr};
        _XSDK_SetAperture set_aperture{nullptr};
        _XSDK_GetAperture get_aperture{nullptr};
        _XSDK_SetMediaRecord set_media_record{nullptr};
        _XSDK_GetMediaRecord get_media_record{nullptr};
        _XSDK_Release release{nullptr};
        _XSDK_ReadImageInfo read_image_info{nullptr};
        _XSDK_ReadPreview read_preview{nullptr};
        _XSDK_ReadImage read_image{nullptr};
        _XSDK_DeleteImage delete_image{nullptr};
        _XSDK_CapProp cap_prop{nullptr};
        _XSDK_SetProp set_prop{nullptr};
        _XSDK_GetProp get_prop{nullptr};

        explicit API(const std::string& library_path);
        ~API();

        API(const API&) = delete;
        API& operator=(const API&) = delete;
        API(API&&) = delete;
        API& operator=(API&&) = delete;

        [[noreturn]] void throw_error(XSDK_HANDLE handle, const char* what) const;
    };

} // namespace fujifilm::impl
