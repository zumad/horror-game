// The rules of the story, with no graphics in sight. The game asks this class what
// Walt says, what is written in the notebook and what the well has been told.
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>

enum class Voice { Narration, Walt, Helen, Dot, Earl, Harry, Howard, Boy, Girl, Edith, Nancy, Echo, Lorraine, Child };

struct Line {
    Voice who;
    std::string text;
    float pause = 0;       // seconds of nothing before it
    std::string cue = {};  // something that happens in the room as it is said
    float loud = 1;        // less, when it comes from a long way down
};

// What the recording of a line is called. It is made from the words, so a line that is reworded
// goes back to being a subtitle until somebody records it again. Empty when there is nothing to say.
std::string voiceName(const Line& line);

// Something Walt can look at. The first look records its fact in the notebook.
struct ExamineDef {
    std::string id;
    std::string prompt;
    std::vector<Line> lines;  // may be empty when there is a card to read, or once is set
    std::string fact;  // notebook entry, empty when there is none
    std::string card;  // close-up drawing to show with it, empty when there is none
    bool once = false;  // there is something to do or to read there, and he has nothing to add the second time
};

struct Gap {
    std::vector<std::string> options;
    int correct;
    std::string objection;  // what Walt says when this gap is wrong
};

// One sentence with gaps: text[0] gap[0] text[1] gap[1] ... text[n]
struct FindingDef {
    std::string id;
    std::vector<std::string> text;
    std::vector<Gap> gaps;
    std::vector<std::string> needs;  // ids of the ExamineDefs whose facts it rests on
    std::vector<Line> onSolved;
    std::string fades = {};  // the word where it starts to fade once it is told, empty when all of it goes
    bool carried = false;    // he came in with it: there is nothing to fill in, only somebody to tell
};

std::string inFull(const FindingDef& finding);  // with every gap filled in, as it has to be

struct CallChoice {
    std::string label;
    std::vector<Line> lines;
    bool reports;  // true: the finding is told, and fades
    std::string note = {};  // what he writes down of it when he has hung up
};

struct CallDef {
    std::vector<Line> opening;
    std::vector<CallChoice> choices;
    std::vector<Line> closing;  // after the last answer, empty when that ends it
    std::string note = {};      // what Walt writes down when he has hung up, whatever was said
};

struct SceneScript {
    std::string place, time;
    std::string book;  // what is written at the top of the notebook page
    std::vector<Line> arrival;
    std::vector<Line> talk;  // a conversation he sits down to
    std::vector<ExamineDef> examines;
    std::map<std::string, std::vector<Line>> asides;  // what comes to him on the way
    FindingDef finding;
    CallDef call;
    std::vector<Line> stairFlooded;
    std::vector<Line> leaving;
    std::vector<Line> notYet;  // trying to leave before the call, when no aside "no-<id>" names what he has missed
    std::vector<Line> addUp = {{Voice::Narration, "I had it all in the notebook. I just hadn't added it up."}};
};

// Every line that can be spoken in a scene, once each.
std::vector<Line> spokenLines(const SceneScript& script);

const SceneScript& officeScript();
const SceneScript& dinerScript();
const SceneScript& gatehouseScript();
const SceneScript& wellhouseScript();
const SceneScript& postScript();
const SceneScript& schoolScript();
const SceneScript& meetingScript();
const SceneScript& haleScript();
const SceneScript& tellingScript();
const SceneScript& toldScript();   // and where it leaves him
const SceneScript& keptScript();
const SceneScript& falseScript();
const std::vector<const SceneScript*>& allScripts();  // in the order they are played

// The card beside the key board, as it was typed. Since then the crane key has been thrown
// away and every key after it moved up one hook.
const std::vector<std::string>& keyCard();
int stairHook();  // where the key to the foot stair hangs now, counting from 1

// What Peg set the cash drawer to: heads per house, in the order she walks it.
const std::vector<int>& drawerNumber();

enum class Stage {
    Searching,  // looking for facts
    Reasoning,  // every needed fact is found, the sentence can be completed
    Solved,     // the laugh, and then a silence
    Ringing,    // the telephone outside
    OnCall,
    Called,     // free to walk up to Main Street
    Left,
};

enum class FindingState { Hidden, Open, Solved, Told };

struct Attempt {
    bool solved = false;
    std::vector<Line> lines;
};

class Story {
public:
    explicit Story(const SceneScript& script);

    const SceneScript& script() const { return *script_; }
    Stage stage() const { return stage_; }

    const ExamineDef* find(const std::string& id) const;
    // Returns what is said. Looking twice repeats the lines but not the note. What is on a card, or marked
    // once, speaks for itself the second time.
    std::vector<Line> examine(const std::string& id);
    void note(const std::string& text) { notes_.push_back(text); }
    bool examined(const std::string& id) const { return seen_.count(id) > 0; }

    const std::vector<std::string>& notes() const { return notes_; }

    FindingState findingState() const { return finding_; }
    int selected(int gap) const { return selected_[gap]; }  // -1 while empty
    void cycle(int gap, int direction);
    bool complete() const;
    Attempt attempt();

    void ring();  // Solved -> Ringing
    const std::vector<Line>& pickUp();  // Ringing -> OnCall
    const CallChoice& choose(int choice);  // OnCall -> Called
    bool leave();  // Called -> Left, false before the call

private:
    const SceneScript* script_;
    Stage stage_ = Stage::Searching;
    FindingState finding_ = FindingState::Hidden;
    std::set<std::string> seen_;
    std::vector<std::string> notes_;
    std::vector<int> selected_;
};
