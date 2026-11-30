#pragma once

#include "../date.hpp"
#include "../line_chart/types.hpp"
#include "../types.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace svgplot {

struct CartesianSeries {
    std::string label;
    std::vector<Observation> observations;
    SeriesStyle style{};
    bool mapping = false;
    std::vector<LineBand> bands{};
};

namespace detail {

template <typename Mapping>
concept ObservationMapping = requires(const Mapping& mapping) {
    typename Mapping::key_type;
    typename Mapping::mapped_type;
    mapping.size();
    Observation(mapping.begin()->first, mapping.begin()->second);
};

template <ObservationMapping Mapping>
inline CartesianSeries mapped_series(std::string label, const Mapping& data, SeriesStyle style) {
    CartesianSeries series{std::move(label), {}, std::move(style), true};
    series.observations.reserve(data.size());
    for (const auto& [key, value] : data) {
        series.observations.emplace_back(key, value);
    }
    return series;
}

template <typename Element>
concept ObservationPair = requires { std::tuple_size<Element>::value; } &&
    (std::tuple_size<Element>::value == 2);

using std::get;

template <typename Range>
concept ObservationPairs = !ObservationMapping<Range> &&
    requires { typename Range::value_type; } &&
    ObservationPair<typename Range::value_type> &&
    requires(const Range& data) {
        data.size();
        Observation(get<0>(*data.begin()), get<1>(*data.begin()));
    };

template <ObservationPairs Range>
inline CartesianSeries paired_series(std::string label, const Range& data, SeriesStyle style) {
    CartesianSeries series{std::move(label), {}, std::move(style)};
    series.observations.reserve(data.size());
    for (const auto& [key, value] : data) series.observations.emplace_back(key, value);
    return series;
}

inline CartesianSeries point_series(std::string label, const std::vector<Point>& points, SeriesStyle style) {
    CartesianSeries series{std::move(label), {}, std::move(style)};
    series.observations.reserve(points.size());
    for (const auto& point : points) {
        series.observations.emplace_back(point.x, point.y);
    }
    return series;
}

inline std::string observed_number(double number) {
    char buffer[64];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), number);
    return std::string(buffer, result.ptr);
}

inline std::string category_key(const ObservationKey& key) {
    if (const auto* label = std::get_if<std::string>(&key)) return *label;
    if (const auto* number = std::get_if<double>(&key)) {
        if (!std::isfinite(*number)) throw std::invalid_argument("Chart keys must be finite");
        return observed_number(*number == 0 ? 0 : *number);
    }
    throw std::invalid_argument("Calendar observations require a date bottom axis");
}

inline double numeric_key(const ObservationKey& key, bool mapping) {
    if (const auto* number = std::get_if<double>(&key); number && std::isfinite(*number)) return *number;
    if (const auto* label = std::get_if<std::string>(&key); label && mapping) {
        double number;
        const auto end = label->data() + label->size();
        const auto result = std::from_chars(label->data(), end, number);
        if (result.ec == std::errc{} && result.ptr == end && std::isfinite(number)) return number;
    }
    throw std::invalid_argument("Numeric axes require finite numeric keys");
}

inline Date calendar_key(const ObservationKey& key) {
    if (const auto* day = std::get_if<Date>(&key)) {
        if (*day < date(0, 1, 1) || *day > date(9999, 12, 31)) {
            throw std::invalid_argument("Calendar dates must use four-digit years");
        }
        return *day;
    }
    if (const auto* label = std::get_if<std::string>(&key)) return parse_date(*label);
    throw std::invalid_argument("Date axes require calendar dates");
}

inline double calendar_position(Date day) {
    return static_cast<double>(day.time_since_epoch().count());
}

inline Bounds checked_domain(Bounds bounds) {
    if (!(bounds.min < bounds.max) || !std::isfinite(bounds.min) || !std::isfinite(bounds.max)) {
        throw std::invalid_argument("Axis domain must contain two finite, increasing bounds");
    }
    return bounds;
}

