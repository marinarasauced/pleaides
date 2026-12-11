#pragma once


namespace fujifilm {

    class Camera;


    namespace camera {

        /**
         * @brief Camera subcontroller for focusing and electronic lens stepping.
         */
        class Focus
        {
        public:

            /**
             * @brief Lens focus stepping bounds returned by `Focus::range()`.
             */
            struct Range {
                long infinity{0};
                long min_distance{0};
                long oversearch_infinity{0};
                long oversearch_min_distance{0};
                long dof_cap{0};
                long min_step{0};


                /** @brief Returns whether the attached lens reports valid range bounds. */
                [[nodiscard]] bool valid() const noexcept { return dof_cap != 0; }
            };


            void set_mode(long mode);
            [[nodiscard]] long mode() const;


            /** @brief Queries the attached lens focus pulse bounds. */
            [[nodiscard]] Range range() const;

            /** @brief Returns the current lens focus pulse position. */
            [[nodiscard]] long position() const;

            /** @brief Drives an electronic lens to `position`. */
            void move_to_position(long position);

            /** @brief Queries `range()` and drives an electronic lens to infinity. */
            void move_to_infinity();

        private:

            friend class fujifilm::Camera;
            explicit Focus(fujifilm::Camera& camera) noexcept : camera_(camera) {}

            fujifilm::Camera& camera_;
        };

    } // namespace camera

} // namespace fujifilm
