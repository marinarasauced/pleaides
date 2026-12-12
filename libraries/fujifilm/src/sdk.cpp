
#include "api.hpp"
#include "fujifilm/camera.hpp"
#include "fujifilm/error.hpp"
#include "fujifilm/sdk.hpp"

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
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

    std::string SDK::lock_path()
    {
        const char* env = std::getenv("FUJIFILM_LOCK");
        return (env != nullptr && *env != '\0') ? env : "/tmp/fujifilm.lock";
    }

    int SDK::lock() const
    {
        const std::string path = lock_path();
        const int fd = ::open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0666);
        if (fd < 0) {
            throw Error("cannot open device lock " + path + " : " + std::strerror(errno));
        }
        if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
            if (on_lock_wait_) {
                on_lock_wait_();
            }
            while (::flock(fd, LOCK_EX) != 0) {
                if (errno != EINTR) {
                    const int err = errno;
                    ::close(fd);
                    throw Error("cannot lock " + path + " : " + std::strerror(err));
                }
            }
        }
        return fd;
    }

    long SDK::detect(long interface_type) const
    {
        const int fd = lock();
        try {
            const long count = detect_unlocked(interface_type);
            ::close(fd);
            return count;
        } catch (...) {
            ::close(fd);
            throw;
        }
    }

    long SDK::detect_unlocked(long interface_type) const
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
        const int fd = lock();
        try {
            return open_locked(index, interface_type, fd);
        } catch (...) {
            ::close(fd);
            throw;
        }
    }

    Camera SDK::open_locked(int index, long interface_type, int fd)
    {
        const long count = detect_unlocked(interface_type);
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
        return Camera(api_, handle, camera_mode, fd);
    }

} // namespace fujifilm
