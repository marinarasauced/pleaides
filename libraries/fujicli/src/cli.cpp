
#include "cli.hpp"
#include "commands.hpp"

#include <fujifilm/xt5.hpp>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <utility>
#include <vector>


namespace fujicli {

    namespace {

        constexpr std::string_view HELP_OPTIONS = "  -h, --help  show this help message and exit\n";
        constexpr std::string_view DESCRIPTION = "Controls a Fujifilm camera over USB : prints and sets its attributes, and captures images.";
        constexpr std::string_view EXIT_CODES = "exit codes : 0 success, 1 a camera command failed, 2 usage error\n";

        using Rows = std::vector<std::pair<std::string, std::string>>;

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

        constexpr std::size_t INDENT = 2;
        constexpr std::size_t MAX_HELP_COLUMN = 24;

        struct Section {
            std::string title;
            Rows rows;
        };

        /**
         * @brief Colors a spec as argparse : `-x` and `--long` options, option values, and positionals (commands, arguments).
         *
         * @param bold Bold colors for help rows, plain colors for the usage line (as argparse).
         */
        std::string paint_spec(std::string_view spec, bool bold)
        {
            std::string out;
            bool after_option = false;
            std::size_t i = 0;
            while (i < spec.size()) {
                if (spec[i] == ' ' || spec[i] == ',') {
                    out += spec[i++];
                    continue;
                }
                const std::size_t end = std::min(spec.find_first_of(" ,", i), spec.size());
                std::string_view token = spec.substr(i, end - i);
                i = end;
                std::string_view open, close;
                if (token.starts_with('[') && token.ends_with(']') && token.size() > 2) {
                    open = token.substr(0, 1);
                    close = token.substr(token.size() - 1);
                    token = token.substr(1, token.size() - 2);
                }
                Style style = bold ? Style::action : Style::usage_action;
                if (token.starts_with("--")) {
                    style = bold ? Style::long_option : Style::usage_long_option;
                } else if (token.starts_with('-')) {
                    style = bold ? Style::short_option : Style::usage_short_option;
                } else if (after_option) {
                    style = bold ? Style::label : Style::usage_label;
                }
                after_option = token.starts_with('-') && close.empty() && (i >= spec.size() || spec[i] != ',');
                out += std::string(open) + paint(token, style, STDOUT_FILENO) + std::string(close);
            }
            return out;
        }

        void print_usage_line(std::ostream& os, std::string_view prog, std::string_view rest)
        {
            os << paint("usage: ", Style::heading, STDOUT_FILENO) << paint(prog, Style::program, STDOUT_FILENO);
            if (!rest.empty()) {
                os << ' ' << paint_spec(rest, false);
            }
            os << "\n\n";
        }

        /** @brief Parses option lines of the form `  FLAGS  description` into rows. */
        Rows option_rows(std::string_view text)
        {
            Rows rows;
            while (!text.empty()) {
                const std::size_t nl = std::min(text.find('\n'), text.size());
                std::string_view line = text.substr(0, nl);
                text.remove_prefix(std::min(nl + 1, text.size()));
                const std::size_t start = line.find_first_not_of(' ');
                if (start == std::string_view::npos) {
                    continue;
                }
                line.remove_prefix(start);
                const std::size_t gap = line.find("  ");
                const std::size_t desc = gap == std::string_view::npos ? line.size() : line.find_first_not_of(' ', gap);
                rows.emplace_back(std::string(line.substr(0, gap)), desc == std::string_view::npos ? std::string{} : std::string(line.substr(desc)));
            }
            return rows;
        }

        /** @brief Returns `a|b|N` as `a, b, or N`. */
        std::string values(std::string_view hint)
        {
            std::vector<std::string_view> parts;
            while (!hint.empty()) {
                const std::size_t bar = std::min(hint.find('|'), hint.size());
                parts.push_back(hint.substr(0, bar));
                hint.remove_prefix(std::min(bar + 1, hint.size()));
            }
            std::string out;
            for (std::size_t i = 0; i < parts.size(); ++i) {
                if (i > 0) {
                    out += parts.size() > 2 ? ", " : " ";
                }
                if (i > 0 && i + 1 == parts.size()) {
                    out += "or ";
                }
                out += parts[i];
            }
            return out;
        }

