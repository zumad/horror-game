// The four things with her in them: what he has carried, been sent, and picked up without knowing whose they are.
// Until he has worked out her name they will not hold still for him.
#pragma once
#include "ui.h"

namespace keepsakes {
// y: how far down the screen from where it is usually held. t: how much of it is there. clear: 1 once he knows her.
void tape(Ui& ui, float y, float t, float clear);
void letter(Ui& ui, float y, float t, float clear);
void drawing(Ui& ui, float y, float t, float clear);
void photo(Ui& ui, float x, float y, float high, float t, float clear);
}  // namespace keepsakes
