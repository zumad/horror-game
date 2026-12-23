// Tests for the rules of the story. No test library: each CHECK reports its own line.
#include "story.h"

#include <algorithm>
#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(x) \
    do { \
        if (!(x)) { std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #x); ++failures; } \
    } while (0)

static void gather(Story& s) {
    for (const auto& id : s.script().finding.needs) s.examine(id);
}

static void answer(Story& s, int a, int b, int c) {
    const int want[] = {a, b, c};
    for (int g = 0; g < 3; ++g)
        while (s.selected(g) != want[g]) s.cycle(g, 1);
}

static void theScriptIsWellFormed() {
    const SceneScript& s = wellhouseScript();
    Story story(s);
    CHECK(s.finding.text.size() == s.finding.gaps.size() + 1);
    for (const auto& id : s.finding.needs) CHECK(story.find(id) && !story.find(id)->fact.empty());
    for (const auto& g : s.finding.gaps) {
        CHECK(g.correct >= 0 && g.correct < static_cast<int>(g.options.size()));
        CHECK(!g.objection.empty());
    }
    std::set<std::string> ids;
    for (const auto& e : s.examines) {
        CHECK(ids.insert(e.id).second);
        CHECK(!e.lines.empty() && !e.prompt.empty());
    }
}

static void theOfficeIsWellFormed() {
    Story s(officeScript());
    std::set<std::string> ids;
    for (const auto& e : s.script().examines) {
        CHECK(ids.insert(e.id).second);
        CHECK(!e.lines.empty() && !e.prompt.empty());
        CHECK(!s.examine(e.id).empty());
    }
    CHECK(s.notes().empty());  // nothing in the office is about the case
    CHECK(s.stage() == Stage::Searching && s.findingState() == FindingState::Hidden);
    CHECK(s.script().call.choices.size() == 2);
    for (const auto& c : s.script().call.choices) CHECK(!c.lines.empty() && !c.reports);
    CHECK(!s.script().call.closing.empty() && !s.script().leaving.empty());
    s.note(s.script().call.note);
    CHECK(s.notes().size() == 1 && !s.notes()[0].empty());
}

static void thePostOfficeAddsUp() {
    Story s(postScript());
    const FindingDef& f = s.script().finding;
    CHECK(f.text.size() == f.gaps.size() + 1);
    std::set<std::string> ids;
    for (const auto& e : s.script().examines) {
        CHECK(ids.insert(e.id).second);
        CHECK(!e.lines.empty() && !e.prompt.empty());
    }
    for (const auto& id : f.needs) CHECK(s.find(id) && !s.find(id)->fact.empty());
    for (const char* id : {"facing", "moved", "inside", "commission", "no-note", "no-route", "no-tally", "no-luck", "flooded", "key-first", "road"})
        CHECK(s.script().asides.count(id) == 1);
    // Heads per house in the order of the route, not of the Commission's list; the Hales left one of two behind.
    CHECK((drawerNumber() == std::vector<int>{7, 9, 8, 8, 9}));
    int gone = 1;
    for (int n : drawerNumber()) gone += n;
    CHECK(std::to_string(gone) == f.gaps[0].options[static_cast<size_t>(f.gaps[0].correct)]);
    CHECK(f.gaps[1].options[static_cast<size_t>(f.gaps[1].correct)] == "the Hale place");
    gather(s);
    CHECK(s.stage() == Stage::Reasoning);
    answer(s, 1, 1, 0);
    CHECK(!s.attempt().solved);
    answer(s, 1, 1, 1);
    CHECK(s.attempt().solved && s.stage() == Stage::Solved);
    s.ring();
    s.pickUp();
    CHECK(s.choose(0).reports && s.stage() == Stage::Called);
    CHECK(s.leave() && !s.script().leaving.empty() && !s.script().notYet.empty());
}

static void onlyTheWatchSaysSheIsDead() {
    Story s(schoolScript());
    const FindingDef& f = s.script().finding;
    CHECK(f.text.size() == f.gaps.size() + 1);
    std::set<std::string> ids;
    for (const auto& e : s.script().examines) {
        CHECK(ids.insert(e.id).second);
        CHECK(!e.lines.empty() && (!e.prompt.empty() || e.id == "face"));  // he does that by himself
    }
    for (const auto& id : f.needs) CHECK(s.find(id) && !s.find(id)->fact.empty());
    for (const char* id : {"found", "answer", "hold", "breath", "not-him", "no-card", "no-daybook", "no-name", "flooded"}) CHECK(s.script().asides.count(id) == 1);
    CHECK(f.text.back() == "." && f.text[2].find(f.fades) != std::string::npos);  // the part she takes with her
    for (const auto& id : f.needs)
        if (id != "watch-open") s.examine(id);
    CHECK(s.stage() == Stage::Searching);
    s.examine("watch-open");
    CHECK(s.stage() == Stage::Reasoning);
    int solved = 0;
    for (int k = 0; k < 18; ++k) {
        Story t(schoolScript());
        gather(t);
        answer(t, k % 3, k / 3 % 2, k / 6);
        if (t.attempt().solved) {
            ++solved;
            CHECK(k % 3 == 0 && k / 3 % 2 == 1 && k / 6 == 2);
        }
    }
    CHECK(solved == 1);
    answer(s, 0, 1, 2);
    CHECK(s.attempt().solved && s.stage() == Stage::Solved);
    // Whatever he told her before, he tells her this.
    CHECK(s.script().call.choices.size() == 1);
    s.ring();
    CHECK(s.pickUp().size() == 2);
    CHECK(s.choose(0).reports && s.findingState() == FindingState::Told);
    CHECK(s.leave() && !s.script().leaving.empty() && !s.script().notYet.empty());
}

static void theBookIsAllItTakes() {
    Story s(meetingScript());
    const FindingDef& f = s.script().finding;
    std::set<std::string> ids;
    for (const auto& e : s.script().examines) {
        CHECK(ids.insert(e.id).second);
        CHECK(!e.lines.empty() && !e.prompt.empty());
    }
    // He walks in with the sentence. It has no gaps, and it is the one he wrote in the schoolroom.
    CHECK(f.carried && f.gaps.empty() && f.text.size() == 1 && s.findingState() == FindingState::Solved);
    const FindingDef& school = schoolScript().finding;
    CHECK(f.text[0].rfind(school.text[0] + school.gaps[0].options[0] + school.text[1] + school.gaps[1].options[1], 0) == 0);
    for (const auto& e : s.script().examines)
        if (e.id != "book") s.examine(e.id);
    CHECK(s.stage() == Stage::Searching);
    s.examine("book");
    CHECK(s.stage() == Stage::Solved && s.findingState() == FindingState::Solved);
    for (const char* id : {"no-chest", "no-bar", "no-water", "no-coil", "no-ring", "no-down", "no-up", "no-down-bar", "no-book", "no-answer", "no-lamp", "no-hale", "deaf", "rising", "up-already", "down-already", "off-it-goes", "up-it-comes"})
        CHECK(s.script().asides.count(id) == 1);
    s.ring();
    s.pickUp();
    CHECK(s.script().call.choices.size() == 2 && s.script().call.choices[1].lines.back().pause >= 10);  // it is a long wait
    CHECK(s.choose(0).reports && s.findingState() == FindingState::Told);
    CHECK(s.leave() && !s.script().leaving.empty() && !s.script().notYet.empty());
}

static void theHalePlaceIsHis() {
    Story s(haleScript());
    std::set<std::string> ids;
    for (const auto& e : s.script().examines) {
        CHECK(ids.insert(e.id).second);
        CHECK(!e.prompt.empty());
        if (e.lines.empty()) CHECK(e.id == "box" || !e.card.empty());  // he works at the one and reads the other
    }
    for (const auto& e : s.script().examines)
        if (e.id != "letter") s.examine(e.id);
    CHECK(s.stage() == Stage::Searching);
    s.examine("letter");
    CHECK(s.stage() == Stage::Reasoning);
    const auto fill = [&](int name, int who) {
        while (s.selected(0) != name) s.cycle(0, 1);
        while (s.selected(1) != who) s.cycle(1, 1);
        return s.attempt();
    };
    CHECK(!fill(0, 2).solved && !fill(1, 0).solved);
    CHECK(s.script().finding.gaps[0].options[1] == "Walter" && s.script().finding.gaps[1].options[2] == "my mother");
    CHECK(fill(1, 2).solved && s.stage() == Stage::Solved);
    for (const char* id : {"no-bed", "no-sampler", "no-marks", "no-box", "no-letter", "wrong-order", "wrong-lid", "outside"}) CHECK(s.script().asides.count(id) == 1);
    // Her name is said once, outside the window, and nowhere before it.
    const auto named = [](const std::vector<Line>& lines) {
        return std::any_of(lines.begin(), lines.end(), [](const Line& l) { return l.text.find("Nancy") != std::string::npos; });
    };
    CHECK(named(s.script().asides.at("outside")));
    for (const SceneScript* before : {&officeScript(), &dinerScript(), &gatehouseScript(), &wellhouseScript(), &postScript(), &schoolScript(), &meetingScript()}) {
        for (const auto& e : before->examines) CHECK(!named(e.lines) && e.fact.find("Nancy") == std::string::npos);
        for (const auto& a : before->asides) CHECK(!named(a.second));
    }
}

static void theTellingHasThreeWaysOut() {
    Story s(tellingScript());
    CHECK(s.stage() == Stage::Searching);
    s.examine("box");
    CHECK(s.stage() == Stage::Reasoning);
    const FindingDef& f = s.script().finding;
    CHECK(f.gaps.size() == 1 && f.gaps[0].options.size() == 4);
    for (int k = 0; k < 4; ++k) {  // only the name he heard in the rain
        while (s.selected(0) != k) s.cycle(0, 1);
        CHECK((f.gaps[0].options[static_cast<size_t>(k)] == "Nancy") == (k == 1));
        if (k != 1) CHECK(!s.attempt().solved);
    }
    while (s.selected(0) != 1) s.cycle(0, 1);
    CHECK(s.attempt().solved && s.stage() == Stage::Solved);
    const auto& asides = s.script().asides;
    for (const char* id : {"hired", "remember", "worked-out", "helen", "helen-tell", "helen-lie", "edith", "edith-tell", "edith-lie", "echo-wellhouse", "echo-post", "echo-school", "echo-meeting", "nancy", "voice", "pleading",
                           "no-down", "no-box", "no-name", "no-coat", "no-stair"})
        CHECK(asides.count(id) == 1 && !asides.at(id).empty() && !asides.at(id).front().text.empty());
    // It starts on his story, and only he can finish the sentence: the first thing he said in the whole game.
    const std::string began = asides.at("voice").front().text + " " + asides.at("told").front().text;
    CHECK(officeScript().arrival.front().text == began);
    // Each way out has its own words, and a place to say them in.
    for (const char* id : {"told", "old-case", "dad"}) CHECK(toldScript().asides.count(id) == 1);
    for (const char* id : {"lorraine", "what-was-she-like", "her-name-first", "she-tells-him"}) CHECK(keptScript().asides.count(id) == 1);
    for (const char* id : {"got-out", "oh", "breakfast"}) CHECK(falseScript().asides.count(id) == 1);
    CHECK(!toldScript().place.empty() && !keptScript().place.empty() && falseScript().place.empty());
}

static void theDinerIsWellFormed() {
    Story s(dinerScript());
    std::set<std::string> ids;
    for (const auto& e : s.script().examines) {
        CHECK(ids.insert(e.id).second);
        CHECK(!e.lines.empty() && !e.prompt.empty());
    }
    CHECK(!s.script().talk.empty() && !s.script().arrival.empty() && !s.script().notYet.empty());
    std::vector<std::string> cues;
    for (const auto& l : s.script().talk)
        if (!l.cue.empty()) cues.push_back(l.cue);
    CHECK((cues == std::vector<std::string>{"pour", "laugh", "quiet"}));  // what the room does, and in which order
}

static void theDinerIsMissingFour() {
    Story s(dinerScript());
    const FindingDef& f = s.script().finding;
    CHECK(f.gaps.size() == 2 && f.text.size() == 3);
    for (const auto& id : f.needs) CHECK(s.find(id) && !s.find(id)->fact.empty());
    CHECK(f.gaps[0].options[static_cast<size_t>(f.gaps[0].correct)] == "four");
    CHECK(f.gaps[1].options[static_cast<size_t>(f.gaps[1].correct)] == "don't know it");
    gather(s);
    CHECK(s.stage() == Stage::Reasoning);
    int right = 0;
    for (int a = 0; a < 3; ++a)
        for (int b = 0; b < 3; ++b) {
            Story t(dinerScript());
            gather(t);
            while (t.selected(0) != a) t.cycle(0, 1);
            while (t.selected(1) != b) t.cycle(1, 1);
            const Attempt tried = t.attempt();
            right += tried.solved;
            CHECK(!tried.lines.empty());
            CHECK(t.stage() == (tried.solved ? Stage::Solved : Stage::Reasoning));
        }
    CHECK(right == 1);
}

static void theGatehouseIsWellFormed() {
    Story s(gatehouseScript());
    std::set<std::string> ids;
    size_t facts = 0;
    for (const auto& e : s.script().examines) {
        CHECK(ids.insert(e.id).second);
        CHECK(!e.lines.empty() && !e.prompt.empty());
        CHECK(!s.examine(e.id).empty());
        facts += !e.fact.empty();
    }
    CHECK(s.notes().size() == facts && facts > 0);
    CHECK(s.stage() == Stage::Searching && s.findingState() == FindingState::Hidden);
    CHECK(s.script().call.choices.empty());  // she does the talking
    CHECK(!s.script().call.opening.empty() && !s.script().call.closing.empty() && !s.script().notYet.empty());
}

static void theStairKeyMovedUpOne() {
    const auto& card = keyCard();
    CHECK(card.size() == 6);
    CHECK(card[3] == "Foot stair");  // what the card says: hook 4
    CHECK(stairHook() == 3);         // where it is, with the crane key gone
}

static void theSentenceOpensOnlyWithEveryFact() {
    Story s(wellhouseScript());
    const auto& needs = s.script().finding.needs;
    for (size_t i = 0; i < needs.size(); ++i) {
        CHECK(s.stage() == Stage::Searching);
        CHECK(s.findingState() == FindingState::Hidden);
        s.examine(needs[i]);
    }
    CHECK(s.stage() == Stage::Reasoning);
    CHECK(s.findingState() == FindingState::Open);
}

static void lookingTwiceNotesOnce() {
    Story s(wellhouseScript());
    CHECK(!s.examine("sandal").empty());
    CHECK(!s.examine("sandal").empty());
    CHECK(s.notes().size() == 1);
    CHECK(s.examine("no such thing").empty());
}

static void everyWrongSentenceIsRefusedAndTheRightOneIsNot() {
    int solved = 0;
    for (int a = 0; a < 3; ++a)
        for (int b = 0; b < 2; ++b)
            for (int c = 0; c < 2; ++c) {
                Story s(wellhouseScript());
                gather(s);
                CHECK(!s.attempt().solved);  // nothing chosen yet
                answer(s, a, b, c);
                const Attempt t = s.attempt();
                CHECK(!t.lines.empty());
                if (t.solved) {
                    ++solved;
                    CHECK(a == 2 && b == 1 && c == 1);
                    CHECK(s.stage() == Stage::Solved);
                } else {
                    CHECK(s.stage() == Stage::Reasoning);
                }
            }
    CHECK(solved == 1);
}

static void cyclingGoesBothWays() {
    Story s(wellhouseScript());
    s.cycle(0, 1);
    CHECK(s.selected(0) == -1);  // closed until the facts are in
    gather(s);
    s.cycle(0, -1);
    CHECK(s.selected(0) == 2);
    s.cycle(0, 1);
    CHECK(s.selected(0) == 0);
    s.cycle(7, 1);
}

static void whatIsToldIsLost() {
    for (int choice = 0; choice < 2; ++choice) {
        Story s(wellhouseScript());
        gather(s);
        answer(s, 2, 1, 1);
        CHECK(!s.leave());
        s.attempt();
        CHECK(!s.leave());
        s.ring();
        CHECK(s.stage() == Stage::Ringing);
        s.pickUp();
        const CallChoice& c = s.choose(choice);
        CHECK(s.findingState() == (c.reports ? FindingState::Told : FindingState::Solved));
        CHECK(s.leave());
        CHECK(s.stage() == Stage::Left);
    }
}

// Somebody once stood at the diner's door with every question asked, he thought, and nothing would tell him which was
// left. So for every clue a sentence rests on there is a line that says where to look.
static void whatIsMissingHasAName() {
    for (const SceneScript* s : {&dinerScript(), &wellhouseScript(), &postScript()})
        for (const auto& need : s->finding.needs) CHECK(s->asides.count("no-" + need) == 1);
    // At the school every clue is something to ask Pask, and his silences are what asks for it.
    for (const char* id : {"no-card", "no-daybook", "no-name"}) CHECK(schoolScript().asides.count(id) == 1);
    CHECK(!dinerScript().addUp.empty());
}

static void everyRecordingHasItsOwnName() {
    std::map<std::string, std::string> had;
    for (const SceneScript* s : allScripts())
        for (const Line& l : spokenLines(*s)) {
            const auto [at, fresh] = had.insert({voiceName(l), l.text});
            CHECK(fresh || at->second == l.text);
        }
    CHECK(voiceName({Voice::Helen, "..."}).empty());
    CHECK(voiceName({Voice::Walt, "Stone cold."}) != voiceName({Voice::Walt, "Stone cold!"}));
    CHECK(voiceName({Voice::Walt, "Stone cold."}) != voiceName({Voice::Narration, "Stone cold."}));
}

int main() {
    everyRecordingHasItsOwnName();
    theScriptIsWellFormed();
    theOfficeIsWellFormed();
    theDinerIsWellFormed();
    thePostOfficeAddsUp();
    onlyTheWatchSaysSheIsDead();
    theBookIsAllItTakes();
    theHalePlaceIsHis();
    theTellingHasThreeWaysOut();
    theDinerIsMissingFour();
    whatIsMissingHasAName();
    theGatehouseIsWellFormed();
    theStairKeyMovedUpOne();
    theSentenceOpensOnlyWithEveryFact();
    lookingTwiceNotesOnce();
    everyWrongSentenceIsRefusedAndTheRightOneIsNot();
    cyclingGoesBothWays();
    whatIsToldIsLost();
    std::printf(failures ? "%d checks failed\n" : "all story tests passed\n", failures);
    return failures ? 1 : 0;
}
