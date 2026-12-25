// Scene 5 of the script, "The schoolroom". All the words of the scene live here.
#include "story.h"

namespace {
const Voice VO = Voice::Narration, WALT = Voice::Walt, HELEN = Voice::Helen, HOWARD = Voice::Howard;

SceneScript build() {
    SceneScript s;
    s.place = "The schoolroom";
    s.time = "Harken, 3.50am";
    s.book = "Pask, H.   The school";
    s.arrival = {{VO, "One room, slate floor, half a roof."}};
    s.examines = {
        // Outside
        {"schooldoor", "Unlock the door", {{WALT, "School's in."}}, "", ""},
        {"name", "Read the board", {{WALT, "Harken School. Eighteen sixty-one."}}, "", ""},
        {"swing", "Look at the swing", {{VO, "One rope had let go. The other one was still at it."}}, "", ""},
        {"belfry", "Look up at the bell house", {{WALT, "No bell."}}, "", ""},
        {"meetinghouse", "Look up the hill", {{VO, "The meetinghouse had the top of the hill to itself."}}, "", ""},

        // Low Water
        {"howard", "Speak to him", {{WALT, "Mr. Pask."}, {VO, "He went on smiling at the door."}}, "", ""},
        {"board", "Read the blackboard",
         {{WALT, "My name is."}, {VO, "Over and over, in a neat engineer's hand, and nothing after it."}}, "", ""},
        {"frames", "Look at the desks", {{WALT, "Six."}}, "", ""},
        {"stove", "Look at the stove", {{VO, "Somebody had left the poker in it. They must have thought they'd be back Monday."}}, "", ""},
        {"watch", "Look at the watch",
         {{VO, "A steel watch, shut, laid out in front of him like a place setting. Something about it bothered me."}}, "", ""},
        {"watch-open", "Open the watch", {{WALT, "Helen. Nineteen-nine to nineteen fifty-three."}},
         "The watch: her picture, true. Cut in the lid: Helen, 1909 to 1953.", "watch"},
        {"phone", "Listen", {{HELEN, "Mr. Dunning? Are you still there?"}}, "", ""},

        // What he asks her
        {"ask-where", "Where's your husband right now?",
         {{WALT, "Where's your husband right now?"}, {HELEN, "In the well house, sitting with her. He has his lantern lit.", 0.6f}},
         "Where is he? \"The well house, lantern lit.\" False.", ""},
        {"ask-found", "What did he find down there?",
         {{WALT, "What did he find down there?"}, {HELEN, "A blue sweater. One sandal. God help her.", 0.6f}},
         "What did he find? \"A sweater. One sandal.\" True.", ""},
        {"ask-night", "What kind of night is it?",
         {{WALT, "What kind of night is it?"}, {HELEN, "Clear. He could see every star.", 0.6f}},
         "What kind of night? \"Clear.\" False, since Wednesday.", ""},
        {"ask-board", "What's written on the blackboard?",
         {{WALT, "What's written on the blackboard?"}, {HELEN, "What blackboard? Howard's never set foot in that school.", 0.6f}},
         "On the board? \"What blackboard?\" False. His own hand.", ""},
        {"ask-watch", "What does he keep in his watch?",
         {{WALT, "What does he keep in his watch?"}, {HELEN, "My picture.", 0.6f}},
         "In his watch? \"My picture.\"", ""},

        // High Water
        {"window", "Look out of the window",
         {{VO, "There was weed out there, standing up straight, and a light a long way over it."}}, "", ""},
        {"coats", "Look at the coats", {{VO, "Six small ones and a large one. They moved a little, all together."}}, "", ""},
        {"schoolmap", "Look at the map", {}, "", "", true},
        {"fire", "Look at the fire", {{VO, "It burned slowly, and leaned like weed. It was warm."}}, "", ""},
        {"daybook", "Read the daybook", {{VO, "The teacher kept a daybook. The page was dry."}},
         "Tom front, by the stove. Peter behind him. Annie and Joan in front, Annie at the window. William middle, back.", "daybook"},
        {"desk-annie", "Lift the lid", {{WALT, "Cough syrup. For her chest."}}, "", ""},
        {"desk-joan", "Lift the lid", {{WALT, "A hair ribbon."}}, "", ""},
        {"desk-tom", "Lift the lid", {{WALT, "A note home, about language. It never got there."}}, "", ""},
        {"desk-william", "Lift the lid", {{WALT, "A wren, in a matchbox."}}, "", ""},
        {"desk-peter", "Lift the lid", {{WALT, "Marbles."}}, "", ""},
        {"desk-hale", "Lift the lid",
         {{VO, "A boy had carved a W in the lid, and been stopped before he got to the end of it."},
          {VO, "There was a mussel shell. And a card, in a big round hand."}},
         "The Hale boy's desk: one to bring it up, two to send it down. Never three.", "card"},
        {"teacher", "Speak to him", {{HOWARD, "Hello. Are you the new teacher?"}}, "", ""},
        {"chalkboard", "Pick up the chalk", {{VO, "He'd got as far as the verb."}}, "", "", true},
        {"face", "",
         {{HOWARD, "She wanted company. That's all I thought.", 1.6f},
          {HOWARD, "I only told it about her, and it was so quiet, it was such a good listener."},
          {HOWARD, "So I told it about Helen. How she sounded. I told it everything but the end."},
          {HOWARD, "I never could say the end."},
          {HOWARD, "My box. It's written down in my box, who she is.", 3.0f, "key"},
          {HOWARD, "I never called you. I wouldn't have called you with it, not you.", 0.4f},
          {HOWARD, "It doesn't take it off you, do you see? You hand it over. And you're glad."},
          {WALT, "Who is she, Mr. Pask?", 0.5f},
          {HOWARD, "Hello. Are you the new teacher?", 2.8f, "smile"}},
         "", ""},
    };

    s.asides = {
        {"found",
         {{VO, "I'd been hired to find Howard Pask, and there he was. Case closed. I could have sent a bill."},
          {WALT, "Mr. Pask? Your wife's been asking for", 0.4f}}},
        {"answer", {{HELEN, "You're at the school. Have you found him?"}}},
        {"hold", {{WALT, "Hold the line, Mrs. Pask."}}},
        {"breath", {{VO, "I'd like to say I had a line for that."}}},
        {"not-him", {{HOWARD, "Hello. Are you the new teacher?"}}},
        {"no-school", {{WALT, "School first."}}},
        {"no-answer", {{WALT, "There's a telephone ringing back there."}}},
        {"no-watch", {{VO, "A steel watch, shut, laid out in front of him like a place setting. Something about it bothered me."}}},
        {"no-word", {{VO, "She was still on the line."}}},
        {"no-card", {{WALT, "The boy from the Hale place sat in here somewhere."}}},
        {"no-daybook", {{WALT, "Six lids, and they all look alike. The teacher would know who sat where."}}},
        {"no-name", {{WALT, "I came for Pask. He wants somebody to finish his sentence."}}},
        {"flooded", {{VO, "The street back down was roaring with dark water. The only way was up."}}},
    };

    s.finding.id = "who-is-calling";
    s.finding.text = {"My client knows everything up to ", ", because she only knows ", ". Helen Pask is ", "."};
    s.finding.gaps = {
        {{"Tuesday night", "Wednesday night", "Thursday night"}, 0, "No. She has stars out. It's been fog since Wednesday morning, and his log stops the night before."},
        {{"what she sees", "what she's been told"}, 1, "No. He's sitting right in front of me, and she has him in the well house."},
        {{"at home", "with her sister", "dead"}, 2, "No. Look at what's cut in the lid."},
    };
    s.finding.needs = {"ask-where", "ask-found", "ask-night", "ask-board", "ask-watch", "watch-open"};
    s.finding.onSolved = {{VO, "She was still on the line."}};
    s.finding.fades = "Helen";

    s.call.opening = {{WALT, "Lady, you've been dead four years."}, {HELEN, "Have I? Nobody told me that.", 4.2f}};
    s.call.choices = {{"", {}, true}};  // he has said it already

    s.notYet = {{WALT, "School first."}};
    s.leaving = {{VO, "I had a key that wasn't mine and a card that wasn't meant for me. I went up the hill."}};
    return s;
}
}  // namespace

const SceneScript& schoolScript() {
    static const SceneScript script = build();
    return script;
}