        std::string with_values(std::string_view summary, std::string_view hint)
        {
            return hint.empty() ? std::string(summary) : std::string(summary) + " : " + values(hint);
        }

        Rows entry_rows(std::span<const Entry> table)
        {
            Rows rows;
            for (const auto& e : table) {
                std::visit([&](const auto& item) {
                    using T = std::decay_t<decltype(item)>;
                    std::string left(item.name);
                    std::string right(item.summary);
                    if constexpr (std::is_same_v<T, Action>) {
                        if (!item.args.empty()) {
                            left += " " + std::string(item.args);
                        }
                    } else if constexpr (std::is_same_v<T, Attribute>) {
                        if (item.parse) {
                            right = with_values(item.summary, item.value_hint);
                        }
                    }
                    rows.emplace_back(std::move(left), std::move(right));
                }, e.item);
            }
            return rows;
        }

        std::size_t terminal_width() noexcept
        {
            if (const char* env = std::getenv("COLUMNS")) {
                const long n = std::strtol(env, nullptr, 10);
                if (n > 0) {
                    return static_cast<std::size_t>(n);
                }
            }
            winsize ws{};
            if (::ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
                return ws.ws_col;
            }
            return 80;
        }

        /** @brief Splits `text` into lines of at most `width` characters at spaces. */
        std::vector<std::string> wrap(std::string_view text, std::size_t width)
        {
            std::vector<std::string> lines;
            std::string line;
            while (!text.empty()) {
                const std::size_t sp = std::min(text.find(' '), text.size());
                const std::string_view word = text.substr(0, sp);
                text.remove_prefix(std::min(sp + 1, text.size()));
                if (!line.empty() && line.size() + 1 + word.size() > width) {
                    lines.push_back(std::move(line));
                    line.clear();
                }
                line += (line.empty() ? "" : " ") + std::string(word);
            }
            if (!line.empty() || lines.empty()) {
                lines.push_back(std::move(line));
            }
            return lines;
        }

        /**
         * @brief Prints `sections` with one help column for all rows, as argparse.
         *
         * The column is at most `MAX_HELP_COLUMN`; a longer row puts its help on the next line.
         */
        void print_sections(std::ostream& os, const std::vector<Section>& sections)
        {
            std::size_t longest = 0;
            for (const auto& section : sections) {
                for (const auto& row : section.rows) {
                    longest = std::max(longest, row.first.size());
                }
            }
            const std::size_t column = std::min(INDENT + longest + 2, MAX_HELP_COLUMN);
            for (const auto& section : sections) {
                os << paint(section.title + ":", Style::heading, STDOUT_FILENO) << '\n';
                const std::size_t width = std::max<std::size_t>(terminal_width(), column + 22) - 2 - column;
                for (const auto& [left, right] : section.rows) {
                    os << std::string(INDENT, ' ') << paint_spec(left, true);
                    const auto lines = wrap(right, width);
                    if (INDENT + left.size() + 2 <= column) {
                        os << std::string(column - INDENT - left.size(), ' ') << lines.front() << '\n';
                    } else {
                        os << '\n' << std::string(column, ' ') << lines.front() << '\n';
                    }
                    for (std::size_t i = 1; i < lines.size(); ++i) {
                        os << std::string(column, ' ') << lines[i] << '\n';
                    }
                }
                os << '\n';
            }
        }

        std::string setting_flag(const Setting& setting)
        {
            return setting.aliases.empty() ? "--" + std::string(setting.key) : std::string(setting.aliases.front());
        }

