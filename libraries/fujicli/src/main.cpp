
#include "cli.hpp"
#include "commands.hpp"

#include <iostream>
#include <optional>


namespace fujicli {

    namespace {

        /**
         * @brief Reads the global options from `args`.
         * 
         * @return Global options, or `std::nullopt` if usage was printed.
         */
        std::optional<Options> parse_options(Args& args)
        {
            Options options;
            while (!args.empty() && args.peek().starts_with('-')) {
                const auto arg = args.next("option");
                if (arg == "-h" || arg == "--help") {
                    print_usage(std::cout, top_commands());
                    return std::nullopt;
                } else if (arg == "--index") {
                    const long index = parse_long(args.next("value for --index"), "--index");
                    if (index < 0) {
                        throw UsageError("--index : expected a value >= 0");
                    }
                    options.index = static_cast<int>(index);
                } else if (arg == "--wifi") {
                    options.interface_type = fujifilm::Interface::wifi_local;
                } else if (arg == "--lib") {
                    options.library_path = std::string(args.next("value for --lib"));
                } else {
                    throw UsageError("unknown option '" + std::string(arg) + "'");
                }
            }
            return options;
        }

        void run(Args& args)
        {
            const auto options = parse_options(args);
            if (!options) {
                return;
            }
            if (args.empty()) {
                throw UsageError("missing command (see " + std::string(PROGRAM) + " -h)");
            }
            dispatch(*options, args, "", top_commands());
        }

    } // namespace


    std::span<const Entry> top_commands()
    {
        static const Entry commands[] = {
            {Action{
                .name = "detect",
                .summary = "print the number of connected cameras",
                .run = run_detect,
            }},
            {Action{
                .name = "info",
                .summary = "print the camera, capture, exposure, and focus attributes",
                .run = run_info,
            }},
            {Action{
                .name = "shoot",
                .summary = "apply settings, release the shutter, and read the image",
                .options = CAPTURE_READ_OPTIONS,
                .accepts_settings = true,
                .run = run_shoot,
            }},
            {Action{
                .name = "expose",
                .summary = "apply settings, expose for S seconds, and read the image (sets bulb if necessary)",
                .args = "S",
                .options = CAPTURE_READ_OPTIONS,
                .accepts_settings = true,
                .run = run_expose,
            }},
            {Group{
                .name = "camera",
                .summary = "print the camera attributes, or set the priority or preset",
                .children = camera_commands(),
                .print_all = print_camera_group,
            }},
            {Group{
                .name = "capture",
                .summary = "shoot, expose, read, and discard images, or set recording mode or image quality",
                .children = capture_commands(),
            }},
            {Group{
                .name = "exposure",
                .summary = "print the exposure attributes, or set one",
                .children = exposure_commands(),
            }},
            {Group{
                .name = "focus",
                .summary = "print the focus attributes, or set one",
                .children = focus_commands(),
            }},
            {Action{
                .name = "smoke",
                .summary = "run the hardware bring-up check (alignment preset and preview)",
                .run = run_smoke,
            }},
        };
        return commands;
    }

} // namespace fujicli


/**
 * @brief Runs `fuji`.
 * 
 * @return Exit code : `0` for success, `1` if a camera command failed, `2` for a usage error.
 */
int main(int argc, char** argv)
{
    fujicli::Args args{
        argc > 1 ? std::span<char*>(argv + 1, static_cast<std::size_t>(argc - 1)) : std::span<char*>{}
    };
    try {
        fujicli::run(args);
    } catch (const fujicli::UsageError& e) {
        fujicli::print_error(e.what());
        return 2;
    } catch (const std::exception& e) {
        fujicli::print_error(e.what());
        return 1;
    }
    return 0;
}
