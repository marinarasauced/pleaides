#include "commands.hpp"

#include <fujifilm/units.hpp>
#include <fujifilm/xt5.hpp>

#include <stdexcept>
#include <string>


namespace fujicli {

    namespace {

        namespace units = fujifilm::units;

        std::string with_raw(std::string text, long value)
        {
            return text + " (" + std::to_string(value) + ")";
        }

        std::string format_aperture(long value) { return with_raw(units::aperture_text(value), value); }
        std::string format_iso(long value) { return value < 0 ? with_raw(units::iso_text(value), value) : units::iso_text(value); }
        std::string format_shutter_speed(long value) { return with_raw(units::shutter_text(value), value); }

        /** @brief Runs the library parser `parse` and turns its `std::invalid_argument` into a `UsageError`. */
        long parse_with(long (*parse)(std::string_view), std::string_view text, std::string_view label)
        {
            try {
                return parse(text);
            } catch (const std::invalid_argument& e) {
                throw UsageError(std::string(label) + " : " + e.what());
            }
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
            const long value = parse_with(units::aperture_from_text, text, label);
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
            const long value = parse_with(units::shutter_from_text, text, label);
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
