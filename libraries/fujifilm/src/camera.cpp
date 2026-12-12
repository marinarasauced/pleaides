
#include "api.hpp"
#include "fujifilm/camera.hpp"
#include "fujifilm/camera/capture.hpp"
#include "fujifilm/camera/exposure.hpp"
#include "fujifilm/camera/focus.hpp"
#include "fujifilm/camera/preset.hpp"
#include "fujifilm/camera/properties.hpp"
#include "fujifilm/error.hpp"

#include <unistd.h>

#include <thread>
#include <type_traits>
#include <utility>


namespace fujifilm {

    static_assert(std::is_same_v<void*, XSDK_HANDLE>);


    Camera::Camera(
        std::shared_ptr<impl::API> api,
        void* handle,
        long camera_mode,
        int lock_fd
    ) :
        api_(std::move(api)),
        handle_(handle),
        camera_mode_(camera_mode),
        lock_fd_(lock_fd),
        mutex_(std::make_unique<std::mutex>())
    {
    }

    void Camera::call(const char* what, const std::function<long()>& fn, std::optional<std::chrono::milliseconds> timeout) const
    {
        const auto deadline = std::chrono::steady_clock::now() + timeout.value_or(busy_timeout_);
        while (true) {
            if (fn() == XSDK_COMPLETE) {
                return;
            }
            long api_code = 0;
            long error_code = 0;
            api_->get_error_number(handle_, &api_code, &error_code);
            const bool busy = error_code == XSDK_ERRCODE_BUSY || error_code == XSDK_ERRCODE_RUNNING_OTHER_FUNCTION;
            if (!busy || std::chrono::steady_clock::now() >= deadline) {
                throw Error(impl::format_error(what, api_code, error_code), api_code, error_code);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds{200});
        }
    }

    void Camera::close() noexcept
    {
        if (handle_ != nullptr && api_) {
            if (camera_bulb_active_) {
                for (const long release_mode : {XSDK_RELEASE_N_BULBS1OFF, XSDK_RELEASE_N_BULBOFF}) {
                    long shot_opt = 0;
                    long af_status = 0;
                    if (api_->release(handle_, release_mode, &shot_opt, &af_status) == XSDK_COMPLETE) {
                        break;
                    }
                }
                camera_bulb_active_ = false;
            }
            api_->close(handle_);
            handle_ = nullptr;
        }
        if (lock_fd_ >= 0) {
            ::close(lock_fd_);
            lock_fd_ = -1;
        }
    }

    Camera::~Camera()
    {
        close();
    }

    Camera::Camera(Camera&& other) noexcept :
        api_(std::move(other.api_)),
        handle_(std::exchange(other.handle_, nullptr)),
        camera_mode_(std::exchange(other.camera_mode_, 0)),
        camera_bulb_active_(std::exchange(other.camera_bulb_active_, false)),
        lock_fd_(std::exchange(other.lock_fd_, -1)),
        busy_timeout_(other.busy_timeout_),
        mutex_(std::move(other.mutex_))
    {
    }

    Camera& Camera::operator=(Camera&& other) noexcept
    {
        if (this != &other) {
            close();
            api_ = std::move(other.api_);
            handle_ = std::exchange(other.handle_, nullptr);
            camera_mode_ = std::exchange(other.camera_mode_, 0);
            camera_bulb_active_ = std::exchange(other.camera_bulb_active_, false);
            lock_fd_ = std::exchange(other.lock_fd_, -1);
            busy_timeout_ = other.busy_timeout_;
            mutex_ = std::move(other.mutex_);
        }
        return *this;
    }


    Camera::Info Camera::info() const
    {
        std::scoped_lock lock(*mutex_);

        XSDK_DeviceInformation raw{};
        call("XSDK_GetDeviceInfo", [&] { return api_->get_device_info(handle_, &raw); });
        return Info{
            .vendor = impl::fixed_cstr(raw.strVendor, sizeof(raw.strVendor)),
            .manufacturer = impl::fixed_cstr(raw.strManufacturer, sizeof(raw.strManufacturer)),
            .product = impl::fixed_cstr(raw.strProduct, sizeof(raw.strProduct)),
            .firmware = impl::fixed_cstr(raw.strFirmware, sizeof(raw.strFirmware)),
            .serial = impl::fixed_cstr(raw.strSerialNo, sizeof(raw.strSerialNo)),
        };
    }


