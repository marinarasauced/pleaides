#pragma once

#include <utility>


namespace fujifilm {

    class Camera;


    namespace camera {

        /**
         * @brief Camera subcontroller for exposure ; i.e., ae mode, iso, shutter, bulb.
         */
        class Exposure
        {
        public:

            void set_ae_mode(long ae_mode);
            [[nodiscard]] long ae_mode() const;

            void set_aperture(long f);
            [[nodiscard]] long aperture() const;

            void set_iso(long iso);
            [[nodiscard]] long iso() const;

            void set_shutter_speed(long shutter_speed);
            void set_bulb_mode();
            [[nodiscard]] std::pair<long, bool> shutter_speed() const;

        private:

            friend class fujifilm::Camera;
            explicit Exposure(fujifilm::Camera& camera) noexcept : camera_(camera) {}

            fujifilm::Camera& camera_;
        };

    } // namespace camera

} // namespace fujifilm
