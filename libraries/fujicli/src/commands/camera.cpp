#include "commands.hpp"

#include <fujifilm/xt5.hpp>

#include <unistd.h>

#include <optional>


namespace fujicli {

    namespace {

        constexpr Name PRIORITIES[] = {
            {"camera", XSDK_PRIORITY_CAMERA},
            {"pc",     XSDK_PRIORITY_PC},
        };

        constexpr std::string_view PRESET_CHOICES[] = {
            "alignment",
            "astrophotography",
        };

        Value parse_priority(std::string_view text, std::string_view label)
        {
            const long value = parse_named_or_long(text, label, PRIORITIES, "camera|pc|N");
            return Value{
                .display = name_of(value, PRIORITIES),
                .apply = [value](fujifilm::Camera& camera) { camera.set_priority(value); },
            };
        }

        Value parse_preset(std::string_view text, std::string_view label)
        {
            if (text == "alignment") {
                return Value{
                    .display = "alignment",
                    .apply = [](fujifilm::Camera& camera) {
                        camera.preset(fujifilm::camera::Preset::alignment());
                    },
                };
            }
            if (text == "astrophotography") {
                return Value{
                    .display = "astrophotography",
                    .apply = [](fujifilm::Camera& camera) {
                        camera.preset(fujifilm::camera::Preset::astrophotography());
                    },
                };
            }
            throw UsageError(std::string(label) + " : expected alignment|astrophotography, got '" + std::string(text) + "'");
        }

    } // namespace


    std::span<const Entry> camera_commands()
    {
        static const Entry commands[] = {
            {Attribute{
                .name = "vendor",
                .summary = "USB/PTP vendor name",
                .get = [](fujifilm::Camera& camera) { return camera.info().vendor; },
            }},
            {Attribute{
                .name = "manufacturer",
                .summary = "camera manufacturer",
                .get = [](fujifilm::Camera& camera) { return camera.info().manufacturer; },
            }},
            {Attribute{
                .name = "product",
                .summary = "camera product name",
                .get = [](fujifilm::Camera& camera) { return camera.info().product; },
            }},
            {Attribute{
                .name = "firmware",
                .summary = "firmware version",
                .get = [](fujifilm::Camera& camera) { return camera.info().firmware; },
            }},
            {Attribute{
                .name = "serial",
                .summary = "serial number",
                .get = [](fujifilm::Camera& camera) { return camera.info().serial; },
            }},
            {Attribute{
                .name = "mode",
                .summary = "capability bitmask",
                .get = [](fujifilm::Camera& camera) { return hex(camera.mode()); },
            }},
            {Attribute{
                .name = "priority",
                .summary = "control priority",
                .value_hint = "camera|pc|N",
                .get = [](fujifilm::Camera& camera) { return name_of(camera.priority(), PRIORITIES); },
                .parse = parse_priority,
            }},
            {Attribute{
                .name = "preset",
                .summary = "configuration preset",
                .value_hint = "alignment|astrophotography",
                .choices = PRESET_CHOICES,
                .parse = parse_preset,
            }},
        };
        return commands;
    }

    void print_camera_group(std::string_view prefix, fujifilm::Camera& camera)
    {
        const std::string p(prefix);
        std::optional<fujifilm::Camera::Info> info;
        std::string info_error;
        try {
            info = camera.info();
        } catch (const fujifilm::Error& e) {
            info_error = paint("unavailable (" + std::string(e.what()) + ")", Style::note, STDOUT_FILENO);
        }

        auto print_info_field = [&](std::string_view name, const std::string& value) {
            print(p + "." + std::string(name), info ? std::string_view(value) : std::string_view(info_error));
        };

        print_info_field("vendor", info ? info->vendor : "");
        print_info_field("manufacturer", info ? info->manufacturer : "");
        print_info_field("product", info ? info->product : "");
        print_info_field("firmware", info ? info->firmware : "");
        print_info_field("serial", info ? info->serial : "");

        for (const std::string_view name : {"mode", "priority"}) {
            if (const auto* attr = find_attribute(camera_commands(), name)) {
                print_attribute(p + "." + std::string(name), *attr, camera);
            }
        }
    }

} // namespace fujicli
