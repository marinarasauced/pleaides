#pragma once

#include <functional>
#include <memory>
#include <string>


namespace fujifilm {

    namespace impl {

        /**
         * @brief Access Point Interface for Fujifilm cameras.
         */
        struct API;

    } // namespace impl

    class Camera;


    /**
     * @brief Connection interface used when detecting or opening cameras.
     */
    enum class Interface : long {
        usb        = 0x00000001,
        wifi_local = 0x00000010,
        wifi_ip    = 0x00000020,
    };


    /**
     * @brief Software Development Kit for Fujifilm cameras.
     */
    class SDK
    {
    public:

        explicit SDK(const std::string& library_path = "XAPI.so");
        ~SDK();

        SDK(const SDK&) = delete;
        SDK& operator=(const SDK&) = delete;
        SDK(SDK&&) noexcept = default;
        SDK& operator=(SDK&&) noexcept = default;


        /**
         * @brief Detects connected Fujifilm cameras on the specified interface.
         * 
         * @param interface_type Connection interface.
         * 
         * @return Number of detected cameras.
         */
        [[nodiscard]] long detect(Interface interface_type = Interface::usb) const;

        /**
         * @brief Detects connected Fujifilm cameras using a raw SDK interface flag.
         * 
         * @param interface_type Raw SDK interface flag.
         * 
         * @return Number of detected cameras.
         */
        [[nodiscard]] long detect(long interface_type) const;


        /**
         * @brief Detects and opens a session to a Fujifilm camera by index.
         * 
         * @param index Camera index.
         * @param interface_type Connection interface passed to `detect()`.
         * 
         * @return Opened `Camera` session if detected.
         */
        [[nodiscard]] Camera open(int index = 0, Interface interface_type = Interface::usb);

        /**
         * @brief Detects and opens a session to a Fujifilm camera by index using a raw SDK interface flag.
         * 
         * @param index Camera index.
         * @param interface_type Raw SDK interface flag passed to `detect()`.
         * 
         * @return Opened `Camera` session if detected.
         */
        [[nodiscard]] Camera open(int index, long interface_type);

        /**
         * @brief Sets a function that runs once if `detect()` or `open()` must wait for the device lock.
         *
         * @details
         * One process at a time uses the camera : `open()` takes an exclusive lock on `lock_path()` for the life of the `Camera`,
         * and `detect()` takes it for the call. A second process waits until the first one releases it.
         */
        void on_lock_wait(std::function<void()> callback) { on_lock_wait_ = std::move(callback); }

        /** @brief Returns the device lock file : `$FUJIFILM_LOCK`, or `/tmp/fujifilm.lock`. */
        [[nodiscard]] static std::string lock_path();

    private:

        [[nodiscard]] int lock() const;
        [[nodiscard]] long detect_unlocked(long interface_type) const;
        [[nodiscard]] Camera open_locked(int index, long interface_type, int fd);

        std::shared_ptr<impl::API> api_;
        std::function<void()> on_lock_wait_;
    };

} // namespace fujifilm
