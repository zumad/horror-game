// Scene 6 of the script, "The meetinghouse". All the words of the scene live here.
#include "story.h"

namespace {
const Voice VO = Voice::Narration, WALT = Voice::Walt, HELEN = Voice::Helen;

SceneScript build() {
    SceneScript s;
    s.place = "The meetinghouse";
    s.time = "Harken, 4.20am";
    s.book = "Pask, H.   The meetinghouse";
    s.arrival = {{VO, "By the time I got to the top of the hill the lake had gone out again. It had left its door open."}};
    s.examines = {
        // Outside
        {"stone", "Read the stone",
         {{WALT, "Harken, seventeen forty-one. He that hath ears to hear."}, {VO, "I always took it for somebody's name."}}, "", ""},
        {"graves", "Look at the ground", {{VO, "They'd moved the dead up to the ridge, and been in a hurry about it."}}, "", ""},
        {"steeple", "Look up at the bell", {{WALT, "So this is where they left it."}}, "", ""},
        {"downhill", "Look back", {{VO, "I could see the whole of Harken from there. There wasn't much of it to see."}}, "", ""},
        {"cellar", "Look at the hole", {{VO, "A doorstep, and a hole in the ground behind it."}}, "", ""},
        {"set", "Look at the telephone", {{VO, "It had stopped pretending to have a wire."}}, "", ""},
        {"lamp", "Look up the road", {{VO, "There was a light in the window of the Hale place. There was a window."}}, "", ""},

        // Inside, Low Water
        {"sit", "Sit down", {{VO, "I sat down in back. Habit. Nobody passed a plate."}}, "", ""},
        {"taken", "Look at your seat", {{VO, "Somebody had my seat."}}, "", ""},
        {"figures", "Look at them", {{VO, "They had their heads on one side, the way people do when somebody's talking in the next room."}}, "", ""},
        {"turned", "Look at them", {{WALT, "Go on. Look at the front."}}, "", ""},
        {"bible", "Look at the book", {{VO, "The big Bible had gone back to being mud and trees."}}, "", ""},
        {"keepers", "Read the board", {{WALT, "Keepers of the well. Nine of them."}, {VO, "The last one was E. Hale, 1915. Nobody had painted a year after it."}},
         "Keepers of the well, nine names. The last: E. Hale, 1915.", "", true},
        {"hymns", "Read the numbers", {{VO, "They weren't hymns. They were dates, with a tally chalked up beside each one."}, {WALT, "Who takes attendance at a funeral?"}},
         "On the hymn board: dates, and heads. 4 in March 1919. 43 on October 7, 1928.", "", true},
        {"marble", "Read the marble", {}, "", "", true},
        {"pool", "Look into the pool", {{VO, "They'd done their baptizing in there. Seven feet deep, with steps down, and dry."}}, "", ""},
        {"ring", "Look at the ring", {{WALT, "For tying something down."}, {WALT, "Or stopping it going up.", 0.8f}}, "", ""},
        {"coil", "Take the rope", {{WALT, "Sound rope, with a hook at each end. About eight feet."}}, "Eight feet of sound rope, a hook at each end.", ""},
        {"rope", "Take hold of the rope", {{VO, "It was dry, and it was worn at the height of a hand."}}, "", ""},
        {"slack", "Look at the rope", {{VO, "There was nothing on the other end of it."}}, "", ""},
        {"chest", "Look at the chest", {{VO, "A wooden chest, with an iron bar run across the lid and through two staples. Somebody wanted it to stay down there."}},
         "A chest at the bottom of the pool, barred down.", ""},
        {"bar", "Slide the bar out", {{WALT, "All right. Let's have you."}}, "", ""},
        {"pulp", "Open the chest", {{WALT, "Pulp. Whatever it had to say, it's said it."}}, "The papers in it are pulp. Down here, anyway.", ""},
        {"hook-chest", "Hook the rope to the chest", {{VO, "There was an iron handle on the back of it. The hook went through it as if they'd met before."}}, "", ""},
        {"hook-ring", "Hook the rope to the ring", {{WALT, "There."}}, "", ""},

        // Inside, High Water
        {"pews", "Look at the pews", {{VO, "Clean pews, and a hymnal for everybody. The cushions had dents in them."}}, "", ""},
        {"word", "Read the page", {{WALT, "Save me, O God; for the waters are come in unto my soul."}, {VO, "Somebody had read that out, with a straight face."}}, "", ""},
        {"silt", "Look into the pool", {{VO, "It was full to the brim with black silt. I put my arm in to the shoulder and couldn't tell you what was down there."}}, "", ""},
        {"loose", "Look up at it", {{VO, "It had gone up past me like a cork. It was knocking on the rafters, as if they might let it out."}}, "", ""},
        {"book", "Open the chest", {{VO, "It was dry inside. A ledger, in two hands, and a key."}},
         "It only calls people who miss somebody. So they told it the town, and left nobody who would.", "keeper"},
    };

    s.asides = {
        {"up-already", {{WALT, "It's up. It heard you."}}},
        {"down-already", {{WALT, "It's down as far as it goes."}}},
        {"rising", {{VO, "One to bring it up."}}},
        {"falling", {{VO, "Two to send it down."}}},
        {"off-it-goes", {{WALT, "Well. There it goes."}}},
        {"up-it-comes", {{VO, "It came up slowly, as far as the rope let it, and waited there."}}},
        {"deaf",
         {{WALT, "They didn't build the dam to make a lake. They built it to make something deaf.", 0.8f},
          {WALT, "And this week they pulled the plug.", 1.8f}}},
        // What to do next, for somebody who has been standing about.
        {"no-chest", {{WALT, "There's a hole in the floor up front. Nobody digs a hole like that to keep nothing in it."}}},
        {"no-bar", {{WALT, "That bar isn't locked. It's only there to stop the thing coming up."}}},
        {"no-water", {{VO, "Pulp, down here. But I'd just been in a school where the ink was dry. One to bring it up, the boy's card said."}}},
        {"no-coil", {{VO, "If it was going to float I'd want it on a rope. Somebody had left one on the pews."}}},
        {"no-ring", {{WALT, "One end on the chest, and one on something that won't move."}}},
        {"no-down", {{VO, "It was no good to me on the rafters. Two to send it down."}}},
        {"no-up", {{WALT, "That'll hold. One to bring it up."}}},
        {"no-down-bar", {{VO, "Whatever was in there was still barred to the bottom. Two to send it down."}}},
        {"no-book", {{WALT, "It's come up as far as my hands. I might as well open it."}}},
        {"no-answer", {{VO, "The telephone in the porch was still ringing. With what, I couldn't tell you."}}},
        {"no-lamp", {{VO, "There'd been a lamp up here when the water was in. One to bring it up."}}},
        {"no-hale", {{VO, "The key was for the Hale place. That was the light at the top of the road."}}},
    };

    s.finding.id = "what-she-knows";
    s.finding.text = {"My client knows everything up to Tuesday night, because she only knows what she's been told."};
    s.finding.needs = {"book"};
    s.finding.carried = true;

    s.call.opening = {{HELEN, "I'm dead, you know. Somebody told me."},
                      {HELEN, "You worked out something else about me, though, didn't you? I'd so like to hear it.", 1.2f}};
    s.call.choices = {
        {"Report",
         {{WALT, "You only know what you've been told."},
          {HELEN, "Is that right? Is that all I am?", 1.0f},
          {HELEN, "You had a mother, Walter. Go and see.", 4.5f},
          {HELEN, "And when you find your box, go by the lid, not by the door.", 0.8f}},
         true, "Helen: when I find my box, go by the lid, not by the door."},
        {"Hold back", {{WALT, "Nothing worth the nickel."}, {WALT, "All right. All right, kid.", 10.0f, "wire"}}, false},
    };

    s.notYet = {{WALT, "Not yet. There's something in that building."}};
    s.leaving = {{VO, "I'd known the way for the last hundred yards. I put that down to there only being the one road."}};
    return s;
}
}  // namespace

const SceneScript& meetingScript() {
    static const SceneScript script = build();
    return script;
}
