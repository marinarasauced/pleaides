#include <fujifilm/fujifilm.hpp>
#include <fujifilm/xt5.hpp>

#include <pybind11/pybind11.h>
#include <pybind11/stl.h>

#include <pybind11/functional.h>

#include <atomic>
#include <chrono>
#include <exception>
#include <future>
#include <memory>
#include <optional>
#include <string>

namespace py = pybind11;


namespace {

    using ms = std::chrono::milliseconds;

    /** @brief Flag that ends a bulb exposure early ; `set()` works from any thread. */
    struct Cancel {
        std::atomic<bool> flag{false};
    };

    /**
     * @brief Runs `Capture::expose()` on a worker thread and checks for Python signals every 50 ms.
     *
     * @details
     * On a signal (Ctrl-C) it sets the cancel flag, waits for the shutter to close and the shutter speed to come back, then raises the Python exception.
     */
    fujifilm::camera::ExposeResult expose(
        fujifilm::camera::Capture& capture,
        long duration_ms,
        bool restore_shutter,
        std::shared_ptr<Cancel> cancel
    )
    {
        if (!cancel) {
            cancel = std::make_shared<Cancel>();
        }
        auto task = std::async(std::launch::async, [&capture, duration_ms, restore_shutter, cancel] {
            return capture.expose(ms{duration_ms}, &cancel->flag, restore_shutter);
        });
        bool signalled = false;
        while (true) {
            std::future_status status;
            {
                py::gil_scoped_release release;
                status = task.wait_for(ms{50});
            }
            if (status == std::future_status::ready) {
                break;
            }
            if (!signalled && PyErr_CheckSignals() != 0) {
                signalled = true;
                cancel->flag = true;
            }
        }
        py::gil_scoped_release release;
        auto result = task.get();
        if (signalled) {
            py::gil_scoped_acquire acquire;
            throw py::error_already_set();
        }
        return result;
    }

} // namespace


