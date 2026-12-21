#include "FilterPipeline.hpp"
#include <stdexcept>
#include <utility>

void FilterPipeline::add(std::unique_ptr<Filter> filter) {
    if (!filter)
        throw std::invalid_argument("Cannot add an empty filter.");
    filters.push_back(std::move(filter));
}
void FilterPipeline::apply(Image &image) const {
    for (const auto &filter : filters)
        filter->apply(image);
}
void FilterPipeline::clear() { filters.clear(); }
std::size_t FilterPipeline::size() const { return filters.size(); }
