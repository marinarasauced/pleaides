
#include "cli.hpp"
#include "commands.hpp"

#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <iostream>
#include <utility>
#include <vector>


namespace fujicli {

    namespace {

        constexpr std::string_view GLOBAL_OPTIONS = R"(options:
  -h, --help    show this help message and exit
  --index N     camera index (default : 0)
  --wifi        use the local Wi-Fi interface, not USB
  --lib PATH    path to XAPI.so (default : XAPI.so)
)";

        using Rows = std::vector<std::pair<std::string, std::string_view>>;

        std::string words(std::string_view path)
        {
            std::string out(path);
            std::replace(out.begin(), out.end(), '.', ' ');
            return out;
        }

        std::string see(std::string_view path)
        {
            return std::string(PROGRAM) + (path.empty() ? "" : " " + words(path)) + " -h";
        }

        std::string usage(const Entry& entry)
        {
            return std::visit([](const auto& item) -> std::string {
                using T = std::decay_t<decltype(item)>;
                std::string out(item.name);
                if constexpr (std::is_same_v<T, Action>) {
                    if (!item.options.empty() || item.accepts_settings) {
                        out += " [options]";
                    }
                    if (!item.args.empty()) {
                        out += " " + std::string(item.args);
                    }
                } else if constexpr (std::is_same_v<T, Attribute>) {
                    if (item.parse && !item.value_hint.empty()) {
                        out += " [" + std::string(item.value_hint) + "]";
                    }
                } else if constexpr (std::is_same_v<T, Group>) {
                    if (!item.children.empty()) {
                        out += " [COMMAND]";
                    }
                }
                return out;
            }, entry.item);
        }

        const Entry* find_entry(std::span<const Entry> table, std::string_view name) noexcept
        {
            for (const auto& e : table) {
                if (e.name() == name) {
                    return &e;
                }
            }
            return nullptr;
        }

        bool wants_help(std::span<char*> rest) noexcept
        {
            for (const char* arg : rest) {
                const std::string_view sv(arg);
                if (sv == "-h" || sv == "--help") {
                    return true;
                }
            }
            return false;
        }

        void print_rows(std::ostream& os, std::string_view title, const Rows& rows)
        {
            std::size_t width = 0;
            for (const auto& row : rows) {
                width = std::max(width, row.first.size());
            }
            os << title << ":\n";
            for (const auto& [left, right] : rows) {
                os << "  " << pad(left, width + 2) << right << '\n';
            }
        }

        void print_entries(std::ostream& os, std::span<const Entry> table)
        {
            Rows rows;
            for (const auto& e : table) {
                rows.emplace_back(usage(e), e.summary());
            }
            print_rows(os, "commands", rows);
        }

        std::string setting_flags(const Setting& setting)
        {
            std::string flags;
            for (const auto alias : setting.aliases) {
                flags += std::string(alias) + ", ";
            }
            flags += "--" + std::string(setting.key);
            if (!setting.attribute->value_hint.empty()) {
                flags += " " + std::string(setting.attribute->value_hint);
            }
            return flags;
        }

