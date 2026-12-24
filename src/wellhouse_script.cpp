// Scene 3 of the script, "The well house". All the words of the scene live here.
#include "story.h"

namespace {
const Voice VO = Voice::Narration, WALT = Voice::Walt, HELEN = Voice::Helen;

SceneScript build() {
    SceneScript s;
    s.place = "The well house";
    s.time = "Harken, 3.20am";
    s.book = "Pask, H.   The well house";
    s.arrival = {
        {VO, "Two hundred steps down, and then there weren't any more."},
        {VO, "Somewhere out here was a man named Howard Pask. His wife wanted him back. She'd said the well house was the first thing I'd come to."},
    };

    s.examines = {
        // Outside
        {"prints", "Look at the boot prints",
         {{WALT, "One man, going out. In no hurry."}, {WALT, "Size eleven. Nobody walked back."}},
         "One set of boot prints from the dam to the well house.", ""},
        {"figure", "Look closer",
         {{WALT, "Lake mud and pondweed, dried hard. Mussel shells, all down the front like buttons."},
          {VO, "It had shoulders. I didn't care for that."}},
         "", ""},
        {"door", "Look at the door",
         {{WALT, "Iron. Two inches thick, and hung to open outward."},
          {WALT, "You'd do that if you were worried about something pushing."}},
         "", ""},
        {"phone", "Look at the telephone",
         {{WALT, "Army field set. Pask strung these for the survey."}, {WALT, "Nothing on the line. Not even a hum."}},
         "", ""},
        {"transit", "Look at the instrument",
         {{WALT, "Surveyor's transit. Still level."}, {WALT, "A man who's running out on his wife packs up his tools."}},
         "", ""},
        {"truck", "Look at the truck",
         {{WALT, "They hauled a whole town up that hill in trucks like this one."},
          {VO, "This one didn't make it. The door was open, like somebody had just stepped out."}},
         "", ""},
        {"swing", "Look at the swing",
         {{WALT, "Twenty-nine years under water, and the ropes held."}}, "", ""},
        {"stove", "Look at the stove",
         {{WALT, "No house. No walls. Kettle's still on."}}, "", ""},
        {"stair", "Look back at the stair",
         {{VO, "I'd come down for a man. I wasn't going back up without one."}}, "", ""},

        // Inside
        {"canvas", "Kneel by the coat",
         {{VO, "I'd come for a man of fifty who'd run out on his wife. This wasn't him."},
          {VO, "I didn't lift it. I put my hand flat on the coat for a while, and then I took it away."},
          {WALT, "All right. All right, kid. Let's see how you got in."}},
         "A child. Pask put his own coat over her.", ""},
        {"lead", "Pick up the strip of lead",
         {{WALT, "Lead, off the door. One cut, and it's bright. Pask's cutters."},
          {WALT, "Nobody touched it before that."}},
         "The door was sealed with lead in 1928. Never opened until Pask cut it.", "lead"},
        {"well", "Look into the well",
         {{WALT, "You'd think there'd be a draft."},
          {VO, "I put the light straight down it. It didn't come back."}},
         "", ""},
        {"floor", "Look at the floor",
         {{WALT, "Silt, wall to wall, like a skin on milk. Nothing's broken it but Pask's boots."},
          {WALT, "Nothing around the well at all. And one smooth channel, coming from that far wall."}},
         "Silt unbroken around the well. One smooth channel from the far wall.", ""},
        {"overflow", "Look at the opening",
         {{WALT, "The overflow. Fourteen inches by ten."}, {WALT, "I couldn't get my shoulders in that."}},
         "Overflow in the far wall, 14 by 10 inches. No grown man would fit.", ""},
        {"sweater", "Look at the sweater",
         {{WALT, "Orlon. They didn't have Orlon in twenty-eight."},
          {WALT, "N. D-something. I need glasses."}},
         "Blue child's sweater, Orlon. A new one. Name tape: N. D", "sweater"},
        {"sandal", "Look at the sandal",
         {{WALT, "Left foot."}, {WALT, "..."}, {WALT, "One sandal."}},
         "One sandal, left foot.", ""},
        {"lantern", "Look at the lantern",
         {{WALT, "Burnt dry. He let it go out, and he went on sitting here in the dark."}},
         "Pask's lantern, burnt out.", ""},
        {"box", "Look at the steel box",
         {{WALT, "H. PASK. Padlocked."}, {WALT, "Now what does a man lock up out here?"}},
         "Pask's document box. Padlocked, no key.", ""},
    };

    s.finding.id = "how-she-got-in";
    s.finding.text = {"The child came in through ", ", some time ", " the town was flooded, and ", "."};
    s.finding.gaps = {
        {{"the door", "the well", "the overflow"}, 2,
         "No. The door was sealed till Tuesday, and there isn't a mark in the silt around the well."},
        {{"before", "after"}, 1, "No. Nobody was wearing Orlon before they flooded it."},
        {{"was carried", "went in by herself"}, 1, "Carried by who? I couldn't get my shoulders in that hole."},
    };
    s.finding.needs = {"lead", "floor", "overflow", "sweater"};
    s.finding.onSolved = {
        {WALT, "You crawled in. Nobody put you there."},
        {WALT, "You crawled into the dark all on your own. What did you want to go and do that for?"},
    };

    s.call.opening = {
        {HELEN, "Have you got something for me, Mr. Dunning?"},
        {WALT, "You didn't say anything about a kid."},
        {HELEN, "You didn't ask me. What do you make of her?"},
    };
    s.call.choices = {
        {"Report",
         {{WALT, "The door was never opened. She came in by the overflow, alone."},
          {HELEN, "Did she? Well. That's a good clear thing to know."},
          {HELEN, "Try the post office next. There's a cash drawer. Peg never could remember a number, so she used her route."}},
         true, "Helen: the post office. Peg's cash drawer. The number is her route."},
        {"Hold back",
         {{WALT, "I'm still looking."},
          {HELEN, "Of course you are. Howard said you used to be a very good policeman."},
          {HELEN, "The post office is on your left, going up."}},
         false, "Helen: the post office. On the left, going up."},
    };

    s.asides = {
        {"no-lead", {{WALT, "Not yet. Somebody cut that strip of lead off the door. I want a look at it."}}},
        {"no-floor", {{WALT, "Not yet. I never looked at the floor in there. Floors remember who's been in."}}},
        {"no-overflow", {{WALT, "Not yet. There's a hole in the far wall of that well house, down low."}}},
        {"no-answer", {{WALT, "There's a telephone ringing back there."}}},
        {"no-sweater", {{WALT, "Not yet. There was a sweater in there. A kid's."}}},
        {"no-wellhouse",
         {{VO, "Somewhere out here was a man named Howard Pask. His wife wanted him back. She'd said the well house was the first thing I'd come to."}}},
        {"no-street", {{VO, "I was looking for the post office."}}},
        {"going-on", {{VO, "I'd come down for a man. I wasn't going back up without one."}}},  // unless he has said so at the stair
    };

    s.stairFlooded = {{VO, "There was water over the bottom steps. There hadn't been. I never heard it come."}};
    s.notYet = {{WALT, "Not yet. I haven't seen what I came down here to see."}};
    s.leaving = {{VO, "Main Street went up into the fog. I went with it."}};
    return s;
}
}  // namespace

const SceneScript& wellhouseScript() {
    static const SceneScript script = build();
    return script;
}
