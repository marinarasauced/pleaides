#pragma once


namespace fujifilm {

    class Camera;


    namespace camera {

        /**
         * @brief SDK properties escape hatch.
         */
        class Properties
        {
        public:

            /**
             * @brief Calls `XSDK_SetProp` under the camera mutex.
             *
             * @param api_code Property API code.
             * @param param_count Expected parameter count.
             * @param args Property arguments.
             */
            template <typename... Args>
            void set(
                long api_code,
                long param_count,
                Args... args
            ) const;

            /**
             * @brief Calls `XSDK_GetProp` under the camera mutex.
             *
             * @param api_code Property API code.
             * @param param_count Expected parameter count.
             * @param args Output pointer arguments.
             */
            template <typename... Args>
            void get(
                long api_code,
                long param_count,
                Args... args
            ) const;

            /**
             * @brief Calls `XSDK_CapProp` under the camera mutex.
             *
             * @param api_code Capability API code.
             * @param param_count Expected parameter count.
             * @param args Output pointer arguments.
             */
            template <typename... Args>
            void cap(
                long api_code,
                long param_count,
                Args... args
            ) const;

        private:
            
            friend class fujifilm::Camera;
            explicit Properties(const fujifilm::Camera& camera) noexcept : camera_(camera) {}

            const fujifilm::Camera& camera_;
        };

    } // namespace camera

} // namespace fujifilm
