#include "commands.hpp"

#include <stdexcept>
#include <variant>


namespace fujicli {

    void print_all_groups(fujifilm::Camera& camera)
    {
        for (const auto& entry : top_commands()) {
            if (const auto* group = std::get_if<Group>(&entry.item)) {
                print_group(group->name, *group, camera);
            }
        }
    }

    void run_detect(const Options& options, Args& args)
    {
        args.finish();
        const long count = fujifilm::SDK(options.library_path).detect(options.interface_type);
        say(Style::ok, "[ok]   detect : " + std::to_string(count) + " camera(s)");
    }

    void run_info(const Options& options, Args& args)
    {
        args.finish();
        auto camera = open_camera(options);
        print_all_groups(camera);
    }

    void run_smoke(const Options& options, Args& args)
    {
        args.finish();
        fujifilm::SDK sdk(options.library_path);
        say(Style::run, "[run]  detect");
        const long count = sdk.detect(options.interface_type);
        if (count <= options.index) {
            throw std::runtime_error(
                "detect : " + std::to_string(count) + " camera(s), no camera at index " + std::to_string(options.index)
            );
        }
        say(Style::ok, "[ok]   detect : " + std::to_string(count) + " camera(s)");
        say(Style::run, "[run]  info");
        auto camera = sdk.open(options.index, options.interface_type);
        print_all_groups(camera);
        say(Style::run, "[run]  camera preset alignment");
        camera.preset(fujifilm::camera::Preset::alignment());
        say(Style::run, "[run]  capture shoot --preview");
        camera.capture().shoot();
        print_image(camera.capture().wait_for_preview(ms{10000}));
        say(Style::ok, "[ok]   smoke : camera works");
    }

} // namespace fujicli
