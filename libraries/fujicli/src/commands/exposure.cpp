#include "commands.hpp"

#include <fujifilm/xt5.hpp>


namespace fujicli {

    namespace {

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
            const long value = parse_long(text, label);
            return Value{
                .display = std::to_string(value),
                .apply = [value](fujifilm::Camera& camera) { camera.exposure().set_aperture(value); },
            };
        }

        Value parse_iso(std::string_view text, std::string_view label)
        {
            const long value = parse_long(text, label);
            return Value{
                .display = std::to_string(value),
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
            const long value = parse_long(text, label);
            return Value{
                .display = std::to_string(value),
                .apply = [value](fujifilm::Camera& camera) { camera.exposure().set_shutter_speed(value); },
            };
        }

    } // namespace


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
                .summary = "aperture (SDK value)",
                .value_hint = "N",
                .get = [](fujifilm::Camera& camera) { return std::to_string(camera.exposure().aperture()); },
                .parse = parse_aperture,
            }},
            {Attribute{
                .name = "iso",
                .summary = "ISO sensitivity",
                .value_hint = "N",
                .get = [](fujifilm::Camera& camera) { return std::to_string(camera.exposure().iso()); },
                .parse = parse_iso,
            }},
            {Attribute{
                .name = "shutter_speed",
                .summary = "shutter speed (SDK value)",
                .value_hint = "bulb|N",
                .get = [](fujifilm::Camera& camera) -> std::string {
                    const auto s = camera.exposure().shutter_speed();
                    return s.bulb ? "bulb" : std::to_string(s.value);
                },
                .parse = parse_shutter_speed,
            }},
        };
        return commands;
    }

} // namespace fujicli
