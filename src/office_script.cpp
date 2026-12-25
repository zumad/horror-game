// Scene 1 of the script, "The office". All the words of the scene live here.
#include "story.h"

namespace {
const Voice VO = Voice::Narration, WALT = Voice::Walt, HELEN = Voice::Helen;

SceneScript build() {
    SceneScript s;
    s.place = "The office";
    s.time = "Boston, 11.40pm";
    s.book = "November 1957";
    s.arrival = {{VO, "It was raining, and the phone rang at eleven-forty. I let it go four times, so as not to look hungry."}};
    s.examines = {
        {"bottle", "Look at the bottle", {{WALT, "Dinner."}}, "", ""},
        {"citation", "Turn over the frame",
         {{WALT, "They gave me a pension and a handshake, and nobody'd look at me. I figured I must have done something."}}, "", "citation"},
        {"photo", "Look in the wallet", {{WALT, "Off some old case. I ought to send it back."}}, "", "photo"},
        {"letter", "Read the letter", {{WALT, "She gets like this."}}, "", "letter"},
        {"drawing", "Look at the drawing", {{WALT, "Last tenant had a kid."}}, "", "drawing"},
        {"notebooks", "Look at the notebooks", {{WALT, "I go through a lot of them. I don't know what I do with the old ones."}}, "", ""},
        {"board", "Look at the board", {}, "", "", true},  // he has nothing to say about them: they are there to be read
        {"wallmap", "Look at the map", {}, "", "", true},
        {"courier", "Look at the newspaper", {}, "", "", true},
        {"hat", "Take your hat", {{WALT, "Not with the phone ringing."}}, "", ""},
        {"door", "Try the door", {{WALT, "Not with the phone ringing."}}, "", ""},
        {"rain", "Try the door", {{WALT, "Still raining. I'll want my hat."}}, "", ""},
        {"phone", "Answer the telephone", {{WALT, "Quiet now."}}, "", ""},
    };
    s.call.opening = {
        {HELEN, "Mr. Dunning? They say you find people."},
        {WALT, "I look for people. Finding them's extra."},
        {HELEN, "My husband stopped talking to me on Tuesday night."},
        {WALT, "That happens, ma'am. Mostly they start up again."},
        {HELEN, "We'd been talking for hours. He told me everything, just everything. And then he stopped."},
        {HELEN, "His name is Howard Pask. He's the engineer out at the Harken dam. They've let the water out of the valley, and he's all alone with it."},
        {WALT, "You call the police?"},
        {HELEN, "I called you. Howard had your name written down."},
        {WALT, "Did he say why?"},
        {HELEN, "He said it was a shame about you."},
    };
    s.call.choices = {
        {"What does he look like?", {{WALT, "What does he look like?"}, {HELEN, "..."}, {HELEN, "He never said."}}, false, "What does he look like? \"He never said.\""},
        {"Who's paying?",
         {{WALT, "Who's paying?"},
          {HELEN, "There's two hundred dollars in his desk at the gatehouse. Second drawer, under the maps. Nobody knows about it. He told me."}},
         false, "$200 in his desk at the gatehouse. Second drawer, under the maps."},
    };
    s.call.closing = {{HELEN, "You'll have to come before six. That's when the gates close and it all goes under again."}};
    s.call.note = "Thurs Nov 14, 11.40pm. Mrs. Howard Pask. Husband missing since Tues. Harken dam. Before 6.";
    s.asides = {{"no-hat", {{WALT, "Still raining. I'll want my hat."}}}};
    s.leaving = {
        {VO, "She had a voice like the second drink. I should have asked her a lot more questions."},
        {VO, "What I asked myself was whether the car would make it."},
    };
    return s;
}
}  // namespace

const SceneScript& officeScript() {
    static const SceneScript script = build();
    return script;
}
