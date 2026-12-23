// Prints every line that can be spoken: scene, recording, who, words. Tabs between them.
#include <cstdio>

#include "story.h"

int main() {
    const char* who[] = {"vo", "walt", "helen", "dot", "earl", "harry", "howard", "boy", "girl", "edith", "girl", "walt", "lorraine", "child"};
    for (size_t k = 0; k < allScripts().size(); ++k)
        for (const Line& l : spokenLines(*allScripts()[k]))
            std::printf("%zu\t%s\t%s\t%s\n", k + 1, voiceName(l).c_str(), who[static_cast<size_t>(l.who)], l.text.c_str());
}
