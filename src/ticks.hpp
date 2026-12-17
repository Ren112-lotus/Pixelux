#pragma once
#include <pixelux/application.hpp>

namespace px::detail {
void beginRun(Context&,const Config&);
bool finished(const Context&,const Config&);
void clearEdges(Input&);
// The desktop loop handles shortcuts and device polling before entering here.
bool updateTick(Game&,Context&,const Config&,bool firstInFrame);
} // namespace px::detail
