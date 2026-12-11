#pragma once

#include <cstdint>

namespace render {
enum class StockEffect : uint32_t { lens_waterdrops = 0, dry_screen_splats = 1 };
}

namespace render::d3d12 {
bool arm_stock_lens();
}

namespace render::postfx {
bool suppress_stock_lens(StockEffect target);
}
