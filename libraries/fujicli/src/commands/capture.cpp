#include "commands.hpp"

#include <fujifilm/xt5.hpp>

#include <signal.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <thread>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <optional>
#include <stdexcept>


namespace fujicli {

    namespace {

        constexpr Name RECORDING_MODES[] = {
            {"rawjpeg", XSDK_MEDIAREC_RAWJPEG},
            {"raw",     XSDK_MEDIAREC_RAW},
            {"jpeg",    XSDK_MEDIAREC_JPEG},
            {"off",     XSDK_MEDIAREC_OFF},
        };

        constexpr Name IMAGE_QUALITIES[] = {
            {"raw",           XT5_IMAGEQUALITY_RAW},
            {"fine",          XT5_IMAGEQUALITY_FINE},
            {"normal",        XT5_IMAGEQUALITY_NORMAL},
            {"raw_fine",      XT5_IMAGEQUALITY_RAW_FINE},
            {"raw_normal",    XT5_IMAGEQUALITY_RAW_NORMAL},
            {"superfine",     XT5_IMAGEQUALITY_SUPERFINE},
            {"raw_superfine", XT5_IMAGEQUALITY_RAW_SUPERFINE},
        };

        Value parse_recording_mode(std::string_view text, std::string_view label)
        {
            const long value = parse_named_or_long(text, label, RECORDING_MODES, "rawjpeg|raw|jpeg|off|N");
            return Value{
                .display = name_of(value, RECORDING_MODES),
                .apply = [value](fujifilm::Camera& camera) { camera.capture().set_recording_mode(value); },
            };
        }

        Value parse_image_quality(std::string_view text, std::string_view label)
        {
            const long value = parse_named_or_long(
                text, label, IMAGE_QUALITIES, "raw|fine|normal|raw_fine|raw_normal|superfine|raw_superfine|N"
            );
            return Value{
                .display = name_of(value, IMAGE_QUALITIES),
                .apply = [value](fujifilm::Camera& camera) { camera.capture().set_image_quality(value); },
            };
        }

        struct CaptureOptions {
            std::optional<ms> duration;
            bool preview{false};
            std::optional<std::string> out;
            ms timeout{15000};
            bool timeout_set{false};
            std::map<std::string, Value, std::less<>> settings;
        };

        const Setting* match_setting(std::string_view arg) noexcept
        {
            for (const auto& setting : ordered_settings()) {
                if (arg == "--" + std::string(setting.key)) {
                    return &setting;
                }
                for (const auto alias : setting.aliases) {
                    if (arg == alias) {
                        return &setting;
                    }
                }
            }
            return nullptr;
        }

        std::string words_of(std::string label)
        {
            std::replace(label.begin(), label.end(), '.', ' ');
            return label;
        }

        CaptureOptions parse_options(Args& args, const std::string& label, bool setup, bool duration)
        {
            CaptureOptions options;
            while (!args.empty()) {
                const auto arg = args.next("option");
                if (arg == "--preview") {
                    options.preview = true;
                    continue;
                }
                if (arg == "--out") {
                    options.out = std::string(args.next("value for --out"));
                    continue;
                }
                if (arg == "--timeout") {
                    const long v = parse_long(args.next("value for --timeout"), "--timeout");
                    if (v <= 0) {
                        throw UsageError("--timeout : expected a value > 0");
                    }
                    options.timeout = ms{v};
                    options.timeout_set = true;
                    continue;
                }
                if (setup) {
                    if (const auto* setting = match_setting(arg)) {
                        auto value = setting->attribute->parse(args.next("value for " + std::string(arg)), setting->key);
                        options.settings.insert_or_assign(std::string(setting->key), std::move(value));
                        continue;
                    }
                }
                if (duration && !options.duration && !arg.starts_with("--")) {
                    const double s = parse_double(arg, label);
                    if (s <= 0.0) {
                        throw UsageError(label + " : expected a duration > 0 seconds");
                    }
                    options.duration = ms{static_cast<long long>(std::llround(s * 1000.0))};
                    continue;
                }
                throw UsageError(label + " : unknown option '" + std::string(arg) + "'");
            }
            if (duration) {
                if (const auto it = options.settings.find("exposure.shutter_speed");
                    it != options.settings.end() && it->second.display != "bulb") {
                    throw UsageError(
                        label + " : uses bulb for the given seconds, so --shutter does not apply"
                        " ; for a set shutter speed, use 'fuji shoot --shutter " + it->second.display.substr(0, it->second.display.find(' ')) + "'"
                    );
                }
            }
            if (duration && !options.duration) {
                throw UsageError(label + " : missing seconds (e.g. fuji " + words_of(label) + " 30)");
            }
            return options;
        }

