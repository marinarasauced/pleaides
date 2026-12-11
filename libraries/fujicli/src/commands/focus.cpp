#include "commands.hpp"

#include <fujifilm/xt5.hpp>

#include <sstream>


namespace fujicli {

    namespace {

        constexpr Name FOCUS_MODES[] = {
            {"manual", XT5_FOCUSMODE_MANUAL},
            {"afs",    XT5_FOCUSMODE_AFS},
            {"afc",    XT5_FOCUSMODE_AFC},
        };

        Value parse_focus_mode(std::string_view text, std::string_view label)
        {
            const long value = parse_named_or_long(text, label, FOCUS_MODES, "manual|afs|afc|N");
            return Value{
                .display = name_of(value, FOCUS_MODES),
                .apply = [value](fujifilm::Camera& camera) { camera.focus().set_mode(value); },
            };
        }

        Value parse_focus_position(std::string_view text, std::string_view label)
        {
            if (text == "infinity") {
                return Value{
                    .display = "infinity",
                    .apply = [](fujifilm::Camera& camera) { camera.focus().move_to_infinity(); },
                };
            }
            const long value = parse_long(text, label);
            return Value{
                .display = std::to_string(value),
                .apply = [value](fujifilm::Camera& camera) { camera.focus().move_to_position(value); },
            };
        }

    } // namespace


    std::span<const Entry> focus_commands()
    {
        static const Entry commands[] = {
            {Attribute{
                .name = "mode",
                .summary = "focus mode",
                .value_hint = "manual|afs|afc|N",
                .get = [](fujifilm::Camera& camera) { return name_of(camera.focus().mode(), FOCUS_MODES); },
                .parse = parse_focus_mode,
            }},
            {Attribute{
                .name = "position",
                .summary = "lens focus pulse position",
                .value_hint = "infinity|N",
                .get = [](fujifilm::Camera& camera) { return std::to_string(camera.focus().position()); },
                .parse = parse_focus_position,
            }},
            {Attribute{
                .name = "range",
                .summary = "lens focus pulse bounds",
                .get = [](fujifilm::Camera& camera) {
                    const auto range = camera.focus().range();
                    std::ostringstream out;
                    out << "infinity " << range.infinity
                        << ", min_distance " << range.min_distance
                        << ", oversearch_infinity " << range.oversearch_infinity
                        << ", oversearch_min_distance " << range.oversearch_min_distance
                        << ", dof_cap " << range.dof_cap
                        << ", min_step " << range.min_step
                        << (range.valid() ? "" : " (not valid)");
                    return out.str();
                },
            }},
        };
        return commands;
    }

} // namespace fujicli
