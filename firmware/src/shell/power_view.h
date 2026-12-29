#pragma once

#include "power_art.h"
#include "shell.h"

namespace shell {
namespace power_view {

// Each row indexes immutable (x, width) runs. Replay directly into the
// existing canvas, including when the panel asks for another page.
template<class Canvas, size_t Faces, size_t Height>
void draw(Canvas& panel, PowerFace face, const uint16_t (&rows)[Faces][Height]) {
  static_assert(Faces == static_cast<size_t>(PowerFace::count), "Missing power artwork");
  const auto index = static_cast<size_t>(face);
  const auto& image = rows[index < Faces ? index : 0];
  int y = 320 - Height;
  for (auto offset : image) {
    const uint8_t* span = power_art::spans + offset;
    const int count = *span++;
    for (int i = 0; i < count; ++i, span += 2)
      panel.drawFastHLine(int(span[0]), y, int(span[1]), 0);
    ++y;
  }
}

}
}