        void apply(fujifilm::Camera& camera, const CaptureOptions& options)
        {
            for (const auto& setting : ordered_settings()) {
                if (const auto it = options.settings.find(setting.key); it != options.settings.end()) {
                    apply_setting(setting.key, it->second, camera);
                }
            }
        }

        /** @brief Switches to manual AE if both aperture and shutter speed were requested without an explicit AE mode. */
        void ensure_manual_if_aperture_and_shutter(fujifilm::Camera& camera, const CaptureOptions& options)
        {
            if (options.settings.contains("exposure.aperture")
                && options.settings.contains("exposure.shutter_speed")
                && !options.settings.contains("exposure.ae_mode")) {
                if (camera.exposure().ae_mode() != XSDK_AE_OFF) {
                    retry_busy([&] { camera.exposure().set_ae_mode(XSDK_AE_OFF); });
                    say(Style::ok, "[ok]   exposure.ae_mode : manual");
                }
            }
        }

        /** @brief Sets manual AE mode and bulb shutter if the camera is not in bulb mode. */
        /** @brief Sets bulb if necessary and returns the shutter speed it replaced, or `std::nullopt`. */
        std::optional<long> ensure_bulb(fujifilm::Camera& camera, const CaptureOptions& options)
        {
            if (options.settings.contains("exposure.shutter_speed")) {
                return std::nullopt;
            }
            fujifilm::camera::Exposure::ShutterSpeed before;
            retry_busy([&] { before = camera.exposure().shutter_speed(); });
            if (before.bulb) {
                return std::nullopt;
            }
            say(Style::note, "       shutter is not bulb : setting it");
            if (camera.exposure().ae_mode() != XSDK_AE_OFF) {
                retry_busy([&] { camera.exposure().set_ae_mode(XSDK_AE_OFF); });
                say(Style::ok, "[ok]   exposure.ae_mode : manual");
            }
            retry_busy([&] { camera.exposure().set_bulb_mode(); });
            say(Style::ok, "[ok]   exposure.shutter_speed : bulb");
            return before.value;
        }

        /** @brief Sets the shutter speed back to `value` ; prints a note if the camera refuses. */
        void restore_shutter(fujifilm::Camera& camera, long value) noexcept
        {
            try {
                retry_busy([&] { camera.exposure().set_shutter_speed(value); }, ms{30000});
                say(Style::ok, "[ok]   exposure.shutter_speed : " + shutter_text(value) + " (restored)");
            } catch (const std::exception& e) {
                say(Style::note, std::string("       shutter speed not restored : ") + e.what());
            }
        }

        void save(const fujifilm::Image& image, const std::string& path)
        {
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            if (!out) {
                throw std::runtime_error("cannot open " + path);
            }
            out.write(reinterpret_cast<const char*>(image.data.data()), static_cast<std::streamsize>(image.data.size()));
            if (!out) {
                throw std::runtime_error("cannot write " + path);
            }
            say(Style::ok, "[ok]   saved " + path + " : " + std::to_string(image.data.size()) + " bytes");
            const auto lower = [](std::string s) {
                std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                return s;
            };
            const std::string ext = lower(image.extension());
            const auto dot = path.find_last_of('.');
            const std::string have = dot == std::string::npos ? "" : lower(path.substr(dot));
            if (!ext.empty() && have != ext) {
                say(Style::note, "       the image is " + ext + " but the path ends in '" + have + "'");
            }
        }

        void read(fujifilm::Camera& camera, const CaptureOptions& options)
        {
            char wait[64];
            std::snprintf(wait, sizeof wait, "%g", static_cast<double>(options.timeout.count()) / 1000.0);
            say(Style::run, std::string("[run]  capture read") + (options.preview ? " --preview" : "") + " : waiting up to " + wait + " s");
            const auto image = options.preview
                ? camera.capture().wait_for_preview(options.timeout)
                : camera.capture().wait_for_image(options.timeout);
            print_image(image);
            if (options.out) {
                save(image, *options.out);
            }
        }