PYBIND11_MODULE(fujifilm, m)
{
    m.doc() = "Python bindings for the Fujifilm X Series Camera Control C++ library";

    static py::handle error_type = PyErr_NewExceptionWithDoc(
        "fujifilm.Error",
        "Camera or SDK error ; `api_code` and `error_code` hold the SDK codes (0 if none).",
        PyExc_RuntimeError,
        nullptr
    );
    m.attr("Error") = error_type;
    py::register_exception_translator([](std::exception_ptr p) {
        try {
            if (p) {
                std::rethrow_exception(p);
            }
        } catch (const fujifilm::Error& e) {
            py::object error = py::reinterpret_borrow<py::object>(error_type)(e.what());
            error.attr("api_code") = e.api_code();
            error.attr("error_code") = e.error_code();
            PyErr_SetObject(error_type.ptr(), error.ptr());
        }
    });

    py::class_<Cancel, std::shared_ptr<Cancel>>(m, "Cancel", "Flag that ends a bulb exposure early ; `set()` works from any thread.")
        .def(py::init<>())
        .def("set", [](Cancel& c) { c.flag = true; })
        .def("clear", [](Cancel& c) { c.flag = false; })
        .def("is_set", [](const Cancel& c) { return c.flag.load(); });

    py::class_<fujifilm::camera::ExposeResult>(m, "ExposeResult")
        .def(py::init<>())
        .def_property_readonly("elapsed_ms", [](const fujifilm::camera::ExposeResult& r) { return r.elapsed.count(); })
        .def_readonly("interrupted", &fujifilm::camera::ExposeResult::interrupted)
        .def_readonly("set_manual", &fujifilm::camera::ExposeResult::set_manual)
        .def_readonly("replaced_shutter", &fujifilm::camera::ExposeResult::replaced_shutter)
        .def_readonly("restored", &fujifilm::camera::ExposeResult::restored)
        .def_readonly("restore_error", &fujifilm::camera::ExposeResult::restore_error);

    py::enum_<fujifilm::Interface>(m, "Interface")
        .value("usb", fujifilm::Interface::usb)
        .value("wifi_local", fujifilm::Interface::wifi_local)
        .value("wifi_ip", fujifilm::Interface::wifi_ip);

    py::class_<fujifilm::Image::Info>(m, "ImageInfo")
        .def(py::init<>())
        .def_readwrite("filename", &fujifilm::Image::Info::filename)
        .def_readwrite("format", &fujifilm::Image::Info::format)
        .def_readwrite("data_size", &fujifilm::Image::Info::data_size)
        .def_readwrite("preview_size", &fujifilm::Image::Info::preview_size)
        .def_readwrite("width", &fujifilm::Image::Info::width)
        .def_readwrite("height", &fujifilm::Image::Info::height)
        .def_readwrite("bit", &fujifilm::Image::Info::bit);

    py::class_<fujifilm::Image>(m, "Image")
        .def(py::init<>())
        .def_readwrite("info", &fujifilm::Image::info)
        .def_property_readonly("data", [](const fujifilm::Image& img) {
            return py::bytes(reinterpret_cast<const char*>(img.data.data()), img.data.size());
        })
        .def("extension", &fujifilm::Image::extension);

    py::class_<fujifilm::camera::Preset>(m, "Preset")
        .def(py::init<>())
        .def_readwrite("long_exposure_noise_reduction", &fujifilm::camera::Preset::long_exposure_noise_reduction)
        .def_readwrite("in_body_image_stabilization", &fujifilm::camera::Preset::in_body_image_stabilization)
        .def_readwrite("auto_power_off", &fujifilm::camera::Preset::auto_power_off)
        .def_readwrite("recording_mode", &fujifilm::camera::Preset::recording_mode)
        .def_readwrite("image_quality", &fujifilm::camera::Preset::image_quality)
        .def_readwrite("raw_compression", &fujifilm::camera::Preset::raw_compression)
        .def_readwrite("focus_mode", &fujifilm::camera::Preset::focus_mode)
        .def_static("astrophotography", &fujifilm::camera::Preset::astrophotography)
        .def_static("alignment", &fujifilm::camera::Preset::alignment);

    py::class_<fujifilm::camera::Exposure::ShutterSpeed>(m, "ShutterSpeed")
        .def(py::init<>())
        .def_readwrite("value", &fujifilm::camera::Exposure::ShutterSpeed::value)
        .def_readwrite("bulb", &fujifilm::camera::Exposure::ShutterSpeed::bulb);

    py::class_<fujifilm::camera::Focus::Range>(m, "FocusRange")
        .def(py::init<>())
        .def_readwrite("infinity", &fujifilm::camera::Focus::Range::infinity)
        .def_readwrite("min_distance", &fujifilm::camera::Focus::Range::min_distance)
        .def_readwrite("oversearch_infinity", &fujifilm::camera::Focus::Range::oversearch_infinity)
        .def_readwrite("oversearch_min_distance", &fujifilm::camera::Focus::Range::oversearch_min_distance)
        .def_readwrite("dof_cap", &fujifilm::camera::Focus::Range::dof_cap)
        .def_readwrite("min_step", &fujifilm::camera::Focus::Range::min_step)
        .def("valid", &fujifilm::camera::Focus::Range::valid);

    py::class_<fujifilm::Camera::Info>(m, "CameraInfo")
        .def(py::init<>())
        .def_readwrite("vendor", &fujifilm::Camera::Info::vendor)
        .def_readwrite("manufacturer", &fujifilm::Camera::Info::manufacturer)
        .def_readwrite("product", &fujifilm::Camera::Info::product)
        .def_readwrite("firmware", &fujifilm::Camera::Info::firmware)
        .def_readwrite("serial", &fujifilm::Camera::Info::serial);

    py::class_<fujifilm::camera::Capture>(m, "Capture")
        .def("shoot", py::overload_cast<>(&fujifilm::camera::Capture::shoot),
            py::call_guard<py::gil_scoped_release>())
        .def("shoot", py::overload_cast<long>(&fujifilm::camera::Capture::shoot),
            py::arg("release_mode"), py::call_guard<py::gil_scoped_release>())
        .def("bulb_start", py::overload_cast<>(&fujifilm::camera::Capture::bulb_start),
            py::call_guard<py::gil_scoped_release>())
        .def("bulb_start", py::overload_cast<long>(&fujifilm::camera::Capture::bulb_start),
            py::arg("release_mode"), py::call_guard<py::gil_scoped_release>())
        .def("bulb_stop", py::overload_cast<>(&fujifilm::camera::Capture::bulb_stop),
            py::call_guard<py::gil_scoped_release>())
        .def("bulb_stop", py::overload_cast<long>(&fujifilm::camera::Capture::bulb_stop),
            py::arg("release_mode"), py::call_guard<py::gil_scoped_release>())
        .def("expose", &expose,
            py::arg("duration_ms"), py::arg("restore_shutter") = true, py::arg("cancel") = nullptr,
            "Bulb exposure : sets manual AE and bulb if needed, ends early on Ctrl-C or `cancel.set()`, and sets the old shutter speed back.")
        .def("set_recording_mode", &fujifilm::camera::Capture::set_recording_mode,
            py::arg("recording_mode"), py::call_guard<py::gil_scoped_release>())
        .def("recording_mode", &fujifilm::camera::Capture::recording_mode,
            py::call_guard<py::gil_scoped_release>())
        .def("set_image_quality", &fujifilm::camera::Capture::set_image_quality,
            py::arg("image_quality"), py::call_guard<py::gil_scoped_release>())
        .def("image_quality", &fujifilm::camera::Capture::image_quality,
            py::call_guard<py::gil_scoped_release>())
        .def("read_preview", &fujifilm::camera::Capture::read_preview,
            py::arg("discard") = true, py::call_guard<py::gil_scoped_release>())
        .def("read_image", &fujifilm::camera::Capture::read_image,
            py::call_guard<py::gil_scoped_release>())
        .def("wait_for_preview", [](fujifilm::camera::Capture& self, long timeout_ms, long poll_interval_ms, bool discard) {
            return self.wait_for_preview(
                ms{timeout_ms},
                ms{poll_interval_ms},
                discard
            );
        }, py::arg("timeout_ms"), py::arg("poll_interval_ms") = 100, py::arg("discard") = true,
            py::call_guard<py::gil_scoped_release>())
        .def("wait_for_image", [](fujifilm::camera::Capture& self, long timeout_ms, long poll_interval_ms) {
            return self.wait_for_image(
                ms{timeout_ms},
                ms{poll_interval_ms}
            );
        }, py::arg("timeout_ms"), py::arg("poll_interval_ms") = 100,
            py::call_guard<py::gil_scoped_release>())
        .def("discard", py::overload_cast<>(&fujifilm::camera::Capture::discard),
            py::call_guard<py::gil_scoped_release>())
        .def("discard", [](fujifilm::camera::Capture& self, long timeout_ms) {
            return self.discard(ms{timeout_ms});
        }, py::arg("timeout_ms"), py::call_guard<py::gil_scoped_release>(),
            "Waits up to `timeout_ms` for an image, then drops it ; returns False if the buffer stayed empty.");

    py::class_<fujifilm::camera::Exposure>(m, "Exposure")
        .def("set_ae_mode", &fujifilm::camera::Exposure::set_ae_mode,
            py::arg("ae_mode"), py::call_guard<py::gil_scoped_release>())
        .def("ae_mode", &fujifilm::camera::Exposure::ae_mode,
            py::call_guard<py::gil_scoped_release>())
        .def("set_aperture", &fujifilm::camera::Exposure::set_aperture,
            py::arg("f"), py::call_guard<py::gil_scoped_release>())
        .def("aperture", &fujifilm::camera::Exposure::aperture,
            py::call_guard<py::gil_scoped_release>())
        .def("set_iso", &fujifilm::camera::Exposure::set_iso,
            py::arg("iso"), py::call_guard<py::gil_scoped_release>())
        .def("iso", &fujifilm::camera::Exposure::iso,
            py::call_guard<py::gil_scoped_release>())
        .def("set_shutter_speed", &fujifilm::camera::Exposure::set_shutter_speed,
            py::arg("shutter_speed"), py::call_guard<py::gil_scoped_release>())
        .def("set_bulb_mode", &fujifilm::camera::Exposure::set_bulb_mode,
            py::call_guard<py::gil_scoped_release>())
        .def("shutter_speed", &fujifilm::camera::Exposure::shutter_speed,
            py::call_guard<py::gil_scoped_release>());

    py::class_<fujifilm::camera::Focus>(m, "Focus")
        .def("set_mode", &fujifilm::camera::Focus::set_mode,
            py::arg("mode"), py::call_guard<py::gil_scoped_release>())
        .def("mode", &fujifilm::camera::Focus::mode,
            py::call_guard<py::gil_scoped_release>())
        .def("range", &fujifilm::camera::Focus::range,
            py::call_guard<py::gil_scoped_release>())
        .def("position", &fujifilm::camera::Focus::position,
            py::call_guard<py::gil_scoped_release>())
        .def("move_to_position", &fujifilm::camera::Focus::move_to_position,
            py::arg("position"), py::call_guard<py::gil_scoped_release>())
        .def("move_to_infinity", &fujifilm::camera::Focus::move_to_infinity,
            py::call_guard<py::gil_scoped_release>());

    py::class_<fujifilm::Camera>(m, "Camera")
        .def("mode", &fujifilm::Camera::mode)
        .def("info", &fujifilm::Camera::info,
            py::call_guard<py::gil_scoped_release>())
        .def("set_priority", &fujifilm::Camera::set_priority,
            py::arg("priority_mode"), py::call_guard<py::gil_scoped_release>())
        .def("priority", &fujifilm::Camera::priority,
            py::call_guard<py::gil_scoped_release>())
        .def("preset", &fujifilm::Camera::preset,
            py::arg("preset"), py::call_guard<py::gil_scoped_release>())
        .def_property("busy_timeout_ms",
            [](const fujifilm::Camera& c) { return c.busy_timeout().count(); },
            [](fujifilm::Camera& c, long timeout_ms) { c.set_busy_timeout(ms{timeout_ms}); },
            "How long a call tries again while the camera is busy ; 0 disables the retry.")
        .def("capture", &fujifilm::Camera::capture, py::keep_alive<0, 1>())
        .def("exposure", &fujifilm::Camera::exposure, py::keep_alive<0, 1>())
        .def("focus", &fujifilm::Camera::focus, py::keep_alive<0, 1>());

    py::class_<fujifilm::SDK>(m, "SDK")
        .def(py::init<const std::string&>(),
            py::arg("library_path") = "XAPI.so",
            py::call_guard<py::gil_scoped_release>())
        .def("detect", py::overload_cast<fujifilm::Interface>(&fujifilm::SDK::detect, py::const_),
            py::arg("interface_type") = fujifilm::Interface::usb,
            py::call_guard<py::gil_scoped_release>())
        .def("detect", py::overload_cast<long>(&fujifilm::SDK::detect, py::const_),
            py::arg("interface_type"),
            py::call_guard<py::gil_scoped_release>())
        .def("open", py::overload_cast<int, fujifilm::Interface>(&fujifilm::SDK::open),
            py::arg("index") = 0, py::arg("interface_type") = fujifilm::Interface::usb,
            py::call_guard<py::gil_scoped_release>())
        .def("open", py::overload_cast<int, long>(&fujifilm::SDK::open),
            py::arg("index"), py::arg("interface_type"),
            py::call_guard<py::gil_scoped_release>())
        .def("on_lock_wait", [](fujifilm::SDK& self, py::function callback) {
            auto shared = std::shared_ptr<py::function>(new py::function(std::move(callback)), [](py::function* f) {
                py::gil_scoped_acquire acquire;
                delete f;
            });
            self.on_lock_wait([shared] {
                py::gil_scoped_acquire acquire;
                (*shared)();
            });
        }, py::arg("callback"), "Sets a function that runs once if `detect()` or `open()` must wait for another program to release the camera.")
        .def_static("lock_path", &fujifilm::SDK::lock_path);

    auto units = m.def_submodule("units", "Conversions between SDK values and text ; bad text raises ValueError.");
    units.def("aperture_text", &fujifilm::units::aperture_text, py::arg("value"));
    units.def("aperture_from_text", [](const std::string& t) { return fujifilm::units::aperture_from_text(t); }, py::arg("text"));
    units.def("iso_text", &fujifilm::units::iso_text, py::arg("value"));
    units.def("shutter_text", &fujifilm::units::shutter_text, py::arg("value"));
    units.def("shutter_from_text", [](const std::string& t) { return fujifilm::units::shutter_from_text(t); }, py::arg("text"));
    units.def("shutter_seconds", &fujifilm::units::shutter_seconds, py::arg("value"));
    units.def("image_timeout_ms", [](double seconds, long base_ms) {
        return fujifilm::units::image_timeout(seconds, ms{base_ms}).count();
    }, py::arg("exposure_seconds"), py::arg("base_ms") = 15000);

    m.attr("ERR_AF_TIMEOUT") = static_cast<long>(XSDK_ERRCODE_AF_TIMEOUT);
    m.attr("ERR_API_MISMATCH") = static_cast<long>(XSDK_ERRCODE_API_MISMATCH);
    m.attr("ERR_API_NOTFOUND") = static_cast<long>(XSDK_ERRCODE_API_NOTFOUND);
    m.attr("ERR_BUSY") = static_cast<long>(XSDK_ERRCODE_BUSY);
    m.attr("ERR_CARDFULL") = static_cast<long>(XSDK_ERRCODE_CARDFULL);
    m.attr("ERR_COMBINATION") = static_cast<long>(XSDK_ERRCODE_COMBINATION);
    m.attr("ERR_COMMUNICATION") = static_cast<long>(XSDK_ERRCODE_COMMUNICATION);
    m.attr("ERR_FORCEMODE_BUSY") = static_cast<long>(XSDK_ERRCODE_FORCEMODE_BUSY);
    m.attr("ERR_FRAME_FULL") = static_cast<long>(XSDK_ERRCODE_FRAME_FULL);
    m.attr("ERR_HARDWARE") = static_cast<long>(XSDK_ERRCODE_HARDWARE);
    m.attr("ERR_INTERNAL") = static_cast<long>(XSDK_ERRCODE_INTERNAL);
    m.attr("ERR_INVALID_CAMERA") = static_cast<long>(XSDK_ERRCODE_INVALID_CAMERA);
    m.attr("ERR_INVALID_USBMODE") = static_cast<long>(XSDK_ERRCODE_INVALID_USBMODE);
    m.attr("ERR_LOADLIB") = static_cast<long>(XSDK_ERRCODE_LOADLIB);
    m.attr("ERR_MEMFULL") = static_cast<long>(XSDK_ERRCODE_MEMFULL);
    m.attr("ERR_NODRIVER") = static_cast<long>(XSDK_ERRCODE_NODRIVER);
    m.attr("ERR_NO_MODEL_MODULE") = static_cast<long>(XSDK_ERRCODE_NO_MODEL_MODULE);
    m.attr("ERR_PARAM") = static_cast<long>(XSDK_ERRCODE_PARAM);
    m.attr("ERR_RUNNING_OTHER_FUNCTION") = static_cast<long>(XSDK_ERRCODE_RUNNING_OTHER_FUNCTION);
    m.attr("ERR_SEQUENCE") = static_cast<long>(XSDK_ERRCODE_SEQUENCE);
    m.attr("ERR_SHOOT_ERROR") = static_cast<long>(XSDK_ERRCODE_SHOOT_ERROR);
    m.attr("ERR_STANDBY") = static_cast<long>(XSDK_ERRCODE_STANDBY);
    m.attr("ERR_TIMEOUT") = static_cast<long>(XSDK_ERRCODE_TIMEOUT);
    m.attr("ERR_UNKNOWN") = static_cast<long>(XSDK_ERRCODE_UNKNOWN);
    m.attr("ERR_UNSUPPORTED") = static_cast<long>(XSDK_ERRCODE_UNSUPPORTED);
    m.attr("ERR_WRITEERROR") = static_cast<long>(XSDK_ERRCODE_WRITEERROR);

    m.attr("PRIORITY_CAMERA") = static_cast<long>(XSDK_PRIORITY_CAMERA);
    m.attr("PRIORITY_PC")     = static_cast<long>(XSDK_PRIORITY_PC);

    m.attr("AE_MANUAL")   = static_cast<long>(XSDK_AE_OFF);
    m.attr("AE_APERTURE") = static_cast<long>(XSDK_AE_APERTURE_PRIORITY);
    m.attr("AE_SHUTTER")  = static_cast<long>(XSDK_AE_SHUTTER_PRIORITY);
    m.attr("AE_PROGRAM")  = static_cast<long>(XSDK_AE_PROGRAM);

    m.attr("MEDIAREC_RAWJPEG") = static_cast<long>(XSDK_MEDIAREC_RAWJPEG);
    m.attr("MEDIAREC_RAW")     = static_cast<long>(XSDK_MEDIAREC_RAW);
    m.attr("MEDIAREC_JPEG")    = static_cast<long>(XSDK_MEDIAREC_JPEG);
    m.attr("MEDIAREC_OFF")     = static_cast<long>(XSDK_MEDIAREC_OFF);

    m.attr("FOCUS_MANUAL") = static_cast<long>(XT5_FOCUSMODE_MANUAL);
    m.attr("FOCUS_AFS")    = static_cast<long>(XT5_FOCUSMODE_AFS);
    m.attr("FOCUS_AFC")    = static_cast<long>(XT5_FOCUSMODE_AFC);

    m.attr("IMAGEQUALITY_RAW")           = static_cast<long>(XT5_IMAGEQUALITY_RAW);
    m.attr("IMAGEQUALITY_FINE")          = static_cast<long>(XT5_IMAGEQUALITY_FINE);
    m.attr("IMAGEQUALITY_NORMAL")        = static_cast<long>(XT5_IMAGEQUALITY_NORMAL);
    m.attr("IMAGEQUALITY_RAW_FINE")      = static_cast<long>(XT5_IMAGEQUALITY_RAW_FINE);
    m.attr("IMAGEQUALITY_RAW_NORMAL")    = static_cast<long>(XT5_IMAGEQUALITY_RAW_NORMAL);
    m.attr("IMAGEQUALITY_SUPERFINE")     = static_cast<long>(XT5_IMAGEQUALITY_SUPERFINE);
    m.attr("IMAGEQUALITY_RAW_SUPERFINE") = static_cast<long>(XT5_IMAGEQUALITY_RAW_SUPERFINE);
}
