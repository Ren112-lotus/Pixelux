#pragma once
#include <pixelux/data.hpp>
#include <pixelux/stats.hpp>
#include <deque>

namespace px {
// Accepts Profiler::history() or recent headless samples. CPU and GPU can
// overlap, so their times are compared to the budget separately.
Json performanceReport(const std::deque<FrameStats>& frames,double budgetMs=1000./60);
} // namespace px
