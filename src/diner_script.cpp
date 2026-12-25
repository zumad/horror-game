// Scene 1 of the script, part two: "The diner". All the words of the scene live here.
#include "story.h"

namespace {
const Voice VO = Voice::Narration, WALT = Voice::Walt, DOT = Voice::Dot, EARL = Voice::Earl, HARRY = Voice::Harry;

SceneScript build() {
    SceneScript s;
    s.place = "The diner";
    s.time = "New Harken, 2.20am";
    s.book = "Pask, H.   New Harken";
    s.arrival = {
        {VO, "You learn a town at its diner. Two in the morning is best."},
        {VO, "Nobody's got the strength to lie."},
    };
    const Line offer{DOT, "Sit down before you fall down, hon. Coffee?", 0.6f};
    s.talk = {
        offer,
        {WALT, "Black."},
        {WALT, "I'm looking for Howard Pask.", 1.6f, "pour"},
        {DOT, "Howard? Sure. Engineer. He's only been here a year and a half."},
        {DOT, "Sweet man. Bit of a worrier."},
        {WALT, "What's he worry about?"},
        {DOT, "People. He comes in and asks after people."},
        {DOT, "\"Where's Carl these days?\" Carl who, I say."},
        {EARL, "He asked me how my wife was. I said, what wife?", 0.5f, "laugh"},
        {DOT, "That's Earl. Don't mind Earl.", 1.4f},
        {WALT, "Anybody go missing around here, Earl?", 0.8f, "quiet"},
        {EARL, "Here? Nobody ever leaves.", 2.6f},
        {HARRY, "We're very happy here.", 1.4f},
        {DOT, "That's Mr. Metcalf. He's our oldest.", 1.2f},
        {DOT, "You look tired, hon. You ought to go down and tell it to the lake.", 1.0f},
        {DOT, "When there's a lake. That's what we do. You feel so much better."},
    };
    s.examines = {
        {"sign", "Read the sign", {{WALT, "Twenty-nine years old. I've got a hat older than that."}}, "", ""},
        {"dark", "Look down into the valley", {{WALT, "There's supposed to be a lake there."}}, "", ""},
        {"mugs", "Look at the mugs",
         {{WALT, "Whose are those?"}, {DOT, "One for every regular. There's six of us, counting me."}, {WALT, "I count ten.", 0.4f}, {DOT, "They came with the place, I guess.", 2.8f}},
         "Mug rack, ten names. Six regulars, counting Dot.", ""},
        {"cup", "Look at the second coffee",
         {{WALT, "Somebody sitting here?"}, {EARL, "Habit."}, {WALT, "Habit of what?"}, {EARL, "Couldn't tell you.", 2.4f}},
         "Earl gets two coffees. One goes cold. He doesn't know what for.", ""},
        {"photo", "Look at the photograph", {{WALT, "Bowling team?"}, {EARL, "That's us. Me and Lou."}}, "Bowling team. Five men, five shirts. \"Me and Lou.\"", "bowling"},
        {"team", "Ask Earl about the picture by the door", {{WALT, "Who's that in the picture, by the door?"}, {EARL, "That's us. Bowling team. Me and Lou.", 0.4f}, {WALT, "There's five of you."}, {EARL, "Sure. Me and Lou.", 1.2f}}, "", ""},
        {"booths", "Look at the table", {{WALT, "Laid for four."}, {WALT, "There's dust on the forks.", 0.5f}}, "Every table set. Dust on the forks at one of them.", ""},
        {"jukebox", "Look at the jukebox", {{WALT, "Out of nickels."}}, "", ""},
        {"board", "Look at the notices", {}, "", "", true},
        {"calendar", "Look at the calendar", {{WALT, "Friday, by now."}}, "", ""},
        {"harry", "Talk to Mr. Metcalf", {{WALT, "Where'd you live before the ridge, Mr. Metcalf?"}, {HARRY, "Before?", 0.8f}, {HARRY, "Who?", 2.2f}}, "Metcalf. Oldest man in town. Doesn't recall living anyplace else.", ""},
        {"dot", "Talk to Dot", {{DOT, "More coffee, hon?"}}, "", ""},
        {"earl", "Talk to Earl", {{EARL, "Quiet tonight."}}, "", ""},
        {"way", "Ask Dot the way to the dam",
         {{WALT, "How do I get down to the dam?"},
          {DOT, "Right out of the lot, hon, and down till the road quits."},
          {DOT, "You'll see Howard's lamp. He never puts it out."},
          {WALT, "What do I owe you?"},
          {DOT, "You never touched it."}},
         "The dam: right out of the lot, down till the road quits.", ""},
        {"lost", "Go out to the car", {{VO, "I still didn't know the way to the dam. Dot would."}}, "", ""},
    };
    s.finding.id = "missing";
    s.finding.text = {"There are ", " people missing from New Harken, and the people here ", "."};
    s.finding.gaps = {
        {{"two", "four", "six"}, 1, "Ten mugs on the wall. Six people to drink out of them."},
        {{"are hiding it", "don't know it", "did it"}, 1, "People with something to hide would start with the mugs."},
    };
    s.finding.needs = {"mugs", "cup", "photo"};
    s.finding.onSolved = {
        {VO, "I'd met liars. I'd been married to the police department."},
        {VO, "These people weren't lying. It was like asking a man about the color of a wall that wasn't there."},
    };
    s.asides = {
        {"no-mugs", {{VO, "There was a wall of mugs behind that girl, and nobody in to drink out of them. I hadn't asked her."}}},
        {"no-cup", {{VO, "Earl had two coffees in front of him. I hadn't asked who the other one was for."}}},
        {"no-photo", {{VO, "There was a picture by the door with Earl in it. I hadn't asked him about that."}}},
        {"no-way", {{VO, "I still didn't know the way to the dam. Dot would."}}},
        {"no-seat", {offer}},
        {"no-diner", {{VO, "You learn a town at its diner. Two in the morning is best."}}},
    };
    s.notYet = {{VO, "I'd driven two hours. I could stand to ask one more question."}};
    return s;
}
}  // namespace

const SceneScript& dinerScript() {
    static const SceneScript script = build();
    return script;
}
