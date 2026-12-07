
#include "api.hpp"
#include "fujifilm/camera.hpp"

#include <cstring>
#include <sstream>
#include <utility>


namespace fujifilm {

    namespace {

        std::string fixed_cstr(
            const char* s,
            std::size_t n
        )
        {
            return std::string(s, ::strnlen(s, n));
        }

    } // namespace


    SDK::SDK(const std::string& library_path) : api_(std::make_shared<impl::API>(library_path)) {}

    SDK::~SDK() = default;


    long SDK::detect(
        long interface_type
    ) const
    {
        long count = 0;

        if (api_->detect(interface_type, nullptr, nullptr, &count) != XSDK_COMPLETE) {
            api_->throw_error(nullptr, "XSDK_Detect");
        }
        return count;
    }

    Camera SDK::open(
        int index,
        long interface_type
    )
    {
        const long count = detect(interface_type);
        if (index < 0 || static_cast<long>(index) >= count) {
            std::ostringstream oss;
            oss << "Camera index " << index << " out of range (detected " << count << ")";
            throw Error(oss.str());
        }
        std::string device = "ENUM:" + std::to_string(index);
        XSDK_HANDLE handle = nullptr;
        long camera_mode = 0;
        if (api_->open_ex(device.data(), &handle, &camera_mode, nullptr) != XSDK_COMPLETE || handle == nullptr) {
            api_->throw_error(nullptr, "XSDK_OpenEx");
        }
        return Camera(api_, handle, camera_mode);
    }


    Camera::Camera(
        std::shared_ptr<impl::API> api,
        XSDK_HANDLE handle,
        long camera_mode
    ) :
        api_(std::move(api)),
        handle_(handle),
        camera_mode_(camera_mode),
        mutex_(std::make_unique<std::mutex>())
    {
    }

    Camera::~Camera(
    )
    {
        if (handle_ != nullptr && api_) {
            if (camera_bulb_active_) {
                long shot_opt = 0;
                long af_status = 0;
                api_->release(handle_, XSDK_RELEASE_N_BULBAFAEOFF, &shot_opt, &af_status);
                camera_bulb_active_ = false;
            }
            api_->close(handle_);
            handle_ = nullptr;
        }
    }

    Camera::Camera(
        Camera&& other
    ) noexcept :
        api_(std::move(other.api_)),
        handle_(std::exchange(other.handle_, nullptr)),
        camera_mode_(std::exchange(other.camera_mode_, 0)),
        camera_bulb_active_(std::exchange(other.camera_bulb_active_, false)),
        mutex_(std::move(other.mutex_))
    {
    }

    Camera& Camera::operator=(
        Camera&& other
    ) noexcept
    {
        if (this != &other) {
            if (handle_ != nullptr && api_) {
                if (camera_bulb_active_) {
                    long shot_opt = 0;
                    long af_status = 0;
                    api_->release(handle_, XSDK_RELEASE_N_BULBAFAEOFF, &shot_opt, &af_status);
                    camera_bulb_active_ = false;
                }
                api_->close(handle_);
                handle_ = nullptr;
            }
            api_ = std::move(other.api_);
            handle_ = std::exchange(other.handle_, nullptr);
            camera_mode_ = std::exchange(other.camera_mode_, 0);
            camera_bulb_active_ = std::exchange(other.camera_bulb_active_, false);
            mutex_ = std::move(other.mutex_);
        }
        return *this;
    }


    Camera::Info Camera::info(
    ) const
    {
        std::scoped_lock lock(*mutex_);

        XSDK_DeviceInformation raw{};
        if (api_->get_device_info(handle_, &raw) != XSDK_COMPLETE) {
            api_->throw_error(handle_, "XSDK_GetDeviceInfo");
        }
        return Info{
            .vendor = fixed_cstr(raw.strVendor, sizeof(raw.strVendor)),
            .manufacturer = fixed_cstr(raw.strManufacturer, sizeof(raw.strManufacturer)),
            .product = fixed_cstr(raw.strProduct, sizeof(raw.strProduct)),
            .firmware = fixed_cstr(raw.strFirmware, sizeof(raw.strFirmware)),
            .serial = fixed_cstr(raw.strSerialNo, sizeof(raw.strSerialNo)),
        };
    }


    void Camera::set_priority(
        long priority_mode
    )
    {
        std::scoped_lock lock(*mutex_);

        if (api_->set_priority_mode(handle_, priority_mode) != XSDK_COMPLETE) {
            api_->throw_error(handle_, "XSDK_SetPriorityMode");
        }
    }

    long Camera::priority(
    ) const
    {
        std::scoped_lock lock(*mutex_);

        long priority_mode = 0;

        if (api_->get_priority_mode(handle_, &priority_mode) != XSDK_COMPLETE) {
            api_->throw_error(handle_, "XSDK_GetPriorityMode");
        }
        return priority_mode;
    }


    void Camera::preset(
        const camera::Preset& preset
    )
    {
        set_priority(XSDK_PRIORITY_PC);

        if (preset.disable_long_exposure_noise_reduction) {
            properties().set(XT5_API_CODE_SetLongExposureNR, XT5_API_PARAM_SetLongExposureNR, static_cast<long>(XT5_OFF));
        }

        if (preset.disable_in_body_image_stabilization) {
            properties().set(XT5_API_CODE_SetISMode, XT5_API_PARAM_SetISMode, static_cast<long>(XT5_IS_MODE_OFF));
        }

        if (preset.disable_auto_power_off) {
            properties().set(XT5_API_CODE_SetAutoPowerOffSetting, XT5_API_PARAM_SetAutoPowerOffSetting, static_cast<long>(XT5_AUTOPOWEROFF_OFF));
        }

        capture().set_recording_mode(preset.recording_mode);
        properties().set(XT5_API_CODE_SetImageQuality, XT5_API_PARAM_SetImageQuality, preset.image_quality);

        if (preset.image_compression.has_value()) {
            properties().set(XT5_API_CODE_SetRAWCompression, XT5_API_PARAM_SetRAWCompression, *preset.image_compression);
        }

        focus().set_mode(preset.focus_mode);
    }


    _XSDK_SetProp Camera::raw_set_prop_fn() const noexcept { return api_->set_prop; }
    _XSDK_GetProp Camera::raw_get_prop_fn() const noexcept { return api_->get_prop; }
    _XSDK_CapProp Camera::raw_cap_prop_fn() const noexcept { return api_->cap_prop; }
    void Camera::throw_last_error(const char* what) const { api_->throw_error(handle_, what); }

} // namespace fujifilm
