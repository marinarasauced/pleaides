
#include "fujifilm/units.hpp"
#include "fujifilm/xt5.hpp"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>


namespace fujifilm::units {

    namespace {

        struct Shutter {
            long value;
            std::string_view label;
        };

        /**
         * @brief Nominal labels from the `XSDK_SHUTTER_*` names in `XAPI.h`, in seconds.
         *
         * Full and 1/3 stops first, then half stops (`*H`), so a label matches the 1/3-stop value.
         * The exact-second values (`*S`) are not used by the X-T5.
         */
        constexpr Shutter SHUTTER_SPEEDS[] = {
            {5, "1/180000"},
            {6, "1/160000"},
            {7, "1/128000"},
            {9, "1/102400"},
            {12, "1/80000"},
            {15, "1/65000"},
            {19, "1/51200"},
            {24, "1/40000"},
            {30, "1/32000"},
            {38, "1/25600"},
            {43, "1/24000"},
            {48, "1/20000"},
            {61, "1/16000"},
            {76, "1/13000"},
            {86, "1/12000"},
            {96, "1/10000"},
            {122, "1/8000"},
            {153, "1/6400"},
            {172, "1/6000"},
            {193, "1/5000"},
            {244, "1/4000"},
            {307, "1/3200"},
            {345, "1/3000"},
            {387, "1/2500"},
            {488, "1/2000"},
            {615, "1/1600"},
            {690, "1/1500"},
            {775, "1/1250"},
            {976, "1/1000"},
            {1230, "1/800"},
            {1381, "1/750"},
            {1550, "1/640"},
            {1953, "1/500"},
            {2460, "1/400"},
            {2762, "1/350"},
            {3100, "1/320"},
            {3906, "1/250"},
            {4921, "1/200"},
            {5524, "1/180"},
            {6200, "1/160"},
            {7812, "1/125"},
            {9843, "1/100"},
            {11048, "1/90"},
            {12401, "1/80"},
            {15625, "1/60"},
            {19686, "1/50"},
            {22097, "1/45"},
            {24803, "1/40"},
            {31250, "1/30"},
            {39372, "1/25"},
            {49606, "1/20"},
            {62500, "1/15"},
            {78745, "1/13"},
            {99212, "1/10"},
            {125000, "1/8"},
            {157490, "1/6"},
            {198425, "1/5"},
            {250000, "1/4"},
            {314980, "1/3"},
            {396850, "1/2.5"},
            {500000, "1/2"},
            {629960, "1/1.6"},
            {707106, "1/1.5"},
            {793700, "1/1.3"},
            {1000000, "1"},
            {1259921, "1.3"},
            {1587401, "1.6"},
            {2000000, "2"},
            {2519842, "2.5"},
            {3174802, "3"},
            {4000000, "4"},
            {5039684, "5"},
            {6349604, "6"},
            {8000000, "8"},
            {10079368, "10"},
            {12699208, "13"},
            {16000000, "15"},
            {20158736, "20"},
            {25398416, "25"},
            {32000000, "30"},
            {40317473, "40"},
            {50796833, "50"},
            {64000000, "60"},
            {80634947, "80"},
            {101593667, "100"},
            {64000030, "120"},
            {128000000, "125"},
            {161269894, "160"},
            {203187334, "200"},
            {64000060, "240"},
            {256000000, "250"},
            {322539788, "320"},
            {406374669, "400"},
            {64000090, "480"},
            {512000000, "500"},
            {645079577, "640"},
            {812749338, "800"},
            {64000120, "900"},
            {1024000000, "1000"},
            {1290159155, "1300"},
            {1625498677, "1600"},
            {64000150, "1800"},
            {2048000000, "2000"},
            {64000180, "3600"},
            {44194, "1/20"},
            {88388, "1/10"},
            {176776, "1/6"},
            {353553, "1/3"},
            {1414213, "1.5"},
            {2828427, "3"},
            {5656854, "6"},
            {11313708, "10"},
            {22627416, "20"},
        };

