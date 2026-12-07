#include <svgplot/bar_chart/ranked.hpp>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using nlohmann::json;

svgplot::Theme parse_theme(const std::string& theme) {
    if (theme == "auto") return svgplot::Theme::Auto;
    if (theme == "light") return svgplot::Theme::Light;
    if (theme == "dark") return svgplot::Theme::Dark;
    throw std::invalid_argument("theme must be auto, light, or dark");
}

svgplot::Chart render_spec(const json& spec) {
    svgplot::RankedBarOptions options{
        spec.value("title", std::string{}),
        spec.value("subtitle", std::string{}),
        spec.value("unit", std::string{}),
        spec.value("extra_heading", std::string{}),
        parse_theme(spec.value("theme", std::string{"auto"})),
    };
    const auto& input_rows = spec.at("rows");
    if (!input_rows.is_array()) throw std::invalid_argument("rows must be an array");

    std::vector<svgplot::RankedBarRow> rows;
    rows.reserve(input_rows.size());
    for (const auto& row : input_rows) {
        const auto& value = row.at("value");
        if (!value.is_number()) {
            throw std::invalid_argument("row " + std::to_string(rows.size() + 1) + " value must be a number");
        }
        rows.push_back({
            row.at("label").get<std::string>(),
            row.value("sublabel", std::string{}),
            value.get<double>(),
            row.value("highlight", false),
            row.value("extra", std::string{}),
        });
    }
    return svgplot::ranked_bar_chart(std::move(rows), options);
}

void usage(std::ostream& output) {
    output << "Usage: svgplot INPUT.json OUTPUT.svg\n"
           << "Render a ranked horizontal bar chart from a JSON specification.\n";
}

std::string display_path(const std::filesystem::path& path) {
    const auto utf8 = path.u8string();
    return {utf8.begin(), utf8.end()};
}

} // namespace

#if defined(_WIN32)
int wmain(int argc, wchar_t** argv) {
#else
int main(int argc, char** argv) {
#endif
    if (argc == 2 && (std::filesystem::path(argv[1]) == "--help" || std::filesystem::path(argv[1]) == "-h")) {
        usage(std::cout);
        return 0;
    }
    if (argc != 3 || argv[1][0] == '-' || argv[2][0] == '-') {
        usage(std::cerr);
        return 2;
    }

    try {
        const std::filesystem::path input_path(argv[1]);
        const std::filesystem::path output_path(argv[2]);
        std::ifstream input(input_path, std::ios::binary);
        if (!input) throw std::runtime_error("could not open JSON input: " + display_path(input_path));
        const auto spec = json::parse(input);
        input.close();
        const auto svg = render_spec(spec).str();

        std::ofstream output(output_path, std::ios::binary);
        if (!output) throw std::runtime_error("could not open SVG output: " + display_path(output_path));
        output << svg;
        output.close();
        if (!output) throw std::runtime_error("could not write SVG output: " + display_path(output_path));
    } catch (const std::exception& error) {
        std::cerr << "svgplot: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