        void print_entry_usage(std::ostream& os, std::string_view path, const Entry& entry)
        {
            const std::string_view entry_name = entry.name();
            const auto spec = usage(entry);
            std::string rest = "[-h]" + spec.substr(entry_name.size());
            print_usage_line(os, std::string(PROGRAM) + " " + words(path), rest);
            os << entry.summary() << "\n\n";

            std::vector<Section> sections;
            bool settings_note = false;
            Section options{"options", option_rows(HELP_OPTIONS)};
            std::visit([&](const auto& item) {
                using T = std::decay_t<decltype(item)>;
                if constexpr (std::is_same_v<T, Action>) {
                    for (auto& row : option_rows(item.options)) {
                        options.rows.push_back(std::move(row));
                    }
                    sections.push_back(std::move(options));
                    if (item.accepts_settings) {
                        Rows rows;
                        for (const auto& setting : ordered_settings()) {
                            if (item.bulb && setting.key == "exposure.shutter_speed") {
                                continue;
                            }
                            rows.emplace_back(setting_flag(setting), with_values(setting.attribute->summary, setting.attribute->value_hint));
                        }
                        sections.push_back({"settings (applied in this order before capture)", std::move(rows)});
                        settings_note = true;
                    }
                } else {
                    if constexpr (std::is_same_v<T, Group>) {
                        if (!item.children.empty()) {
                            sections.push_back({"commands", entry_rows(item.children)});
                        }
                    }
                    sections.push_back(std::move(options));
                }
            }, entry.item);
            print_sections(os, sections);
            if (settings_note) {
                os << "each setting takes a value, e.g. --aperture F4 --iso 400\n"
                   << "N is a raw SDK value ; full names also work, e.g. --exposure.aperture F4\n\n";
            }
            os << EXIT_CODES;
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

    void retry_busy(const std::function<void()>& fn, ms timeout)
    {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (true) {
            try {
                fn();
                return;
            } catch (const fujifilm::Error& e) {
                const bool busy = e.error_code() == XSDK_ERRCODE_BUSY || e.error_code() == XSDK_ERRCODE_RUNNING_OTHER_FUNCTION;
                if (!busy || std::chrono::steady_clock::now() >= deadline) {
                    throw;
                }
            }
            std::this_thread::sleep_for(ms{200});
        }
    }

    void apply_setting(std::string_view label, const Value& value, fujifilm::Camera& camera)
    {
        retry_busy([&] { value.apply(camera); });
        say(Style::ok, "[ok]   " + std::string(label) + " : " + value.display);
    }


    void print_usage(std::ostream& os, std::span<const Entry> table)
    {
        print_usage_line(os, PROGRAM, "[-h] COMMAND [ARGS]");
        os << DESCRIPTION << "\n\n";
        print_sections(os, {{"commands", entry_rows(table)}, {"options", option_rows(HELP_OPTIONS)}});
        os << EXIT_CODES;
    }

    void dispatch(Args& args, std::string_view path, std::span<const Entry> table)
    {
        const auto name = args.next("command");
        const std::string label = path.empty() ? std::string(name) : std::string(path) + "." + std::string(name);
        const Entry* entry = find_entry(table, name);
        if (!entry) {
            throw UsageError("unknown command '" + words(label) + "' (see " + see(path) + ")");
        }

        if (const auto* group = std::get_if<Group>(&entry->item)) {
            if (!group->children.empty() && !args.empty() && !args.peek().starts_with('-')) {
                dispatch(args, label, group->children);
                return;
            }
            if (wants_help(args.rest)) {
                print_entry_usage(std::cout, label, *entry);
                return;
            }
            args.finish();
            auto camera = open_camera();
            print_group(label, *group, camera);
            return;
        }

        if (wants_help(args.rest)) {
            print_entry_usage(std::cout, label, *entry);
            return;
        }

        if (const auto* action = std::get_if<Action>(&entry->item)) {
            action->run(args);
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
            auto camera = open_camera();
            print_attribute(label, attr, camera);
            return;
        }
        if (!attr.parse) {
            throw UsageError(label + " : read-only");
        }
        const auto value = attr.parse(args.next("value"), label);
        args.finish();
        auto camera = open_camera();
        apply_setting(label, value, camera);
    }

    void lock_camera()
    {
        static int fd = -1;
        if (fd >= 0) {
            return;
        }
        fd = ::open(LOCK_PATH, O_RDWR | O_CREAT | O_CLOEXEC, 0666);
        if (fd < 0) {
            return;
        }
        if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
            say(Style::note, "       waiting for another fuji command to finish");
            ::flock(fd, LOCK_EX);
        }
    }

    fujifilm::Camera open_camera()
    {
        lock_camera();
        return fujifilm::SDK().open();
    }

} // namespace fujicli