        constexpr long SHUTTER_PRECISE_BASE = 1000000000;
        constexpr long MAX_SHUTTER_SECONDS = 3600;

        /** @brief Returns the seconds of `1/x` or `x`, or a value <= 0 if `text` is not a number. */
        double seconds_of(std::string_view text) noexcept
        {
            const std::string s(text);
            char* end = nullptr;
            if (s.starts_with("1/")) {
                const double d = std::strtod(s.c_str() + 2, &end);
                return (*end == '\0' && d > 0.0) ? 1.0 / d : -1.0;
            }
            const double v = std::strtod(s.c_str(), &end);
            return (!s.empty() && *end == '\0') ? v : -1.0;
        }

        bool parse_integer(std::string_view text, long& value) noexcept
        {
            const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
            return !text.empty() && ec == std::errc{} && ptr == text.data() + text.size();
        }

    } // namespace


    std::string aperture_text(long value)
    {
        char buf[32];
        std::snprintf(buf, sizeof buf, "F%.1f", static_cast<double>(value) / 100.0);
        return buf;
    }

    long aperture_from_text(std::string_view text)
    {
        std::string_view t = text;
        if (t.starts_with("f/") || t.starts_with("F/")) {
            t.remove_prefix(2);
        } else if (t.starts_with('f') || t.starts_with('F')) {
            t.remove_prefix(1);
        } else {
            long raw = 0;
            if (parse_integer(t, raw) && raw > 0) {
                return raw;
            }
            throw std::invalid_argument("expected F<number> or N, got '" + std::string(text) + "'");
        }
        const std::string s(t);
        char* end = nullptr;
        const double f = std::strtod(s.c_str(), &end);
        if (s.empty() || *end != '\0' || !(f > 0.0)) {
            throw std::invalid_argument("expected F<number> or N, got '" + std::string(text) + "'");
        }
        return std::lround(f * 100.0);
    }

    std::string iso_text(long value)
    {
        if (value == XSDK_SENSITIVITY_AUTO) {
            return "auto";
        }
        if (value < 0) {
            return "auto " + std::to_string(-value);
        }
        return std::to_string(value);
    }

    std::string shutter_text(long value)
    {
        for (const auto& s : SHUTTER_SPEEDS) {
            if (s.value == value) {
                return std::string(s.label) + " s";
            }
        }
        if (value > SHUTTER_PRECISE_BASE) {
            char buf[32];
            std::snprintf(buf, sizeof buf, "1/%.1f s", static_cast<double>(value - SHUTTER_PRECISE_BASE) / 10.0);
            return buf;
        }
        return "unknown";
    }

    long shutter_from_text(std::string_view text)
    {
        std::string_view t = text;
        if (t.ends_with('s')) {
            t.remove_suffix(1);
        }
        long raw = 0;
        if (parse_integer(t, raw) && raw > MAX_SHUTTER_SECONDS) {
            return raw;
        }
        const double want = seconds_of(t);
        if (want > 0.0) {
            for (const auto& s : SHUTTER_SPEEDS) {
                const double have = seconds_of(s.label);
                if (have > 0.0 && std::abs(have - want) <= 0.03 * want) {
                    return s.value;
                }
            }
        }
        throw std::invalid_argument("unknown shutter speed '" + std::string(text) + "' (e.g. 1/125, 0.5, 2, 30)");
    }

    double shutter_seconds(long value)
    {
        for (const auto& s : SHUTTER_SPEEDS) {
            if (s.value == value) {
                return seconds_of(s.label);
            }
        }
        if (value > SHUTTER_PRECISE_BASE) {
            return 10.0 / static_cast<double>(value - SHUTTER_PRECISE_BASE);
        }
        return static_cast<double>(value) / 1e6;
    }

    std::chrono::milliseconds image_timeout(double exposure_seconds, std::chrono::milliseconds base)
    {
        if (exposure_seconds < 1.0) {
            return base;
        }
        return base + std::chrono::milliseconds{static_cast<long long>(std::llround(2.0 * exposure_seconds * 1000.0))};
    }

} // namespace fujifilm::units
