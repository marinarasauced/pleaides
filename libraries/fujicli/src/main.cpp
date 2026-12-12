
#include "cli.hpp"
#include "commands.hpp"

#include <fujifilm/error.hpp>
#include <fujifilm/xt5.hpp>

#include <iostream>
#include <string>


namespace fujicli {

    namespace {

        void run(Args& args)
        {
            if (args.empty() || args.peek() == "-h" || args.peek() == "--help") {
                print_usage(std::cout, top_commands());
                return;
            }
            if (args.peek().starts_with('-')) {
                throw UsageError("unknown option '" + std::string(args.peek()) + "' (see " + std::string(PROGRAM) + " -h)");
            }
            dispatch(args, "", top_commands());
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
                .summary = "apply settings, expose for the given seconds, and read the image (sets bulb if necessary)",
                .args = "seconds",
                .options = CAPTURE_READ_OPTIONS,
                .accepts_settings = true,
                .bulb = true,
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
    } catch (const fujifilm::Error& e) {
        std::string message = e.what();
        if (message.find("unread image") != std::string::npos) {
            message += " ; use 'fuji capture read' or 'fuji capture discard'";
        } else if (e.error_code() == XSDK_ERRCODE_BUSY || e.error_code() == XSDK_ERRCODE_RUNNING_OTHER_FUNCTION) {
            message += " ; wait, then read it with 'fuji capture read'";
        } else if (e.error_code() == XSDK_ERRCODE_COMBINATION && message.find("control priority is camera") != std::string::npos) {
            message += " ; check with 'fuji camera priority', set it with 'fuji camera priority pc'";
        }
        fujicli::print_error(message);
        return 1;
    } catch (const std::exception& e) {
        fujicli::print_error(e.what());
        return 1;
    }
    return 0;
}