inline std::optional<Bounds> bottom_domain(const BottomAxisOptions& options, BottomAxisType type) {
    if (!options.domain) return std::nullopt;
    if (type == BottomAxisType::Numeric) {
        if (const auto* bounds = std::get_if<Bounds>(&*options.domain)) return checked_domain(*bounds);
    }
    if (type == BottomAxisType::Date) {
        if (const auto* bounds = std::get_if<DateBounds>(&*options.domain)) {
            return checked_domain({calendar_position(calendar_key(bounds->min)),
                                   calendar_position(calendar_key(bounds->max))});
        }
    }
    throw std::invalid_argument("Bottom domain must match a numeric or date axis");
}

inline BottomAxisType bottom_type(const std::vector<CartesianSeries>& series,
                                  const BottomAxisOptions& bottom) {
    if (bottom.type != BottomAxisType::Auto) return bottom.type;
    if (!bottom.categories.empty()) return BottomAxisType::Category;
    if (bottom.domain) return std::holds_alternative<DateBounds>(*bottom.domain) ? BottomAxisType::Date : BottomAxisType::Numeric;
    bool strings = false;
    bool numeric_strings = true;
    for (const auto& series_item : series) {
        for (const auto& observation : series_item.observations) {
            if (std::holds_alternative<Date>(observation.key)) return BottomAxisType::Date;
            if (const auto* label = std::get_if<std::string>(&observation.key)) {
                strings = true;
                double parsed;
                const auto end = label->data() + label->size();
                const auto result = std::from_chars(label->data(), end, parsed);
                numeric_strings &= series_item.mapping && result.ec == std::errc{} &&
                    result.ptr == end && std::isfinite(parsed);
            }
        }
    }
    return strings && !numeric_strings ? BottomAxisType::Category : BottomAxisType::Numeric;
}

inline YAxis series_axis(const SeriesStyle& style) {
    if (!style.value_axis) return style.y_axis;
    if (style.y_axis.specified() &&
        (style.y_axis == YAxis::Right) != (*style.value_axis == ValueAxis::Secondary)) {
        throw std::invalid_argument("Conflicting series options y_axis and value_axis");
    }
    return *style.value_axis == ValueAxis::Secondary ? YAxis::Right : YAxis::Left;
}

struct ResolvedSeries {
    Series series;
    YAxis axis;
};

struct ResolvedObservations {
    BottomAxisType type;
    std::vector<std::string> categories{};
    std::vector<std::string> category_keys{};
    std::vector<ResolvedSeries> series{};
    std::optional<Bounds> exact_bottom;
    Bounds x_extent{std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()};
};

inline std::vector<std::string> category_order(const std::vector<CartesianSeries>& series,
                                               const BottomAxisOptions& bottom) {
    if (!bottom.categories.empty()) {
        const std::set<std::string> unique(bottom.categories.begin(), bottom.categories.end());
        if (unique.size() != bottom.categories.size()) throw std::invalid_argument("Bottom categories must be unique");
        return bottom.categories;
    }
    std::vector<std::string> categories;
    std::set<std::string> ordered;
    std::set<std::string> mapped;
    for (const auto& item : series) {
        for (const auto& observation : item.observations) {
            auto label = category_key(observation.key);
            if (item.mapping) {
                mapped.insert(std::move(label));
            } else if (ordered.insert(label).second) {
                categories.push_back(std::move(label));
            }
        }
    }
    for (const auto& label : mapped) {
        if (!ordered.contains(label)) categories.push_back(label);
    }
    return categories;
}

