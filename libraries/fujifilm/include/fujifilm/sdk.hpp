#pragma once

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

    private:

        std::shared_ptr<impl::API> api_;
    };

} // namespace fujifilm