        void print_entry_usage(std::ostream& os, std::string_view path, const Entry& entry)
        {
            const std::string_view entry_name = entry.name();
            const auto parent = words(path.substr(0, path.size() - entry_name.size()));
            os << "usage: " << PROGRAM << " [global options] " << parent << usage(entry) << "\n\n"
               << entry.summary() << "\n\n";

            std::visit([&](const auto& item) {
                using T = std::decay_t<decltype(item)>;
                if constexpr (std::is_same_v<T, Action>) {
                    if (!item.options.empty()) {
                        os << "options:\n" << item.options << '\n';
                    }
                    if (item.accepts_settings) {
                        Rows rows;
                        for (const auto& setting : ordered_settings()) {
                            rows.emplace_back(setting_flags(setting), setting.attribute->summary);
                        }
                        print_rows(os, "settings (applied in this order before capture)", rows);
                        os << '\n';
                    }
                } else if constexpr (std::is_same_v<T, Group>) {
                    if (!item.children.empty()) {
                        print_entries(os, item.children);
                        os << '\n';
                    }
                }
            }, entry.item);

            os << "global " << GLOBAL_OPTIONS;
        }

    } // namespace


    std::string_view Entry::name() const noexcept
    {
        return std::visit([](const auto& x) { return x.name; }, item);
    }

    std::string_view Entry::summary() const noexcept
    {
        return std::visit([](const auto& x) { return x.summary; }, item);
    }


    std::string_view Args::next(std::string_view what)
    {
        if (rest.empty()) {
            throw UsageError("missing " + std::string(what));
        }
        const std::string_view v = rest.front();
        rest = rest.subspan(1);
        return v;
    }

    void Args::finish() const
    {
        if (!rest.empty()) {
            throw UsageError("unexpected argument '" + std::string(rest.front()) + "'");
        }
    }


    long parse_long(std::string_view text, std::string_view label)
    {
        int base = 10;
        std::string_view digits = text;
        if (digits.starts_with("0x") || digits.starts_with("0X")) {
            base = 16;
            digits.remove_prefix(2);
        }
        long value = 0;
        const auto [ptr, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), value, base);
        if (digits.empty() || ec != std::errc{} || ptr != digits.data() + digits.size()) {
            throw UsageError(std::string(label) + " : expected an integer, got '" + std::string(text) + "'");
        }
        return value;
    }

    double parse_double(std::string_view text, std::string_view label)
    {
        double value = 0.0;
        const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (text.empty() || ec != std::errc{} || ptr != text.data() + text.size() || !std::isfinite(value)) {
            throw UsageError(std::string(label) + " : expected a number, got '" + std::string(text) + "'");
        }
        return value;
    }

    std::string name_of(long value, std::span<const Name> names)
    {
        for (const auto& n : names) {
            if (n.value == value) {
                return std::string(n.name);
            }
        }
        return std::to_string(value);
    }

    long parse_named_or_long(
        std::string_view text,
        std::string_view label,
        std::span<const Name> names,
        std::string_view hint
    )
    {
        for (const auto& n : names) {
            if (n.name == text) {
                return n.value;
            }
        }
        if (!text.empty() && (std::isdigit(static_cast<unsigned char>(text.front())) || text.front() == '-')) {
            return parse_long(text, label);
        }
        throw UsageError(std::string(label) + " : expected " + std::string(hint) + ", got '" + std::string(text) + "'");
    }

    const Attribute* find_attribute(std::span<const Entry> table, std::string_view name) noexcept
    {
        for (const auto& e : table) {
            if (e.name() == name && std::holds_alternative<Attribute>(e.item)) {
                return &std::get<Attribute>(e.item);
            }
        }
        return nullptr;
    }


    void print_attribute(std::string_view label, const Attribute& attribute, fujifilm::Camera& camera)
    {
        std::string value;
        try {
            value = attribute.get(camera);
        } catch (const fujifilm::Error& e) {
            value = paint("unavailable (" + std::string(e.what()) + ")", Style::note, STDOUT_FILENO);
        }
        print(label, value);
    }

    void print_group(std::string_view prefix, const Group& group, fujifilm::Camera& camera)
    {
        if (group.print_all) {
            group.print_all(prefix, camera);
            return;
        }
        for (const auto& entry : group.children) {
            if (const auto* attr = std::get_if<Attribute>(&entry.item); attr && attr->get) {
                print_attribute(std::string(prefix) + "." + std::string(attr->name), *attr, camera);
            }
        }
    }

    void apply_setting(std::string_view label, const Value& value, fujifilm::Camera& camera)
    {
        value.apply(camera);
        say(Style::ok, "[ok]   " + std::string(label) + " : " + value.display);
    }


    void print_usage(std::ostream& os, std::span<const Entry> table)
    {
        os << "usage: " << PROGRAM << " [-h] [--index N] [--wifi] [--lib PATH] COMMAND [ARGS]\n\n";
        print_entries(os, table);
        os << '\n' << GLOBAL_OPTIONS
           << "\nrun '" << PROGRAM << " COMMAND -h' for the options and commands of a command\n";
    }

    void dispatch(const Options& options, Args& args, std::string_view path, std::span<const Entry> table)
    {
        const auto name = args.next("command");
        const std::string label = path.empty() ? std::string(name) : std::string(path) + "." + std::string(name);
        const Entry* entry = find_entry(table, name);
        if (!entry) {
            throw UsageError("unknown command '" + words(label) + "' (see " + see(path) + ")");
        }

        if (const auto* group = std::get_if<Group>(&entry->item)) {
            if (!group->children.empty() && !args.empty() && !args.peek().starts_with('-')) {
                dispatch(options, args, label, group->children);
                return;
            }
            if (wants_help(args.rest)) {
                print_entry_usage(std::cout, label, *entry);
                return;
            }
            args.finish();
            auto camera = open_camera(options);
            print_group(label, *group, camera);
            return;
        }

        if (wants_help(args.rest)) {
            print_entry_usage(std::cout, label, *entry);
            return;
        }

        if (const auto* action = std::get_if<Action>(&entry->item)) {
            action->run(options, args);
            return;
        }

        const auto& attr = std::get<Attribute>(entry->item);
        if (args.empty()) {
            if (!attr.get) {
                for (const auto choice : attr.choices) {
                    std::cout << choice << '\n';
                }
                return;
            }
            auto camera = open_camera(options);
            print_attribute(label, attr, camera);
            return;
        }
        if (!attr.parse) {
            throw UsageError(label + " : read-only");
        }
        const auto value = attr.parse(args.next("value"), label);
        args.finish();
        auto camera = open_camera(options);
        apply_setting(label, value, camera);
    }

    fujifilm::Camera open_camera(const Options& options)
    {
        return fujifilm::SDK(options.library_path).open(options.index, options.interface_type);
    }

} // namespace fujicli
