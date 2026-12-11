
#include "api.hpp"

#include "fujifilm/error.hpp"

#include <dlfcn.h>

#include <cstring>
#include <iomanip>
#include <sstream>


namespace fujifilm::impl {

    namespace {

        template <typename Fn>
        Fn load_symbol(void* handle, const char* name)
        {
            dlerror();
            void* sym = dlsym(handle, name);
            const char* err = dlerror();
            if (!sym || err != nullptr) {
                std::ostringstream oss;
                oss << "Failed to resolve symbol '" << name << "'";
                if (err != nullptr) {
                    oss << ": " << err;
                }
                throw Error(oss.str());
            }
            return reinterpret_cast<Fn>(sym);
        }

    } // namespace


    std::string fixed_cstr(const char* s, std::size_t n)
    {
        return std::string(s, ::strnlen(s, n));
    }


    std::string format_error(const char* what, long api_code, long error_code)
    {
        std::ostringstream oss;
        oss << what << " failed (api=0x" << std::hex << std::uppercase << api_code << ", err=0x" << error_code << ")";
        return oss.str();
    }


    API::API(const std::string& library_path)
    {
        handle = dlopen(library_path.c_str(), RTLD_LAZY);
        if (!handle) {
            const char* err = dlerror();
            std::ostringstream oss;
            oss << "dlopen('" << library_path << "') failed";
            if (err != nullptr) {
                oss << ": " << err;
            }
            throw Error(oss.str());
        }

        try {
            init = load_symbol<_XSDK_Init>(handle, "XSDK_Init");
            exit = load_symbol<_XSDK_Exit>(handle, "XSDK_Exit");
            detect = load_symbol<_XSDK_Detect>(handle, "XSDK_Detect");
            open_ex = load_symbol<_XSDK_OpenEx>(handle, "XSDK_OpenEx");
            close = load_symbol<_XSDK_Close>(handle, "XSDK_Close");
            get_error_number  = load_symbol<_XSDK_GetErrorNumber>(handle, "XSDK_GetErrorNumber");
            get_device_info = load_symbol<_XSDK_GetDeviceInfo>(handle, "XSDK_GetDeviceInfo");
            set_priority_mode = load_symbol<_XSDK_SetPriorityMode>(handle, "XSDK_SetPriorityMode");
            get_priority_mode = load_symbol<_XSDK_GetPriorityMode>(handle, "XSDK_GetPriorityMode");
            set_ae_mode = load_symbol<_XSDK_SetAEMode>(handle, "XSDK_SetAEMode");
            get_ae_mode = load_symbol<_XSDK_GetAEMode>(handle, "XSDK_GetAEMode");
            set_shutter_speed = load_symbol<_XSDK_SetShutterSpeed>(handle, "XSDK_SetShutterSpeed");
            get_shutter_speed = load_symbol<_XSDK_GetShutterSpeed>(handle, "XSDK_GetShutterSpeed");
            set_sensitivity = load_symbol<_XSDK_SetSensitivity>(handle, "XSDK_SetSensitivity");
            get_sensitivity = load_symbol<_XSDK_GetSensitivity>(handle, "XSDK_GetSensitivity");
            set_aperture = load_symbol<_XSDK_SetAperture>(handle, "XSDK_SetAperture");
            get_aperture = load_symbol<_XSDK_GetAperture>(handle, "XSDK_GetAperture");
            set_media_record = load_symbol<_XSDK_SetMediaRecord>(handle, "XSDK_SetMediaRecord");
            get_media_record = load_symbol<_XSDK_GetMediaRecord>(handle, "XSDK_GetMediaRecord");
            release = load_symbol<_XSDK_Release>(handle, "XSDK_Release");
            read_image_info = load_symbol<_XSDK_ReadImageInfo>(handle, "XSDK_ReadImageInfo");
            read_preview = load_symbol<_XSDK_ReadPreview>(handle, "XSDK_ReadPreview");
            read_image = load_symbol<_XSDK_ReadImage>(handle, "XSDK_ReadImage");
            delete_image = load_symbol<_XSDK_DeleteImage>(handle, "XSDK_DeleteImage");
            cap_prop = load_symbol<_XSDK_CapProp>(handle, "XSDK_CapProp");
            set_prop = load_symbol<_XSDK_SetProp>(handle, "XSDK_SetProp");
            get_prop = load_symbol<_XSDK_GetProp>(handle, "XSDK_GetProp");

            if (init(nullptr) != XSDK_COMPLETE) {
                throw_error(nullptr, "XSDK_Init");
            }
            initialized = true;
        } catch (...) {
            if (handle) {
                dlclose(handle);
                handle = nullptr;
            }
            throw;
        }
    }

    API::~API()
    {
        if (initialized && exit) {
            exit();
            initialized = false;
        }
        if (handle) {
            dlclose(handle);
            handle = nullptr;
        }
    }

    void API::throw_error(XSDK_HANDLE handle, const char* what) const
    {
        long api_code = 0;
        long error_code = 0;
        if (get_error_number) {
            get_error_number(handle, &api_code, &error_code);
        }
        throw Error(format_error(what, api_code, error_code), api_code, error_code);
    }

} // namespace fujifilm::impl