inline ResolvedObservations resolve_observations(const std::vector<CartesianSeries>& input,
                                                 const BottomAxisOptions& bottom, bool bars) {
    const auto type = bottom_type(input, bottom);
    if (!bottom.categories.empty() && type != BottomAxisType::Category) {
        throw std::invalid_argument("Explicit categories require a categorical bottom axis");
    }
    ResolvedObservations result{type};
    result.exact_bottom = bottom_domain(bottom, type);
    const bool date_format = bottom.format == TickFormat::Date || bottom.format == TickFormat::IsoDate;
    if (bottom.format != TickFormat::Auto &&
        (type == BottomAxisType::Category || date_format != (type == BottomAxisType::Date))) {
        throw std::invalid_argument("Bottom tick format must match the axis type");
    }
    const auto outside = [&](double x) {
        return result.exact_bottom && (x < result.exact_bottom->min || x > result.exact_bottom->max);
    };
    std::map<std::string, std::size_t> categories;
    std::map<Date, std::size_t> dates;
    if (type == BottomAxisType::Category) {
        result.categories = category_order(input, bottom);
        result.category_keys = result.categories;
        for (std::size_t i = 0; i < result.categories.size(); ++i) categories.emplace(result.categories[i], i);
    } else if (bars && (type == BottomAxisType::Date || type == BottomAxisType::Numeric)) {
        std::set<double> numeric;
        for (const auto& item : input) {
            for (const auto& observation : item.observations) {
                if (type == BottomAxisType::Date) {
                    const auto day = calendar_key(observation.key);
                    if (!outside(calendar_position(day))) dates.emplace(day, 0);
                } else {
                    const auto key = numeric_key(observation.key, item.mapping);
                    if (!outside(key)) numeric.insert(key);
                }
            }
        }
        if (!dates.empty()) {
            const auto first = std::chrono::year_month_day{dates.begin()->first};
            const auto last = std::chrono::year_month_day{dates.rbegin()->first};
            for (auto& [day, index] : dates) {
                index = result.categories.size();
                auto label = bottom.format == TickFormat::IsoDate ? format_date(day) : format_date_label(day);
                if (bottom.format != TickFormat::IsoDate && first.year() != last.year()) {
                    label += " " + std::to_string(static_cast<int>(std::chrono::year_month_day{day}.year()));
                }
                result.categories.push_back(std::move(label));
                result.category_keys.push_back(format_date(day));
            }
        }
        for (const auto key : numeric) {
            categories.emplace(observed_number(key == 0 ? 0 : key), result.categories.size());
            result.categories.push_back(observed_number(key == 0 ? 0 : key));
            result.category_keys.push_back(result.categories.back());
            if (bottom.format == TickFormat::Percent) result.categories.back() += "%";
        }
    }

    bool has_points = false;
    result.series.reserve(input.size());
    for (const auto& item : input) {
        ResolvedSeries output{{item.label, {}, item.style.color, item.bands}, series_axis(item.style)};
        output.series.points.reserve(item.observations.size());
        std::set<double> unique;
        for (const auto& observation : item.observations) {
            double x{};
            if (!std::isfinite(observation.value)) {
                throw std::invalid_argument("Chart observations require finite values");
            }
            if (type == BottomAxisType::Date) {
                const auto day = calendar_key(observation.key);
                const auto position = calendar_position(day);
                if (bars && outside(position)) continue;
                x = bars ? static_cast<double>(dates.at(day)) : position;
            } else if (type == BottomAxisType::Numeric && !bars) {
                x = numeric_key(observation.key, item.mapping);
            } else {
                std::string label;
                if (type == BottomAxisType::Numeric) {
                    const auto position = numeric_key(observation.key, item.mapping);
                    if (outside(position)) continue;
                    label = observed_number(position == 0 ? 0 : position);
                } else {
                    label = category_key(observation.key);
                }
                const auto found = categories.find(label);
                if (found == categories.end()) throw std::invalid_argument("Unknown bottom category: " + label);
                x = static_cast<double>(found->second);
            }
            if (!std::isfinite(x)) throw std::invalid_argument("Chart keys must be finite");
            if ((bars || item.mapping) && !unique.insert(x).second) {
                throw std::invalid_argument("Duplicate chart key in series: " + item.label);
            }
            result.x_extent.min = std::min(result.x_extent.min, x);
            result.x_extent.max = std::max(result.x_extent.max, x);
            output.series.points.push_back({x, observation.value});
            has_points = true;
        }
        if (item.mapping) {
            if (!item.bands.empty()) throw std::invalid_argument("Line bands require ordered observations");
            std::ranges::sort(output.series.points, {}, &Point::x);
        }
        result.series.push_back(std::move(output));
    }
    if (!has_points && (!bars || (result.categories.empty() && !result.exact_bottom))) throw std::invalid_argument("Chart requires at least one observation");
    return result;
}

} // namespace detail
} // namespace svgplot
