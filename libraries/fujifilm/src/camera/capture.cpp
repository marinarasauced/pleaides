
#include "api.hpp"
#include "fujifilm/camera.hpp"

#include <cstring>
#include <thread>


namespace fujifilm::camera {

    void Capture::shoot(
        long release_mode
    )
    {
        std::scoped_lock lock(camera_.mutex());

        long shot_opt = 0;
        long af_status = 0;

        if (camera_.api_->release(camera_.handle_, release_mode, &shot_opt, &af_status) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_Release(shoot)");
        }
    }

    namespace {

        struct BulbGuard {
            Capture* capture{nullptr};
            bool active{true};

            ~BulbGuard(
            )
            {
                if (active && capture != nullptr) {
                    try { capture->bulb_stop(); } catch (...) {}
                }
            }

            void dismiss() noexcept { active = false; }
        };
    }

    void Capture::bulb_start(
        long release_mode
    )
    {
        std::scoped_lock lock(camera_.mutex());

        long shot_opt = 0;
        long af_status = 0;

        if (camera_.api_->release(camera_.handle_, release_mode, &shot_opt, &af_status) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_Release(bulb_start)");
        }
        camera_.camera_bulb_active_ = true;
    }

    void Capture::bulb_stop(
        long release_mode
    )
    {
        std::scoped_lock lock(camera_.mutex());

        long shot_opt = 0;
        long af_status = 0;

        if (camera_.api_->release(camera_.handle_, release_mode, &shot_opt, &af_status) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_Release(bulb_stop)");
        }
        camera_.camera_bulb_active_ = false;
    }

    void Capture::expose(
        std::chrono::milliseconds duration
    )
    {
        bulb_start();
        BulbGuard guard{this, true};
        if (duration > std::chrono::milliseconds::zero()) {
            std::this_thread::sleep_for(duration);
        }
        guard.dismiss();
        bulb_stop();
    }


    namespace {

        std::string fixed_cstr(
            const char* s,
            std::size_t n
        )
        {
            return std::string(s, ::strnlen(s, n));
        }

        std::optional<XSDK_ImageInformation> queue_head(
            const impl::API& api,
            XSDK_HANDLE handle
        )
        {
            XSDK_ImageInformation raw{};
            raw.lFormat = XSDK_IMAGEFORMAT_NONE;
            if (api.read_image_info(handle, &raw) != XSDK_COMPLETE) {
                long api_code = 0;
                long error_code = 0;
                api.get_error_number(handle, &api_code, &error_code);
                if (error_code == XSDK_ERRCODE_NOERR) {
                    return std::nullopt;
                }
                throw Error(impl::format_error("XSDK_ReadImageInfo", api_code, error_code), api_code, error_code);
            }
            if ((raw.lFormat & 0x00FF) == XSDK_IMAGEFORMAT_NONE) {
                return std::nullopt;
            }
            return raw;
        }

        Image::Info queue_head_to_image_info(
            const XSDK_ImageInformation& raw,
            std::size_t data_size,
            long format_override
        )
        {
            return Image::Info{
                .filename = fixed_cstr(raw.strInternalName, sizeof(raw.strInternalName)),
                .format = format_override,
                .data_size = data_size,
                .preview_size = raw.lPreviewSize > 0 ? static_cast<std::size_t>(raw.lPreviewSize) : 0,
                .width = raw.lImagePixWidth,
                .height = raw.lImagePixHeight,
                .bit = raw.lImageBitDepth,
            };
        }
    }

    void Capture::set_recording_mode(
        long recording_mode
    )
    {
        std::scoped_lock(camera_.mutex());

        if (camera_.api_->set_media_record(camera_.handle_, recording_mode) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_SetMediaRecord");
        }
    }

    long Capture::recording_mode(
    ) const
    {
        std::scoped_lock lock(camera_.mutex());

        long mode = 0;

        if (camera_.api_->get_media_record(camera_.handle_, &mode) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_GetMediaRecord");
        }
        return mode;
    }

    std::optional<Image> Capture::read_preview(
        bool discard
    )
    {
        std::scoped_lock lock(camera_.mutex());

        auto raw = queue_head(*camera_.api_, camera_.handle_);
        if (!raw || raw->lPreviewSize <= 0) {
            return std::nullopt;
        }

        Image image{
            .info = queue_head_to_image_info(*raw, static_cast<std::size_t>(raw->lPreviewSize), XSDK_IMAGEFORMAT_JPEG),
            .data = std::vector<std::byte>(static_cast<std::size_t>(raw->lPreviewSize)),
        };
        if (camera_.api_->read_preview(camera_.handle_, reinterpret_cast<unsigned char*>(image.data.data()), static_cast<unsigned long>(image.data.size())) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_ReadPreview");
        }
        if (discard) {
            if (camera_.api_->delete_image(camera_.handle_) != XSDK_COMPLETE) {
                camera_.api_->throw_error(camera_.handle_, "XSDK_DeleteImage");
            }
        }
        return image;
    }

    std::optional<Image> Capture::read_image(
    )
    {
        std::scoped_lock lock(camera_.mutex());

        auto raw = queue_head(*camera_.api_, camera_.handle_);
        if (!raw || raw->lPreviewSize <= 0) {
            return std::nullopt;
        }

        Image image{
            .info = queue_head_to_image_info(*raw, static_cast<std::size_t>(raw->lPreviewSize), XSDK_IMAGEFORMAT_JPEG),
            .data = std::vector<std::byte>(static_cast<std::size_t>(raw->lPreviewSize)),
        };
        if (camera_.api_->read_image(camera_.handle_, reinterpret_cast<unsigned char*>(image.data.data()), static_cast<unsigned long>(image.data.size())) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_ReadImage");
        }
        return image;
    }

    Image Capture::wait_for_image(
        std::chrono::milliseconds timeout,
        std::chrono::milliseconds poll_interval
    )
    {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (true) {
            try {
                if (auto image = read_image()) {
                    return std::move(*image);
                }
            } catch (const Error& e) {
                if (e.error_code() != XSDK_ERRCODE_BUSY) {
                    throw;
                }
            }
            const auto now = std::chrono::steady_clock::now();
            if (now >= deadline) {
                throw Error("timed out waiting for image in camera buffer");
            }
            const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now);
            std::this_thread::sleep_for(poll_interval < remaining ? poll_interval : remaining);
        }
    }

    void Capture::discard(
    )
    {
        std::scoped_lock lock(camera_.mutex());

        if (camera_.api_->delete_image(camera_.handle_) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_DeleteImage");
        }
    }

} // namespace fujifilm::camera
