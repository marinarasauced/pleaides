
#include "api.hpp"
#include "fujifilm/camera.hpp"
#include "fujifilm/camera/exposure.hpp"


namespace fujifilm::camera {

    void Exposure::set_ae_mode(long ae_mode)
    {
        std::scoped_lock lock(camera_.mutex());

        camera_.call("XSDK_SetAEMode", [&] { return camera_.api_->set_ae_mode(camera_.handle_, ae_mode); });
    }

    long Exposure::ae_mode() const
    {
        std::scoped_lock lock(camera_.mutex());

        long ae_mode = 0;

        camera_.call("XSDK_GetAEMode", [&] { return camera_.api_->get_ae_mode(camera_.handle_, &ae_mode); });
        return ae_mode;
    }


    void Exposure::set_aperture(long f)
    {
        std::scoped_lock lock(camera_.mutex());

        camera_.call("XSDK_SetAperture", [&] { return camera_.api_->set_aperture(camera_.handle_, f); });
    }

    long Exposure::aperture() const
    {
        std::scoped_lock lock(camera_.mutex());

        long f = 0;

        camera_.call("XSDK_GetAperture", [&] { return camera_.api_->get_aperture(camera_.handle_, &f); });
        return f;
    }


    void Exposure::set_iso(long iso)
    {
        std::scoped_lock lock(camera_.mutex());

        camera_.call("XSDK_SetSensitivity", [&] { return camera_.api_->set_sensitivity(camera_.handle_, iso); });
    }

    long Exposure::iso() const
    {
        std::scoped_lock lock(camera_.mutex());

        long iso = 0;

        camera_.call("XSDK_GetSensitivity", [&] { return camera_.api_->get_sensitivity(camera_.handle_, &iso); });
        return iso;
    }


    void Exposure::set_shutter_speed(long shutter_speed)
    {
        std::scoped_lock lock(camera_.mutex());

        camera_.call("XSDK_SetShutterSpeed", [&] { return camera_.api_->set_shutter_speed(camera_.handle_, shutter_speed, 0); });
    }

    void Exposure::set_bulb_mode()
    {
        std::scoped_lock lock(camera_.mutex());

        camera_.call("XSDK_SetShutterSpeed(bulb)", [&] { return camera_.api_->set_shutter_speed(camera_.handle_, 0, 1); });
    }

    Exposure::ShutterSpeed Exposure::shutter_speed() const
    {
        std::scoped_lock lock(camera_.mutex());

        long shutter_speed = 0;
        long bulb = 0;

        camera_.call("XSDK_GetShutterSpeed", [&] { return camera_.api_->get_shutter_speed(camera_.handle_, &shutter_speed, &bulb); });
        return ShutterSpeed{
            .value = shutter_speed,
            .bulb = bulb != 0,
        };
    }

} // namespace fujifilm::camera
