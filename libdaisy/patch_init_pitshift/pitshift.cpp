/*

    mplsartindustry/daisy
    Copyright (c) 2024-2026 held jointly by the individual authors.

    This file is part of mplsartindustry/daisy.

    mplsartindustry/daisy is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    mplsartindustry/daisy is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with mplsartindustry/daisy.  If not, see <http://www.gnu.org/licenses/>.

*/
#include "pitshift.h"

void PitShift::Init() {
  for (size_t i = 0; i < BUFFER_SIZE; i++) {
    buffer[i] = 0.0f;
  }
  writeIndex = 0;
  SetShift(1.0f);
}

void PitShift::SetShift(float shift) {
  if (shift == 1.0f) {
    rate = 0.0f;
    delay = 512.0f;
  }
  else {
    rate = 1.0f - shift;
  }
}
