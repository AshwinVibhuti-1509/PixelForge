#ifndef PIXELFORGE_FILTERPIPELINE_HPP
#define PIXELFORGE_FILTERPIPELINE_HPP

#include "Filter.hpp"

#include <memory>
#include <vector>

class FilterPipeline {
public:
    void add(std::unique_ptr<Filter> filter);
    void apply(Image &image) const;
    void clear();
    std::size_t size() const;

private:
    std::vector<std::unique_ptr<Filter>> filters;
};

#endif
