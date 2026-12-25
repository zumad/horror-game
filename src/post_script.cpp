// Scene 4 of the script, "The post office". All the words of the scene live here.
#include "story.h"

namespace {
const Voice VO = Voice::Narration, WALT = Voice::Walt, HELEN = Voice::Helen;

SceneScript build() {
    SceneScript s;
    s.place = "Main Street";
    s.time = "Harken, 3.35am";
    s.book = "Pask, H.   The post office";
    s.arrival = {
        {VO, "Harken. Twenty-nine years at the bottom of a lake, and you could still have found your way to church."},
        {VO, "I was looking for the post office."},
    };
    s.examines = {
        // Going up
        {"hitch", "Look at the hitching post", {{WALT, "Somebody tied up here and meant to be five minutes."}}, "", ""},
        {"jars", "Look down into the cellar",
         {{WALT, "Peaches."}, {VO, "Somebody had put up peaches that fall, for a winter they weren't going to be here for."}}, "", ""},
        {"nohouse", "Try the door", {{WALT, "Locked."}, {VO, "I don't know why I tried it."}}, "", ""},
        {"joss", "Read the board", {{WALT, "J. Metcalf."}}, "", ""},
        {"harry", "Read the board",
         {{WALT, "H. Metcalf. And that's some wall."}, {VO, "You only build one that high against family."}}, "", ""},
        {"tricycle", "Look at the tricycle", {{WALT, "Whoever rode that would be thirty-five by now."}}, "", ""},
        {"forge", "Look in at the forge",
         {{VO, "The anvil was still on its block. You get an hour to pack, you find out what you can lift."}}, "", ""},
        {"kennel", "Look at the dog house", {{VO, "There was a dog here once. Nobody ever writes down what happened to the dog."}}, "", ""},

        // The ones on the steps
        {"oldman", "Look at the one on the step",
         {{VO, "Silt and weed and shell, right the way through. Whoever it was had been bent like that by work, and it had kept the bend."}}, "", ""},
        {"oldwoman", "Look at the one on the step",
         {{VO, "Worn smooth. You couldn't say who. You could only say she'd been somebody."}}, "", ""},
        {"neighbor", "Look at the one on the step",
         {{VO, "The water had been at the face so long there was no more face to it than a newel post."}}, "", ""},
        {"parson", "Look at the one on the step", {{VO, "Tall, and stooped a little, the way tall men do for company."}}, "", ""},
        {"wife", "Look at the hand",
         {{VO, "A woman's height, and newer than the others. There was a gold ring sunk in the left hand."},
          {VO, "I got the light down beside it and read the inside."},
          {WALT, "E.D. to B.D., 1941."},
          {WALT, "Earl's got one like that.", 1.4f}},
         "A ring on one of them: E.D. to B.D., 1941.", ""},
        {"bowler", "Look at the shirt",
         {{WALT, "Frank."}, {VO, "I'd seen that shirt tonight, in a picture frame, with a man in it."}}, "Another has a New Harken Lanes shirt on. Frank.", ""},
        {"small", "Look at the small one",
         {{VO, "It came up to about my belt."}, {VO, "I wanted to tell it to button its coat. It didn't have a coat."}}, "", ""},

        // The post office
        {"counter", "Step up to the window", {{WALT, "Two threes and a postcard."}, {VO, "Nobody laughed."}}, "", ""},
        {"clock", "Look at the clock", {{WALT, "Stopped at twenty-five to four."}, {VO, "I looked at my watch. Twenty-five to four."}}, "", ""},
        {"shelves", "Look along the shelves", {{VO, "Parcels, still tied. Everybody in town was expecting something."}}, "", ""},
        {"hale", "Look in the last box", {{WALT, "Hale. Everybody else got mail."}}, "", ""},
        {"phone", "Look at the telephone", {{WALT, "Another one of Pask's. Who were you planning to call, Howard?"}}, "", ""},
        {"note", "Read the note", {{WALT, "So the number's people."}},
         "Peg's drawer: heads per house, in the order of her route. Not Hale's.", "note"},
        {"route", "Read the seed packet", {{WALT, "Five stops."}},
         "Route: Parsonage, Joss Metcalf, Harry, Schoolhouse, Forge.", "route"},
        {"vacate", "Read the other notice", {}, "", "", true},
        {"tally", "Read the notice", {{WALT, "Forty-three people. You could know what every one of them had for supper."}},
         "Sept 1928: Forge 9, Hale 2, H. Metcalf 8, J. Metcalf 9, Parsonage 7, Schoolhouse 8. Total 43.", "tally"},
        {"letter", "Read the letter",
         {{VO, "It had never been opened. I've read other people's mail for a living, and I still looked over my shoulder."}}, "", "letter"},
        {"cashdrawer", "Look at the lock", {{WALT, "Five wheels."}}, "", "", true},
        {"register", "Open the register",
         {{WALT, "Everybody who got on a truck, October seventh, twenty-eight. They signed for it, like a parcel."},
          {WALT, "I can't make out the name.", 1.0f}},
         "On the trucks: 7, 9, 8, 8, 9. Hale place, 1, aged seven.", "register"},
        {"schoolkey", "Take the key", {{WALT, "School."}}, "The school key, out of the same drawer. Top of the road.", ""},
        {"page", "Look at the notebook", {{WALT, "I had something there.", 1.6f}}, "", "page"},
    };

    s.asides = {
        {"facing", {{VO, "They were on the doorsteps. They were all turned the same way, down the hill, toward the well house."}}},
        {"moved", {{WALT, "That one was on its step."}}},
        {"inside",
         {{VO, "A town leaves paper behind. People forget that."},
          {VO, "You can drown a place, and somewhere there's still a woman's handwriting that says who owed for stamps."}}},
        {"commission", {{WALT, "That's the order the Commission has them in. It isn't hers."}}},
        {"no-note", {{WALT, "She'd have left word for whoever was minding it."}}},
        {"no-route", {{WALT, "The order she walks it. That'd be written down somewhere too."}}},
        {"no-tally", {{WALT, "Heads per house. Somebody must have counted them."}}},
        {"no-luck", {{WALT, "Her route. In her order."}}},
        {"no-answer", {{WALT, "There's a telephone ringing back there."}}},
        {"no-register", {{WALT, "There's a cash drawer in there that I haven't had open."}}},
        {"flooded", {{VO, "The bottom of the street was gone. The water had come up while I was on the telephone."}}},
        {"key-first", {{WALT, "The school will be locked. There was a key in that drawer."}}},
        {"no-book", {{VO, "A town leaves paper behind. People forget that."}}},
        {"no-post", {{VO, "I was looking for the post office."}}},
        {"no-school", {{WALT, "School first."}}},
        {"road", {{VO, "They'd come out into the road."}, {VO, "There was a small one with them now.", 0.8f}}},
    };

    s.finding.id = "who-is-missing";
    s.finding.text = {"Forty-three people lived in Harken and ", " left. The one who stayed was from ", ", and was ", "."};
    s.finding.gaps = {
        {{"41", "42", "43"}, 1, "No. Add up the trucks."},
        {{"the Forge", "the Hale place", "the Parsonage"}, 1, "No. That house came out the way it went in."},
        {{"a child", "a grown-up"}, 1, "No. The child's the one that got on the truck."},
    };
    s.finding.needs = {"tally", "register"};
    s.finding.onSolved = {
        {WALT, "Somebody put a seven-year-old on a truck and stayed behind. Who does that?"},
        {VO, "I rubbed at the name with my thumb. It didn't come up any clearer.", 0.6f},
        {VO, "That made two missing persons, thirty years apart. Nobody was paying me for the second one."},
        {VO, "I wrote it down anyway."},
    };

    s.call.opening = {{HELEN, "Any luck with Peg's drawer?"}};
    s.call.choices = {
        {"Report",
         {{WALT, "The town's one short. Somebody at the Hale place never left."},
          {HELEN, "Is that so? I hadn't been told that."},
          {HELEN, "When you get to the school, think where each of them sat. The teacher kept a troublemaker by the stove and a dreamer by the window.", 2.2f, "breath"},
          {HELEN, "The window is the one you want."}},
         true, "Helen: stove for the troublemaker, window for the dreamer. The window's the one I want."},
        {"Hold back", {{WALT, "Old paperwork."}, {HELEN, "Poor man. Do you never go home, Mr. Dunning?"}}, false},
    };

    s.notYet = {{WALT, "Post office first."}};
    s.leaving = {{VO, "The school was at the top. I walked up the middle of the road, and I didn't count them."}};
    return s;
}
}  // namespace

const SceneScript& postScript() {
    static const SceneScript script = build();
    return script;
}

const std::vector<int>& drawerNumber() {
    static const std::vector<int> number = {7, 9, 8, 8, 9};  // Parsonage, Joss, Harry, Schoolhouse, Forge
    return number;
}
