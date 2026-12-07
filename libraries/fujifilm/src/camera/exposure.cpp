
#include "api.hpp"
#include "fujifilm/camera.hpp"


namespace fujifilm::camera {

    void Exposure::set_ae_mode(
        long ae_mode
    )
    {
        std::scoped_lock lock(camera_.mutex());

        if (camera_.api_->set_ae_mode(camera_.handle_, ae_mode) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_SetAEMode");
        }
    }

    long Exposure::ae_mode(
    ) const
    {
        std::scoped_lock lock(camera_.mutex());

        long ae_mode = 0;

        if (camera_.api_->get_ae_mode(camera_.handle_, &ae_mode) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_GetAEMode");
        }
        return ae_mode;
    }


    void Exposure::set_aperture(
        long f
    )
    {
        std::scoped_lock lock(camera_.mutex());
        
        if (camera_.api_->set_aperture(camera_.handle_, f) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_SetAperture");
        }
    }

    long Exposure::aperture(
    ) const
    {
        std::scoped_lock lock(camera_.mutex());

        long f = 0;

        if (camera_.api_->get_aperture(camera_.handle_, &f) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_GetAperture");
        }
        return f;
    }


    void Exposure::set_iso(
        long iso
    )
    {
        std::scoped_lock lock(camera_.mutex());
        
        if (camera_.api_->set_sensitivity(camera_.handle_, iso) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_SetSensitivity");
        }
    }

    long Exposure::iso(
    ) const
    {
        std::scoped_lock lock(camera_.mutex());

        long iso = 0;
        
        if (camera_.api_->get_sensitivity(camera_.handle_, &iso) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_GetSensitivity");
        }
        return iso;
    }


    void Exposure::set_shutter_speed(
        long shutter_speed
    )
    {
        std::scoped_lock lock(camera_.mutex());
        
        if (camera_.api_->set_shutter_speed(camera_.handle_, shutter_speed, 0) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_SetShutterSpeed");
        }
    }

    void Exposure::set_bulb_mode(
    )
    {
        std::scoped_lock lock(camera_.mutex());
        
        if (camera_.api_->set_shutter_speed(camera_.handle_, 0, 1) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_SetShutterSpeed(bulb)");
        }
    }

    std::pair<long, bool> Exposure::shutter_speed(
    ) const
    {
        std::scoped_lock lock(camera_.mutex());

        long shutter_speed = 0;
        long bulb = 0;

        if (camera_.api_->get_shutter_speed(camera_.handle_, & shutter_speed, &bulb) != XSDK_COMPLETE) {
            camera_.api_->throw_error(camera_.handle_, "XSDK_GetShutterSpeed");
        }
        return {shutter_speed, bulb != 0};
    }

} // namespace fujifilm::camera