        void run_read(Args& args)
        {
            const auto options = parse_options(args, "capture.read", false, false);
            auto camera = open_camera();
            read(camera, options);
        }

        void run_discard(Args& args)
        {
            ms timeout{5000};
            while (!args.empty()) {
                const auto arg = args.next("option");
                if (arg != "--timeout") {
                    throw UsageError("capture.discard : unknown option '" + std::string(arg) + "'");
                }
                const long v = parse_long(args.next("value for --timeout"), "--timeout");
                if (v <= 0) {
                    throw UsageError("--timeout : expected a value > 0");
                }
                timeout = ms{v};
            }
            auto camera = open_camera();
            const auto deadline = std::chrono::steady_clock::now() + timeout;
            while (true) {
                try {
                    camera.capture().discard();
                    break;
                } catch (const fujifilm::Error& e) {
                    const bool empty = e.error_code() == XSDK_ERRCODE_SEQUENCE;
                    if (!(empty || e.error_code() == XSDK_ERRCODE_BUSY)) {
                        throw;
                    }
                    if (std::chrono::steady_clock::now() >= deadline) {
                        if (empty) {
                            throw std::runtime_error("capture discard : no image in the camera buffer");
                        }
                        throw;
                    }
                }
                std::this_thread::sleep_for(ms{200});
            }
            say(Style::ok, "[ok]   capture discard : dropped head image from camera buffer");
        }

        constexpr std::string_view ALIAS_PRIORITY[]      = {"--priority"};
        constexpr std::string_view ALIAS_PRESET[]        = {"--preset"};
        constexpr std::string_view ALIAS_REC_MODE[]      = {"--recording-mode"};
        constexpr std::string_view ALIAS_IMG_QUALITY[]   = {"--image-quality"};
        constexpr std::string_view ALIAS_AE_MODE[]       = {"--ae-mode"};
        constexpr std::string_view ALIAS_APERTURE[]      = {"--aperture"};
        constexpr std::string_view ALIAS_ISO[]           = {"--iso"};
        constexpr std::string_view ALIAS_SHUTTER[]       = {"--shutter", "--shutter-speed"};
        constexpr std::string_view ALIAS_FOCUS_MODE[]    = {"--focus-mode"};
        constexpr std::string_view ALIAS_FOCUS_POS[]     = {"--focus"};

        volatile std::sig_atomic_t interrupted = 0;

        void on_interrupt(int) { interrupted = 1; }

        /**
         * @brief Runs a bulb exposure of `duration`; Ctrl-C (SIGINT) or SIGTERM closes the shutter early.
         *
         * A second signal ends the program, because the handler is reset after the first one.
         */
        void expose_interruptible(fujifilm::Camera& camera, ms duration)
        {
            struct sigaction action{};
            action.sa_handler = on_interrupt;
            action.sa_flags = SA_RESETHAND;
            sigemptyset(&action.sa_mask);
            struct sigaction old_int{}, old_term{};
            sigaction(SIGINT, &action, &old_int);
            sigaction(SIGTERM, &action, &old_term);
            interrupted = 0;

            retry_busy([&] { camera.capture().bulb_start(); });
            const auto start = std::chrono::steady_clock::now();
            const auto end = start + duration;
            while (!interrupted && std::chrono::steady_clock::now() < end) {
                std::this_thread::sleep_for(std::min(ms{50}, std::chrono::duration_cast<ms>(end - std::chrono::steady_clock::now())));
            }
            camera.capture().bulb_stop();

            sigaction(SIGINT, &old_int, nullptr);
            sigaction(SIGTERM, &old_term, nullptr);
            if (interrupted) {
                const auto done = std::chrono::duration_cast<ms>(std::chrono::steady_clock::now() - start);
                say(Style::note, "       interrupted : shutter closed after " + std::to_string(done.count()) + " ms");
            }
        }

    } // namespace


