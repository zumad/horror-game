// Scene 7 of the script, "The Hale place". All the words of the scene live here. He says almost nothing in this house.
#include "story.h"

namespace {
const Voice VO = Voice::Narration, WALT = Voice::Walt, BOY = Voice::Boy, GIRL = Voice::Girl;

SceneScript build() {
    SceneScript s;
    s.place = "The Hale place";
    s.time = "Harken, 4.45am";
    s.book = "Pask, H.   The Hale place";
    s.arrival = {{VO, "It was warm in there."}};
    s.examines = {
        {"plates", "Look at the table", {{VO, "Supper for two."}}, "", ""},
        {"bread", "Look at the bread", {{VO, "It was still warm. I didn't touch it."}}, "", ""},
        {"fire", "Look at the fire", {{WALT, "Somebody's kept that in."}}, "", ""},
        {"window", "Look out", {{VO, "There were lamps lit all the way down the road. The lake was on top of every one of them."}}, "", ""},
        {"chair", "Look at the chair", {{VO, "She'd been darning. A very small sock."}}, "", ""},
        {"collar", "Look at the collar", {{WALT, "Tige."}, {WALT, "Hello, Tige.", 1.2f}}, "On a nail by the door: a dog's collar. Tige.", ""},
        {"sampler", "Read the sampler",
         {{WALT, "Yan, tan, tethera, methera, pip. Sethera, lethera, hovera, dovera, dick."}, {WALT, "Where did I get that?", 1.8f}},
         "Counting sheep: yan 1, tan 2, tethera 3, methera 4, pip 5, sethera 6, lethera 7, hovera 8, dovera 9, dick 10.", "sampler"},
        {"calendar", "Look at the calendar", {}, "", "", true},
        {"marks", "Look at the door frame",
         {{WALT, "Tethera. Pip. Sethera. Lethera."}, {VO, "The top one came up to my belt.", 0.8f}},
         "Cut in the door frame. Tethera: walked to meeting by himself. Pip: Tige died, cried two days. Sethera: first tooth out. Lethera: today.", "marks"},
        {"bed", "Look under the pillow", {{VO, "There was something hard under the pillow. There would be."}},
         "A box with ten pegs. On the lid: Your box, your numbers. The tooth. The dog. The day we had to go.", ""},
        {"box", "Try the pegs", {}, "", ""},
        {"letter", "Read the letter", {}, "A letter. She had him tell the well about her. He asked if she was the lady for the truck.", "letter"},
        {"register", "Look at the register", {{WALT, "Walter Hale, aged seven. Signed for by the driver."}}, "", "register"},
        {"door", "Try the door", {{VO, "Not yet. I couldn't have told you why."}}, "", ""},
    };

    s.asides = {
        {"wrong-order", {{WALT, "That's how they come on the door. It's not how they come on the lid."}}},
        {"wrong-lid", {{WALT, "Go by the lid. Not by the door."}}},
        {"outside", {{BOY, "It's Nancy's turn. Nancy's hiding."}, {GIRL, "I'm always hiding. I want to stop now.", 1.4f}}},
        // What to do next, for somebody who has been standing about.
        {"no-bed", {{VO, "There was a bed in the corner. It was made up for somebody small."}}},
        {"no-sampler", {{VO, "Your numbers, it said on the lid. There was a row of them stitched up on the wall."}}},
        {"no-marks", {{VO, "The tooth, the dog, the day they had to go. Somebody had kept count of that by the door."}}},
        {"no-box", {{WALT, "Three pegs. The tooth. The dog. The day we had to go."}}},
        {"no-letter", {{WALT, "Go on. Read it."}}},
    };

    s.finding.id = "whose-house";
    s.finding.text = {"The child from the Hale place was called ", ". The woman who stayed was ", "."};
    s.finding.gaps = {
        {{"Warren", "Walter", "Wesley"}, 1, "No. I wouldn't have turned round for that one."},
        {{"the postmistress", "the teacher", "my mother"}, 2, "No. She signed it."},
    };
    s.finding.needs = {"letter"};
    s.finding.onSolved = {{WALT, "The Home gave me Dunning. They told me there'd been a fire. I never asked.", 1.5f},
                          {WALT, "I remember thinking it was funny, how much I didn't mind.", 1.6f}};
    s.notYet = {{VO, "Not yet. I couldn't have told you why."}};
    return s;
}
}  // namespace

const SceneScript& haleScript() {
    static const SceneScript script = build();
    return script;
}
