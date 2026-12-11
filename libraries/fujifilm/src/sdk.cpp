
#include "api.hpp"
#include "fujifilm/camera.hpp"
#include "fujifilm/error.hpp"
#include "fujifilm/sdk.hpp"

#include <sstream>


namespace fujifilm {

    static_assert(static_cast<long>(Interface::usb) == XSDK_DSC_IF_USB);
    static_assert(static_cast<long>(Interface::wifi_local) == XSDK_DSC_IF_WIFI_LOCAL);
    static_assert(static_cast<long>(Interface::wifi_ip) == XSDK_DSC_IF_WIFI_IP);


    SDK::SDK(const std::string& library_path) : api_(std::make_shared<impl::API>(library_path)) {}

    SDK::~SDK() = default;


    long SDK::detect(Interface interface_type) const
    {
        return detect(static_cast<long>(interface_type));
    }

    long SDK::detect(long interface_type) const
    {
        long count = 0;

        if (api_->detect(interface_type, nullptr, nullptr, &count) != XSDK_COMPLETE) {
            api_->throw_error(nullptr, "XSDK_Detect");
        }
        return count;
    }

    Camera SDK::open(int index, Interface interface_type)
    {
        return open(index, static_cast<long>(interface_type));
    }

    Camera SDK::open(int index, long interface_type)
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

} // namespace fujifilm