    void run_shoot(Args& args)
    {
        auto options = parse_options(args, "shoot", true, false);
        auto camera = open_camera();
        ensure_manual_if_aperture_and_shutter(camera, options);
        apply(camera, options);
        fujifilm::camera::Exposure::ShutterSpeed shutter;
        retry_busy([&] { shutter = camera.exposure().shutter_speed(); });
        if (shutter.bulb) {
            throw std::runtime_error(
                "shoot : shutter speed is bulb ; set one with --shutter (e.g. --shutter 1/125), or use 'fuji expose <seconds>'"
            );
        }
        const double seconds = shutter_seconds(shutter.value);
        if (!options.timeout_set && seconds >= 1.0) {
            options.timeout += ms{static_cast<long long>(std::llround(2.0 * seconds * 1000.0))};
        }
        std::string what = "[run]  capture shoot";
        if (seconds >= 1.0) {
            char buf[48];
            std::snprintf(buf, sizeof buf, " : %g s exposure", seconds);
            what += buf;
        }
        say(Style::run, what);
        retry_busy([&] { camera.capture().shoot(); });
        read(camera, options);
    }

    void run_expose(Args& args)
    {
        auto options = parse_options(args, "expose", true, true);
        if (!options.timeout_set) {
            options.timeout += *options.duration;
        }
        auto camera = open_camera();
        apply(camera, options);
        const auto previous = ensure_bulb(camera, options);
        say(Style::run, "[run]  capture expose : " + std::to_string(options.duration->count()) + " ms");
        try {
            expose_interruptible(camera, *options.duration);
            read(camera, options);
        } catch (...) {
            if (previous) {
                restore_shutter(camera, *previous);
            }
            throw;
        }
        if (previous) {
            restore_shutter(camera, *previous);
        }
    }

    std::span<const Entry> capture_commands()
    {
        static const Entry commands[] = {
            {Action{
                .name = "shoot",
                .summary = "apply the settings, release the shutter, and read the image",
                .options = CAPTURE_READ_OPTIONS,
                .accepts_settings = true,
                .run = run_shoot,
            }},
            {Action{
                .name = "expose",
                .summary = "apply the settings, expose for the given seconds, and read the image (sets bulb if necessary)",
                .args = "seconds",
                .options = CAPTURE_READ_OPTIONS,
                .accepts_settings = true,
                .bulb = true,
                .run = run_expose,
            }},
            {Action{
                .name = "read",
                .summary = "read the image in the camera buffer",
                .options = CAPTURE_READ_OPTIONS,
                .run = run_read,
            }},
            {Action{
                .name = "discard",
                .summary = "drop the head image from the camera buffer",
                .options = "  --timeout MS  wait MS milliseconds for an image (default : 5000)\n",
                .run = run_discard,
            }},
            {Attribute{
                .name = "recording_mode",
                .summary = "recording mode",
                .value_hint = "rawjpeg|raw|jpeg|off|N",
                .get = [](fujifilm::Camera& camera) {
                    return name_of(camera.capture().recording_mode(), RECORDING_MODES);
                },
                .parse = parse_recording_mode,
            }},
            {Attribute{
                .name = "image_quality",
                .summary = "image quality",
                .value_hint = "raw|fine|normal|raw_fine|raw_normal|superfine|raw_superfine|N",
                .get = [](fujifilm::Camera& camera) {
                    return name_of(camera.capture().image_quality(), IMAGE_QUALITIES);
                },
                .parse = parse_image_quality,
            }},
        };
        return commands;
    }

    std::span<const Setting> ordered_settings()
    {
        static const Setting settings[] = {
            {"camera.priority",        find_attribute(camera_commands(), "priority"),         ALIAS_PRIORITY},
            {"camera.preset",          find_attribute(camera_commands(), "preset"),           ALIAS_PRESET},
            {"capture.recording_mode", find_attribute(capture_commands(), "recording_mode"),  ALIAS_REC_MODE},
            {"capture.image_quality",  find_attribute(capture_commands(), "image_quality"),   ALIAS_IMG_QUALITY},
            {"exposure.ae_mode",       find_attribute(exposure_commands(), "ae_mode"),        ALIAS_AE_MODE},
            {"exposure.aperture",      find_attribute(exposure_commands(), "aperture"),       ALIAS_APERTURE},
            {"exposure.iso",           find_attribute(exposure_commands(), "iso"),            ALIAS_ISO},
            {"exposure.shutter_speed", find_attribute(exposure_commands(), "shutter_speed"),  ALIAS_SHUTTER},
            {"focus.mode",             find_attribute(focus_commands(), "mode"),              ALIAS_FOCUS_MODE},
            {"focus.position",         find_attribute(focus_commands(), "position"),          ALIAS_FOCUS_POS},
        };
        return settings;
    }

} // namespace fujicli
