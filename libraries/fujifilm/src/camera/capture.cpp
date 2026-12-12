
#include "api.hpp"
#include "fujifilm/camera/capture.hpp"
#include "fujifilm/camera/exposure.hpp"
#include "fujifilm/camera/properties.hpp"
#include "fujifilm/error.hpp"

#include <algorithm>
#include <thread>


namespace fujifilm::camera {

    namespace {

        struct BulbGuard {
            Capture* capture{nullptr};
            bool active{true};

            ~BulbGuard()
            {
                if (active && capture != nullptr) {
                    try { capture->bulb_stop(); } catch (...) {}
                }
            }

            void dismiss() noexcept { active = false; }
        };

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
                .filename = impl::fixed_cstr(raw.strInternalName, sizeof(raw.strInternalName)),
                .format = format_override,
                .data_size = data_size,
                .preview_size = raw.lPreviewSize > 0 ? static_cast<std::size_t>(raw.lPreviewSize) : 0,
                .width = raw.lImagePixWidth,
                .height = raw.lImagePixHeight,
                .bit = raw.lImageBitDepth,
            };
        }

        template <typename ReadFn>
        Image poll_buffer(
            std::chrono::milliseconds timeout,
            std::chrono::milliseconds poll_interval,
            const char* timeout_message,
            ReadFn&& read_fn
        )
        {
            const auto deadline = std::chrono::steady_clock::now() + timeout;
            while (true) {
                try {
                    if (auto image = read_fn()) {
                        return std::move(*image);
                    }
                } catch (const Error& e) {
                    if (e.error_code() != XSDK_ERRCODE_BUSY && e.error_code() != XSDK_ERRCODE_RUNNING_OTHER_FUNCTION) {
                        throw;
                    }
                }
                const auto now = std::chrono::steady_clock::now();
                if (now >= deadline) {
                    throw Error(timeout_message);
                }
                const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now);
                std::this_thread::sleep_for(poll_interval < remaining ? poll_interval : remaining);
            }
        }

    } // namespace


    void Capture::shoot()
    {
        if (camera_.exposure().shutter_speed().bulb) {
            throw Error("shoot : shutter speed is bulb ; set a shutter speed, or use expose()", API_CODE_Release, XSDK_ERRCODE_SEQUENCE);
        }
        shoot(XSDK_RELEASE_SHOOT_S1OFF);
    }

    void Capture::shoot(long release_mode)
    {
        std::scoped_lock lock(camera_.mutex());

        long shot_opt = 0;
        long af_status = 0;

        camera_.call("XSDK_Release(shoot)", [&] { return camera_.api_->release(camera_.handle_, release_mode, &shot_opt, &af_status); });
    }

    void Capture::bulb_start()
    {
        bulb_start(XSDK_RELEASE_BULB_ON);
    }

    void Capture::bulb_start(long release_mode)
    {
        std::scoped_lock lock(camera_.mutex());

        long shot_opt = 0;
        long af_status = 0;

        camera_.call("XSDK_Release(bulb_start)", [&] { return camera_.api_->release(camera_.handle_, release_mode, &shot_opt, &af_status); });
        camera_.camera_bulb_active_ = true;
    }

    void Capture::bulb_stop()
    {
        std::scoped_lock lock(camera_.mutex());

        for (const long release_mode : {XSDK_RELEASE_N_BULBS1OFF, XSDK_RELEASE_N_BULBOFF}) {
            long shot_opt = 0;
            long af_status = 0;
            if (camera_.api_->release(camera_.handle_, release_mode, &shot_opt, &af_status) == XSDK_COMPLETE) {
                camera_.camera_bulb_active_ = false;
                return;
            }
            long api_code = 0;
            long error_code = 0;
            camera_.api_->get_error_number(camera_.handle_, &api_code, &error_code);
            if (error_code != XSDK_ERRCODE_UNSUPPORTED) {
                break;
            }
        }
        camera_.api_->throw_error(camera_.handle_, "XSDK_Release(bulb_stop)");
    }

    void Capture::bulb_stop(long release_mode)
    {
        std::scoped_lock lock(camera_.mutex());

        long shot_opt = 0;
        long af_status = 0;

        camera_.call("XSDK_Release(bulb_stop)", [&] { return camera_.api_->release(camera_.handle_, release_mode, &shot_opt, &af_status); });
        camera_.camera_bulb_active_ = false;
    }

    ExposeResult Capture::expose(
        std::chrono::milliseconds duration,
        const std::atomic<bool>* cancel,
        bool restore_shutter
    )
    {
        using clock = std::chrono::steady_clock;
        ExposeResult result;
        auto exposure = camera_.exposure();

        const auto before = exposure.shutter_speed();
        if (!before.bulb) {
            if (exposure.ae_mode() != XSDK_AE_OFF) {
                exposure.set_ae_mode(XSDK_AE_OFF);
                result.set_manual = true;
            }
            exposure.set_bulb_mode();
            result.replaced_shutter = before.value;
        }

        const auto restore = [&] {
            if (!restore_shutter || !result.replaced_shutter) {
                return;
            }
            try {
                std::scoped_lock lock(camera_.mutex());
                const auto timeout = std::max(camera_.busy_timeout(), std::chrono::milliseconds{30000} + duration);
                camera_.call("XSDK_SetShutterSpeed(restore)", [&] {
                    return camera_.api_->set_shutter_speed(camera_.handle_, *result.replaced_shutter, 0);
                }, timeout);
                result.restored = true;
            } catch (const std::exception& e) {
                result.restore_error = e.what();
            }
        };

        try {
            bulb_start();
            BulbGuard guard{this, true};
            const auto start = clock::now();
            const auto end = start + duration;
            const auto stopped = [&] { return cancel != nullptr && cancel->load(); };
            while (!stopped() && clock::now() < end) {
                const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(end - clock::now());
                std::this_thread::sleep_for(std::min(std::chrono::milliseconds{50}, left));
            }
            result.interrupted = stopped();
            guard.dismiss();
            bulb_stop();
            result.elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now() - start);
        } catch (...) {
            restore();
            throw;
        }
        restore();
        return result;
    }


    void Capture::set_recording_mode(long recording_mode)
    {
        std::scoped_lock lock(camera_.mutex());

        camera_.call("XSDK_SetMediaRecord", [&] { return camera_.api_->set_media_record(camera_.handle_, recording_mode); });
    }

    long Capture::recording_mode() const
    {
        std::scoped_lock lock(camera_.mutex());

        long mode = 0;

        camera_.call("XSDK_GetMediaRecord", [&] { return camera_.api_->get_media_record(camera_.handle_, &mode); });
        return mode;
    }

    void Capture::set_image_quality(long image_quality)
    {
        camera_.properties().set(XT5_API_CODE_SetImageQuality, XT5_API_PARAM_SetImageQuality, image_quality);
    }

    long Capture::image_quality() const
    {
        long quality = 0;
        camera_.properties().get(XT5_API_CODE_GetImageQuality, XT5_API_PARAM_GetImageQuality, &quality);
        return quality;
    }


    std::optional<Image> Capture::read_preview(bool discard)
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
        camera_.call("XSDK_ReadPreview", [&] { return camera_.api_->read_preview(camera_.handle_, reinterpret_cast<unsigned char*>(image.data.data()), static_cast<unsigned long>(image.data.size())); });
        if (discard) {
            camera_.call("XSDK_DeleteImage", [&] { return camera_.api_->delete_image(camera_.handle_); });
        }
        return image;
    }

    std::optional<Image> Capture::read_image()
    {
        std::scoped_lock lock(camera_.mutex());

        auto raw = queue_head(*camera_.api_, camera_.handle_);
        if (!raw || raw->lDataSize <= 0) {
            return std::nullopt;
        }

        Image image{
            .info = queue_head_to_image_info(*raw, static_cast<std::size_t>(raw->lDataSize), raw->lFormat),
            .data = std::vector<std::byte>(static_cast<std::size_t>(raw->lDataSize)),
        };
        camera_.call("XSDK_ReadImage", [&] { return camera_.api_->read_image(camera_.handle_, reinterpret_cast<unsigned char*>(image.data.data()), static_cast<unsigned long>(image.data.size())); });
        return image;
    }

    Image Capture::wait_for_preview(
        std::chrono::milliseconds timeout,
        std::chrono::milliseconds poll_interval,
        bool discard
    )
    {
        return poll_buffer(timeout, poll_interval, "timed out waiting for preview in camera buffer", [&] {
            return read_preview(discard);
        });
    }

    Image Capture::wait_for_image(
        std::chrono::milliseconds timeout,
        std::chrono::milliseconds poll_interval
    )
    {
        return poll_buffer(timeout, poll_interval, "timed out waiting for image in camera buffer", [&] {
            return read_image();
        });
    }

    void Capture::discard()
    {
        std::scoped_lock lock(camera_.mutex());

        if (!queue_head(*camera_.api_, camera_.handle_)) {
            throw Error("no image in camera buffer", API_CODE_DeleteImage, XSDK_ERRCODE_SEQUENCE);
        }
        camera_.call("XSDK_DeleteImage", [&] { return camera_.api_->delete_image(camera_.handle_); });
    }

    bool Capture::discard(std::chrono::milliseconds timeout)
    {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (true) {
            try {
                discard();
                return true;
            } catch (const Error& e) {
                const long code = e.error_code();
                if (code != XSDK_ERRCODE_SEQUENCE && code != XSDK_ERRCODE_BUSY && code != XSDK_ERRCODE_RUNNING_OTHER_FUNCTION) {
                    throw;
                }
                if (std::chrono::steady_clock::now() >= deadline) {
                    if (code == XSDK_ERRCODE_SEQUENCE) {
                        return false;
                    }
                    throw;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds{200});
        }
    }

} // namespace fujifilm::camera
