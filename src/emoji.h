#pragma once

#include <string>

namespace Gdiplus {
class Bitmap;
}

namespace emoji {

Gdiplus::Bitmap* colored_glyph(const std::wstring& s, int px);

bool engine_ok();

void shutdown();

}
