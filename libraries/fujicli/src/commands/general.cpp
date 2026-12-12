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

    void run_detect(Args& args)
    {
        args.finish();
        lock_camera();
        const long count = fujifilm::SDK().detect();
        say(Style::ok, "[ok]   detect : " + std::to_string(count) + " camera(s)");
    }

    void run_info(Args& args)
    {
        args.finish();
        auto camera = open_camera();
        print_all_groups(camera);
    }

    void run_smoke(Args& args)
    {
        args.finish();
        lock_camera();
        fujifilm::SDK sdk;
        say(Style::run, "[run]  detect");
        const long count = sdk.detect();
        if (count < 1) {
            throw std::runtime_error("detect : no camera found");
        }
        say(Style::ok, "[ok]   detect : " + std::to_string(count) + " camera(s)");
        say(Style::run, "[run]  info");
        auto camera = sdk.open();
        print_all_groups(camera);
        say(Style::run, "[run]  camera preset alignment");
        camera.preset(fujifilm::camera::Preset::alignment());
        say(Style::run, "[run]  capture shoot --preview");
        camera.capture().shoot();
        print_image(camera.capture().wait_for_preview(ms{10000}));
        say(Style::ok, "[ok]   smoke : camera works");
    }

} // namespace fujicli
