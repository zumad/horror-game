// Scene 2 of the script, "The gatehouse". All the words of the scene live here.
#include <algorithm>

#include "story.h"

namespace {
const Voice VO = Voice::Narration, WALT = Voice::Walt, HELEN = Voice::Helen;

SceneScript build() {
    SceneScript s;
    s.place = "The gatehouse";
    s.time = "Harken, 3.05am";
    s.book = "Pask, H.   The gatehouse";
    s.arrival = {
        {VO, "They drowned Harken in twenty-eight so Boston could have a glass of water."},
        {VO, "I'd been drinking it all my life. Never cared for the taste."},
    };
    s.examines = {
        {"sandal", "Look in the car", {{WALT, "Came with the car, I think. I keep meaning to throw it out."}}, "", ""},
        {"milk", "Read the note", {{WALT, "Nobody took it in."}}, "Milk on the step since Weds. Nobody home.", "milk"},
        {"frontdoor", "Open the door", {{WALT, "Open."}}, "", ""},
        {"coffee", "Feel the coffee pot", {{WALT, "Stone cold."}}, "", ""},
        {"newspaper", "Look at the newspaper", {{WALT, "Tuesday's. He got half the crossword."}}, "", ""},
        {"log", "Read the dam log",
         {{VO, "Her. There's always a her."}, {VO, "I figured I had it solved, and I figured I wouldn't enjoy telling the wife."}},
         "Last entry Tues. night: \"Going back down to sit with her.\"", "log"},
        {"drawer", "Open the second drawer", {{WALT, "Maps."}}, "", ""},
        {"money", "Look in the envelope", {{WALT, "Two hundred dollars. Well, she's honest."}}, "$200, second drawer, under the maps. Like she said.", ""},
        {"list", "Read the exercise book",
         {{VO, "Either Pask was cracked or everybody else was."}, {VO, "I put the list in my pocket."}, {VO, "I thought about that second cup of coffee.", 0.8f}}, "His list. Eleven people nobody misses.", "list"},
        {"wallphone", "Look at the telephone", {{WALT, "Cable's torn out of the wall. So he didn't call home on that."}}, "House phone: cable torn out.", ""},
        {"phone", "Look at the green telephone", {{WALT, "Survey line. It wouldn't reach anywhere but the town."}}, "Field phone: wire goes down to the old town, nowhere else.", ""},
        {"map", "Look at the map", {{WALT, "Looks like something. I couldn't think what."}}, "", "map"},
        {"chart", "Look at the chart", {}, "", "", true},
        {"depths", "Look at the map of the lake", {}, "", "", true},
        {"photo", "Look at the photograph", {{WALT, "Nobody's smiling. Nobody looks sad, either."}}, "", "lastday"},
        {"card", "Read the card", {{WALT, "Six hooks. Five keys."}}, "", "keys"},
        {"stairdoor", "Try the iron door", {{WALT, "Locked."}}, "", ""},
        {"wrongkey", "Try the key", {{WALT, "Doesn't turn."}}, "", ""},
        {"wrongfour", "Try the key", {{WALT, "Doesn't turn. That's the one it ought to be."}}, "", ""},
        {"ringing", "Try the key", {{WALT, "Not with the phone ringing."}}, "", ""},
    };
    s.call.opening = {
        {HELEN, "You came. I'm so glad."},
        {WALT, "Mrs. Pask. This line doesn't go anyplace but the town."},
    };
    s.call.closing = {
        {HELEN, "Take the foot stair. The well house is the first thing you come to, it's lowest."},
        {HELEN, "He said he'd left the door open."},
        {HELEN, "Mind the steps, Mr. Dunning. They're all weed."},
    };
    s.asides = {
        {"no-card", {{WALT, "There's an iron door in the back, and a rack of keys beside it. One of them has to be for the stair. There's a card."}}},
        {"no-luck", {{WALT, "The card says six keys. The crane key's gone, and somebody's moved the rest along."}}},
        {"no-list", {{VO, "I hadn't been through his desk. You always go through the desk."}}},
    };
    s.notYet = {{VO, "The road went on along the top of the dam. The job went down, and the way down was in the gatehouse."}};
    return s;
}
}  // namespace

const SceneScript& gatehouseScript() {
    static const SceneScript script = build();
    return script;
}

const std::vector<std::string>& keyCard() {
    static const std::vector<std::string> card = {"Office", "Stores", "Crane", "Foot stair", "Gate room", "Boat"};
    return card;
}

int stairHook() {
    std::vector<std::string> now = keyCard();
    now.erase(std::find(now.begin(), now.end(), "Crane"));
    return static_cast<int>(std::find(now.begin(), now.end(), "Foot stair") - now.begin()) + 1;
}