    void Camera::set_priority(long priority_mode)
    {
        std::scoped_lock lock(*mutex_);

        try {
            call("XSDK_SetPriorityMode", [&] { return api_->set_priority_mode(handle_, priority_mode); });
        } catch (const Error& e) {
            if (e.error_code() != XSDK_ERRCODE_BUSY && e.error_code() != XSDK_ERRCODE_RUNNING_OTHER_FUNCTION) {
                throw;
            }
            XSDK_ImageInformation head{};
            head.lFormat = XSDK_IMAGEFORMAT_NONE;
            const bool pending = api_->read_image_info(handle_, &head) == XSDK_COMPLETE
                && (head.lFormat & 0x00FF) != XSDK_IMAGEFORMAT_NONE;
            if (!pending) {
                throw;
            }
            throw Error(
                impl::format_error("XSDK_SetPriorityMode", e.api_code(), e.error_code(), false)
                    + " : the camera buffer has an unread image ; read or discard it first",
                e.api_code(),
                e.error_code()
            );
        }
    }

    long Camera::priority() const
    {
        std::scoped_lock lock(*mutex_);

        long priority_mode = 0;

        call("XSDK_GetPriorityMode", [&] { return api_->get_priority_mode(handle_, &priority_mode); });
        return priority_mode;
    }


    camera::Capture Camera::capture() noexcept { return camera::Capture{*this}; }
    camera::Exposure Camera::exposure() noexcept { return camera::Exposure{*this}; }
    camera::Focus Camera::focus() noexcept { return camera::Focus{*this}; }
    camera::Properties Camera::properties() noexcept { return camera::Properties{*this}; }


    void Camera::preset(const camera::Preset& p)
    {
        set_priority(XSDK_PRIORITY_PC);

        if (p.long_exposure_noise_reduction.has_value()) {
            properties().set(
                XT5_API_CODE_SetLongExposureNR,
                XT5_API_PARAM_SetLongExposureNR,
                static_cast<long>(*p.long_exposure_noise_reduction ? XT5_ON : XT5_OFF)
            );
        }

        if (p.in_body_image_stabilization.has_value()) {
            properties().set(
                XT5_API_CODE_SetISMode,
                XT5_API_PARAM_SetISMode,
                static_cast<long>(*p.in_body_image_stabilization ? XT5_IS_MODE_CONTINUOUS : XT5_IS_MODE_OFF)
            );
        }

        if (p.auto_power_off.has_value()) {
            properties().set(
                XT5_API_CODE_SetAutoPowerOffSetting,
                XT5_API_PARAM_SetAutoPowerOffSetting,
                static_cast<long>(*p.auto_power_off ? XT5_AUTOPOWEROFF_2MIN : XT5_AUTOPOWEROFF_OFF)
            );
        }

        if (p.recording_mode.has_value()) {
            capture().set_recording_mode(*p.recording_mode);
        }

        if (p.image_quality.has_value()) {
            capture().set_image_quality(*p.image_quality);
        }

        if (p.raw_compression.has_value()) {
            properties().set(XT5_API_CODE_SetRAWCompression, XT5_API_PARAM_SetRAWCompression, *p.raw_compression);
        }

        if (p.focus_mode.has_value()) {
            focus().set_mode(*p.focus_mode);
        }
    }


    void* Camera::raw_set_prop_fn() const noexcept { return reinterpret_cast<void*>(api_->set_prop); }
    void* Camera::raw_get_prop_fn() const noexcept { return reinterpret_cast<void*>(api_->get_prop); }
    void* Camera::raw_cap_prop_fn() const noexcept { return reinterpret_cast<void*>(api_->cap_prop); }


    namespace camera {

        Preset Preset::astrophotography() noexcept
        {
            return Preset{
                .long_exposure_noise_reduction = false,
                .in_body_image_stabilization = false,
                .auto_power_off = false,
                .recording_mode = XSDK_MEDIAREC_RAW,
                .image_quality = XT5_IMAGEQUALITY_RAW,
                .raw_compression = XT5_RAW_COMPRESSION_LOSSLESS,
                .focus_mode = XT5_FOCUSMODE_MANUAL,
            };
        }

        Preset Preset::alignment() noexcept
        {
            return Preset{
                .long_exposure_noise_reduction = false,
                .in_body_image_stabilization = false,
                .auto_power_off = false,
                .recording_mode = XSDK_MEDIAREC_OFF,
                .image_quality = XT5_IMAGEQUALITY_FINE,
                .raw_compression = std::nullopt,
                .focus_mode = XT5_FOCUSMODE_MANUAL,
            };
        }

    } // namespace camera

} // namespace fujifilm
