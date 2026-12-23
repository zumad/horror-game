// Scene 9 of the script, its eighth: "The telling", and the three ways it ends. All the words of it live here.
// Nobody tells the story over this one. The voice only starts again at the well, and by then he can hear it.
#include "story.h"

namespace {
const Voice VO = Voice::Narration, WALT = Voice::Walt, HELEN = Voice::Helen, EDITH = Voice::Edith, NANCY = Voice::Nancy, ECHO = Voice::Echo,
            LORRAINE = Voice::Lorraine, CHILD = Voice::Child;

// What he reported on the telephone, as he said it.
Line reported(const SceneScript& s) {
    for (const CallChoice& c : s.call.choices)
        if (c.reports) return {ECHO, c.lines.front().text, 1.2f, "echo"};
    return {ECHO, ""};
}

SceneScript build() {
    SceneScript s;
    s.place = "The telling";
    s.time = "Harken, 5.35am";
    s.book = "";
    s.examines = {
        {"box", "Try the key", {}, "", "papers"},
        {"again", "Read them again", {}, "", "papers"},
        {"her", "Pick her up", {}, "", ""},
    };

    s.asides = {
        {"hired", {{WALT, "I didn't miss anybody.", 1.0f}, {WALT, "There was nobody it could call me with. So it hired me.", 1.4f}}},
        // She has a face.
        {"remember", {{WALT, "I don't remember you.", 0.8f}}},
        {"worked-out", {{WALT, "I don't remember you. I worked you out.", 1.6f}}},

        // The well, in the voices it has been given.
        {"helen", {{HELEN, "You found somebody after all, Mr. Dunning. Who is she? I ought to have it for the file.", 1.0f}}},
        {"helen-tell", {{WALT, "Nancy Dunning. She was seven.", 0.5f}}},
        {"helen-lie", {{WALT, "Nobody. There's nobody here.", 0.5f}}},
        {"edith", {{EDITH, "Put it down, my lamb. You did before.", 1.0f}, {EDITH, "You walked up that hill so light.", 0.6f}}},
        {"edith-tell", {{WALT, "I left you here. I got on the truck and I left you.", 0.7f}}},
        {"edith-lie", {{WALT, "You came with me. We had a place in Worcester. You got old.", 0.7f}}},
        {"echo-wellhouse", {reported(wellhouseScript())}},
        {"echo-post", {reported(postScript())}},
        {"echo-school", {{ECHO, schoolScript().call.opening.front().text, 1.2f, "echo"}}},  // he always says that one
        {"echo-meeting", {reported(meetingScript())}},
        {"nancy",
         {{NANCY, "Daddy?"},
          {NANCY, "I took my sandal off in the car. I had a blister. I said I'd hop.", 1.6f},
          {NANCY, "There was a boy and he sounded like you. He said it was a good place to hide.", 1.2f},
          {NANCY, "You came to the hole and you talked to me. You talked to me all night.", 1.2f},
          {NANCY, "And then you stopped knowing who I was.", 1.0f},
          {NANCY, "Daddy? Say something.", 2.0f}}},

        // And now it wants to tell this one too.
        {"voice", {{VO, "It was raining, and the phone rang at eleven-forty. I let it go four times, so as not to look", 1.6f}}},
        {"pleading",
         {{NANCY, "Daddy?", 2.6f, "", 0.95f},
          {NANCY, "I can hear you breathing.", 2.0f, "", 0.85f},
          {NANCY, "You don't have to do it right. Just say it.", 2.4f, "", 0.72f},
          {NANCY, "You told me such a lot, before.", 2.6f, "", 0.60f},
          {NANCY, "It's cold, Daddy.", 2.8f, "", 0.48f},
          {NANCY, "I'll count. And then you say something.", 2.8f, "", 0.38f},
          {NANCY, "Yan. Tan. Teth", 2.4f, "off", 0.30f}}},

        // Told
        {"told",
         {{VO, "hungry.", 0.5f},
          {VO, "There was a girl in it. She was seven. She had a tooth out, and she squinted, and she had my chin.", 0.7f},
          {VO, "She took her sandal off in the car. She had a blister. She said she'd hop.", 0.5f},
          {VO, "I told it all of that. I've always been good at the telling.", 0.5f},
          {VO, "It got easier as it went. It does.", 0.9f, "page"},
          {VO, "There was a well house at the bottom of a lake, and a man who had come a long way to look inside it.", 0.8f},
          {VO, "There wasn't anybody there.", 1.6f, "room"}}},
        {"old-case", {{VO, "Off some old case. I ought to send it back.", 1.0f}}},
        {"dad",
         {{CHILD, "Mister? They say you find people.", 1.4f},
          {WALT, "I look for them, sweetheart. Who'd you lose?", 0.4f},
          {CHILD, "My dad.", 1.2f},
          {WALT, "Sure. What does he look like?", 1.8f}}},

        // Kept
        {"lorraine", {{LORRAINE, "Hello?", 1.6f}, {LORRAINE, "Walt?", 1.8f}, {WALT, "I've got her. Lorraine, I've got her, she's here with me.", 1.0f}}},
        {"what-was-she-like",
         {{WALT, "I don't remember any of it. I don't remember her. So you'll have to tell me. Will you?", 4.2f},
          {WALT, "Start at the beginning. What was she like?", 1.0f}}},
        {"her-name-first",
         {{WALT, "I don't remember any of it. I don't remember her. So you'll have to tell me. Will you?", 4.2f}, {WALT, "Tell me her name first.", 1.0f}}},
        {"she-tells-him", {{LORRAINE, "She was", 2.6f}}},

        // False
        {"got-out",
         {{WALT, "You got out.", 1.0f},
          {NANCY, "Did I?", 1.4f},
          {WALT, "You got scared and you crawled back out the way you came. I was there.", 0.6f},
          {WALT, "I carried you up to the car with one shoe on. We stopped for ice cream.", 0.4f},
          {WALT, "You were nine on Thursday. You're at home.", 0.8f}}},
        {"oh", {{NANCY, "Oh.", 0.4f}, {NANCY, "All right.", 1.2f}}},
        {"breakfast", {{NANCY, "What do I like for breakfast?", 3.4f}, {WALT, "Toast.", 2.6f, "hand"}, {NANCY, "I like toast.", 1.6f}}},

        // What to do next, for somebody who has been standing about.
        {"no-down", {{WALT, "Down. It's all down from here."}}},
        {"no-box", {{WALT, "Pask's box. It's written down in there, who she is."}}},
        {"no-name", {{WALT, "N. That's on the tape."}, {WALT, "And I've heard somebody say it. Tonight, in the rain.", 0.8f}}},
        {"no-coat", {{WALT, "All right. All right, kid."}}},
        {"no-stair", {{WALT, "Up the stair. Come on."}}},
    };

    s.finding.id = "her-name";
    s.finding.text = {"Her name is ", "."};
    s.finding.gaps = {{{"Norma", "Nancy", "Nora", "Nell"}, 1, "No."}};
    s.finding.needs = {"box"};
    s.addUp = {};
    return s;
}

// The places he ends up in, once he is out of the valley.
SceneScript after(const char* place, const char* time) {
    SceneScript s;
    s.place = place;
    s.time = time;
    s.examines = {{"phone", "Answer the telephone", {}, "", ""}, {"photo", "Look in the wallet", {}, "", "photo"}};
    s.asides = tellingScript().asides;
    return s;
}
}  // namespace

const SceneScript& tellingScript() {
    static const SceneScript script = build();
    return script;
}
const SceneScript& toldScript() {
    static const SceneScript script = after("The office", "Boston, 11.40pm");
    return script;
}
const SceneScript& keptScript() {
    static const SceneScript script = after("New Harken", "6.40am");
    return script;
}
const SceneScript& falseScript() {
    static const SceneScript script = after("", "");
    return script;
}
