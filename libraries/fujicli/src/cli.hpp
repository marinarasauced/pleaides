#pragma once

#include "output.hpp"

#include <fujifilm/fujifilm.hpp>

#include <chrono>
#include <functional>
#include <ostream>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <variant>


namespace fujicli {

    using ms = std::chrono::milliseconds;


    /**
     * @brief Usage errors for the command line.
     */
    class UsageError : public std::runtime_error
    {
    public:

        using std::runtime_error::runtime_error;
    };


    /**
     * @brief Command-line arguments that have not been consumed yet.
     */
    struct Args {
        std::span<char*> rest;

        /** @brief Returns whether no arguments remain. */
        [[nodiscard]] bool empty() const noexcept { return rest.empty(); }

        /** @brief Returns the next argument without consuming it. */
        [[nodiscard]] std::string_view peek() const { return rest.front(); }

        /**
         * @brief Consumes and returns the next argument.
         * 
         * @param what Description of the expected argument for `UsageError`.
         */
        std::string_view next(std::string_view what);

        /** @brief Throws `UsageError` if unconsumed arguments remain. */
        void finish() const;
    };


    /**
     * @brief Command-line name for an SDK integer value.
     */
    struct Name {
        std::string_view name;
        long value;
    };


    /**
     * @brief Parsed and validated camera setting ready to apply to an open `Camera`.
     */
    struct Value {
        std::string display;
        std::function<void(fujifilm::Camera&)> apply;
    };


    /**
     * @brief Readable and/or settable camera attribute.
     */
    struct Attribute {
        std::string_view name;
        std::string_view summary;
        std::string_view value_hint{};
        std::span<const std::string_view> choices{};
        std::string (*get)(fujifilm::Camera&){nullptr};
        Value (*parse)(std::string_view text, std::string_view label){nullptr};
    };


    /**
     * @brief Executable CLI command.
     */
    struct Action {
        std::string_view name;
        std::string_view summary;
        std::string_view args{};
        std::string_view options{};
        bool accepts_settings{false};
        bool bulb{false};
        void (*run)(Args&){nullptr};
    };


    struct Entry;

    /**
     * @brief Command group containing child entries.
     */
    struct Group {
        std::string_view name;
        std::string_view summary;
        std::span<const Entry> children{};
        void (*print_all)(std::string_view prefix, fujifilm::Camera&){nullptr};
    };


    /**
     * @brief Node in a command dispatch table.
     */
    struct Entry {
        std::variant<Action, Attribute, Group> item;

        [[nodiscard]] std::string_view name() const noexcept;
        [[nodiscard]] std::string_view summary() const noexcept;
    };


    /**
     * @brief Settable attribute entry with optional short CLI aliases for capture commands.
     */
    struct Setting {
        std::string_view key;
        const Attribute* attribute;
        std::span<const std::string_view> aliases{};
    };


    /** @brief Returns `text` parsed as a decimal or `0x` hexadecimal integer. */
    long parse_long(std::string_view text, std::string_view label);

    /** @brief Returns `text` parsed as a finite floating-point number. */
    double parse_double(std::string_view text, std::string_view label);

    /** @brief Returns the canonical name of `value` in `names`, or `value` in decimal. */
    std::string name_of(long value, std::span<const Name> names);

    /** @brief Parses `text` as a name in `names` or an integer, throwing `UsageError` on failure. */
    long parse_named_or_long(
        std::string_view text,
        std::string_view label,
        std::span<const Name> names,
        std::string_view hint
    );

    /** @brief Finds an `Attribute` by `name` inside `table`. */
    const Attribute* find_attribute(std::span<const Entry> table, std::string_view name) noexcept;

    /** @brief Prints `label : value` of `attribute`, or `unavailable (...)` if the camera rejects the query. */
    void print_attribute(std::string_view label, const Attribute& attribute, fujifilm::Camera& camera);

    /** @brief Prints the attributes of `group` under `prefix`. */
    void print_group(std::string_view prefix, const Group& group, fujifilm::Camera& camera);

    /** @brief Runs `fn` and runs it again while the camera is busy (`XSDK_ERRCODE_BUSY`), for at most `timeout`. */
    void retry_busy(const std::function<void()>& fn, ms timeout = ms{5000});

    /** @brief Applies `value` to `camera` and prints `[ok]   label : display`. */
    void apply_setting(std::string_view label, const Value& value, fujifilm::Camera& camera);

    /** @brief Prints top-level CLI usage to `os`. */
    void print_usage(std::ostream& os, std::span<const Entry> table);

    /** @brief Dispatches `args` against `table`. */
    void dispatch(Args& args, std::string_view path, std::span<const Entry> table);

    /** @brief Lock file that lets one `fuji` process use the camera at a time. */
    inline constexpr const char* LOCK_PATH = "/tmp/fuji.lock";

    /** @brief Takes the camera lock for the life of the process ; waits if another `fuji` holds it. */
    void lock_camera();

    /** @brief Takes the camera lock and opens a session to the first USB camera. */
    fujifilm::Camera open_camera();

} // namespace fujicli
