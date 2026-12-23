// Prints every line that can be spoken: scene, recording, who, words. Tabs between them.
#include <cstdio>
#include <iterator>

#include "story.h"

int main() {
    const char* who[] = {"vo", "walt", "helen", "dot", "earl", "harry", "howard"};
    const SceneScript* scenes[] = {&officeScript(), &dinerScript(), &gatehouseScript(), &wellhouseScript(), &postScript(), &schoolScript()};
    for (size_t k = 0; k < std::size(scenes); ++k)
        for (const Line& l : spokenLines(*scenes[k]))
            std::printf("%zu\t%s\t%s\t%s\n", k + 1, voiceName(l).c_str(), who[static_cast<size_t>(l.who)], l.text.c_str());
}
