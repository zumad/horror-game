// Where somebody who walks into every corner of a place is stopped, and whether he can see by what.
#pragma once
#include <string>

// Walks every place, leaves a map of each in `folder` (nothing when it is empty), and returns how many
// steps were refused with nothing there to refuse them.
int edges(const std::string& folder, const std::string& only);
