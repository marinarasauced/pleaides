#include "commands.hpp"

#include <fujifilm/xt5.hpp>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>


namespace fujicli {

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

        std::string format_aperture(long value)
        {
            char buf[32];
            std::snprintf(buf, sizeof buf, "F%.1f (%ld)", static_cast<double>(value) / 100.0, value);
            return buf;
        }

        std::string format_iso(long value)
        {
            if (value == XSDK_SENSITIVITY_AUTO) {
                return "auto (" + std::to_string(value) + ")";
            }
            if (value < 0) {
                return "auto " + std::to_string(-value) + " (" + std::to_string(value) + ")";
            }
            return std::to_string(value);
        }

        std::string format_shutter_speed(long value)
        {
            const std::string raw = " (" + std::to_string(value) + ")";
            for (const auto& s : SHUTTER_SPEEDS) {
                if (s.value == value) {
                    return std::string(s.label) + " s" + raw;
                }
            }
            if (value > SHUTTER_PRECISE_BASE) {
                char buf[32];
                std::snprintf(buf, sizeof buf, "1/%.1f s", static_cast<double>(value - SHUTTER_PRECISE_BASE) / 10.0);
                return buf + raw;
            }
            return "unknown" + raw;
        }

        /** @brief Parses `F4`, `f/4.0`, or a raw SDK value (F-number x 100). */
        long parse_aperture_value(std::string_view text, std::string_view label)
        {
            if (text.starts_with("f/") || text.starts_with("F/")) {
                text.remove_prefix(2);
            } else if (text.starts_with('f') || text.starts_with('F')) {
                text.remove_prefix(1);
            } else {
                return parse_long(text, label);
            }
            const std::string s(text);
            char* end = nullptr;
            const double f = std::strtod(s.c_str(), &end);
            if (s.empty() || *end != '\0' || f <= 0.0) {
                throw UsageError(std::string(label) + " : expected F<number> or N, got '" + s + "'");
            }
            return std::lround(f * 100.0);
        }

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

        /**
         * @brief Parses a shutter speed in seconds (`1/125`, `0.5`, `2`, with or without `s`) or a raw SDK value.
         *
         * An integer above `MAX_SHUTTER_SECONDS` is a raw SDK value, as printed by `fuji info`.
         */
        long parse_shutter_value(std::string_view text, std::string_view label)
        {
            std::string_view t = text;
            if (t.ends_with('s')) {
                t.remove_suffix(1);
            }
            if (t.find_first_not_of("0123456789") == std::string_view::npos && !t.empty()
                && parse_long(t, label) > MAX_SHUTTER_SECONDS) {
                return parse_long(t, label);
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
            throw UsageError(
                std::string(label) + " : unknown shutter speed '" + std::string(text) + "' (e.g. 1/125, 0.5, 2, 30, or bulb)"
            );
        }


        constexpr Name AE_MODES[] = {
            {"manual",   XSDK_AE_OFF},
            {"aperture", XSDK_AE_APERTURE_PRIORITY},
            {"shutter",  XSDK_AE_SHUTTER_PRIORITY},
            {"program",  XSDK_AE_PROGRAM},
        };

        Value parse_ae_mode(std::string_view text, std::string_view label)
        {
            const long value = parse_named_or_long(text, label, AE_MODES, "manual|aperture|shutter|program|N");
            return Value{
                .display = name_of(value, AE_MODES),
                .apply = [value](fujifilm::Camera& camera) { camera.exposure().set_ae_mode(value); },
            };
        }

        Value parse_aperture(std::string_view text, std::string_view label)
        {
            const long value = parse_aperture_value(text, label);
            return Value{
                .display = format_aperture(value),
                .apply = [value](fujifilm::Camera& camera) { camera.exposure().set_aperture(value); },
            };
        }

        Value parse_iso(std::string_view text, std::string_view label)
        {
            const long value = parse_long(text, label);
            return Value{
                .display = format_iso(value),
                .apply = [value](fujifilm::Camera& camera) { camera.exposure().set_iso(value); },
            };
        }

        Value parse_shutter_speed(std::string_view text, std::string_view label)
        {
            if (text == "bulb") {
                return Value{
                    .display = "bulb",
                    .apply = [](fujifilm::Camera& camera) { camera.exposure().set_bulb_mode(); },
                };
            }
            const long value = parse_shutter_value(text, label);
            return Value{
                .display = format_shutter_speed(value),
                .apply = [value](fujifilm::Camera& camera) { camera.exposure().set_shutter_speed(value); },
            };
        }

    } // namespace


    std::string shutter_text(long value)
    {
        return format_shutter_speed(value);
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

    std::span<const Entry> exposure_commands()
    {
        static const Entry commands[] = {
            {Attribute{
                .name = "ae_mode",
                .summary = "AE mode",
                .value_hint = "manual|aperture|shutter|program|N",
                .get = [](fujifilm::Camera& camera) { return name_of(camera.exposure().ae_mode(), AE_MODES); },
                .parse = parse_ae_mode,
            }},
            {Attribute{
                .name = "aperture",
                .summary = "aperture (N = F-number x 100)",
                .value_hint = "F<number>|N",
                .get = [](fujifilm::Camera& camera) { return format_aperture(camera.exposure().aperture()); },
                .parse = parse_aperture,
            }},
            {Attribute{
                .name = "iso",
                .summary = "ISO sensitivity",
                .value_hint = "N",
                .get = [](fujifilm::Camera& camera) { return format_iso(camera.exposure().iso()); },
                .parse = parse_iso,
            }},
            {Attribute{
                .name = "shutter_speed",
                .summary = "shutter speed in seconds",
                .value_hint = "1/125|0.5|30|bulb|N",
                .get = [](fujifilm::Camera& camera) -> std::string {
                    const auto s = camera.exposure().shutter_speed();
                    return s.bulb ? "bulb" : format_shutter_speed(s.value);
                },
                .parse = parse_shutter_speed,
            }},
        };
        return commands;
    }

} // namespace fujicli
