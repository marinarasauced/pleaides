#pragma once

#include "fujifilm/xt5.hpp"

#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>


namespace fujifilm {

    /**
     * @brief Runtime errors for the Fujifilm SDK.
     */
    class Error : public std::runtime_error
    {
    public:

        Error(
            const std::string& message,
            long api_code = 0,
            long error_code = 0
        ) :
            std::runtime_error(message),
            api_code_(api_code),
            error_code_(error_code)
        {
        }


        /** @brief Returns the SDK API code. */
        [[nodiscard]] long api_code() const noexcept { return api_code_; }

        /** @brief Returns the SDK error code. */
        [[nodiscard]] long error_code() const noexcept { return error_code_; }

    private:

        long api_code_{0};
        long error_code_{0};
    };

} // namespace fujifilm
