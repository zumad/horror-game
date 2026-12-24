#include "story.h"

#include <algorithm>
#include <cassert>
#include <cctype>
#include <cstdint>
#include <cstdio>

std::string voiceName(const Line& line) {
    if (std::none_of(line.text.begin(), line.text.end(), [](unsigned char c) { return std::isalnum(c); })) return "";
    const char* who[] = {"vo", "walt", "helen", "dot", "earl", "harry", "howard", "boy", "girl", "edith", "girl", "walt", "lorraine", "child"};  // Nancy is the girl by the window; what the well gives back to Walt is his own
    uint32_t hash = 2166136261u;  // FNV-1a
    for (unsigned char c : line.text) hash = (hash ^ c) * 16777619u;
    std::string name = who[static_cast<size_t>(line.who)];
    int words = 0;
    bool gap = true;
    for (unsigned char c : line.text) {  // the first few words, for whoever has to find the file
        if (c == '\'') continue;
        if (!std::isalnum(c)) gap = true;
        else {
            if (gap && ++words > 4) break;
            if (gap) name += '-';
            gap = false;
            name += static_cast<char>(std::tolower(c));
        }
    }
    char tail[12];
    std::snprintf(tail, sizeof tail, "-%08x", static_cast<unsigned>(hash));
    return name + tail;
}

std::string inFull(const FindingDef& f) {
    std::string s;
    for (size_t k = 0; k < f.text.size(); ++k) {
        s += f.text[k];
        if (k < f.gaps.size()) s += f.gaps[k].options[static_cast<size_t>(f.gaps[k].correct)];
    }
    return s;
}

const std::vector<const SceneScript*>& allScripts() {
    static const std::vector<const SceneScript*> all = {&officeScript(), &dinerScript(), &gatehouseScript(), &wellhouseScript(), &postScript(), &schoolScript(), &meetingScript(), &haleScript(), &tellingScript()};
    return all;
}

std::vector<Line> spokenLines(const SceneScript& s) {
    std::vector<Line> all;
    std::set<std::string> had;
    const auto add = [&](const std::vector<Line>& lines) {
        for (const Line& l : lines)
            if (const std::string name = voiceName(l); !name.empty() && had.insert(name).second) all.push_back(l);
    };
    add(s.arrival);
    add(s.talk);
    for (const ExamineDef& e : s.examines) add(e.lines);
    for (const auto& a : s.asides) add(a.second);
    for (const Gap& g : s.finding.gaps) add({{Voice::Walt, g.objection}});
    add(s.finding.onSolved);
    add(s.call.opening);
    for (const CallChoice& c : s.call.choices) add(c.lines);
    add(s.call.closing);
    add(s.stairFlooded);
    add(s.leaving);
    add(s.notYet);
    add(s.addUp);
    return all;
}

Story::Story(const SceneScript& script)
    : script_(&script), finding_(script.finding.carried ? FindingState::Solved : FindingState::Hidden), selected_(script.finding.gaps.size(), -1) {}

const ExamineDef* Story::find(const std::string& id) const {
    for (const ExamineDef& e : script_->examines)
        if (e.id == id) return &e;
    return nullptr;
}

std::vector<Line> Story::examine(const std::string& id) {
    const ExamineDef* def = find(id);
    if (!def) return {};
    const bool first = seen_.insert(id).second;
    if (first && !def->fact.empty()) notes_.push_back(def->fact);

    if (stage_ == Stage::Searching) {
        const auto& needs = script_->finding.needs;
        if (!needs.empty() && std::all_of(needs.begin(), needs.end(), [&](const std::string& n) { return examined(n); })) {
            stage_ = script_->finding.carried ? Stage::Solved : Stage::Reasoning;
            if (!script_->finding.carried) finding_ = FindingState::Open;
        }
    }
    return first || (def->card.empty() && !def->once) ? def->lines : std::vector<Line>{};
}

void Story::cycle(int gap, int direction) {
    if (finding_ != FindingState::Open) return;
    if (gap < 0 || gap >= static_cast<int>(selected_.size())) return;
    const int n = static_cast<int>(script_->finding.gaps[gap].options.size());
    int& s = selected_[gap];
    if (s < 0)
        s = direction > 0 ? 0 : n - 1;
    else
        s = (s + direction % n + n) % n;
}

bool Story::complete() const {
    return std::none_of(selected_.begin(), selected_.end(), [](int s) { return s < 0; });
}

Attempt Story::attempt() {
    if (finding_ != FindingState::Open || !complete()) return {};
    for (size_t i = 0; i < selected_.size(); ++i) {
        const Gap& gap = script_->finding.gaps[i];
        if (selected_[i] != gap.correct) return {false, {{Voice::Walt, gap.objection}}};
    }
    finding_ = FindingState::Solved;
    stage_ = Stage::Solved;
    return {true, script_->finding.onSolved};
}

void Story::ring() {
    if (stage_ == Stage::Solved) stage_ = Stage::Ringing;
}

const std::vector<Line>& Story::pickUp() {
    assert(stage_ == Stage::Ringing);
    stage_ = Stage::OnCall;
    return script_->call.opening;
}

const CallChoice& Story::choose(int choice) {
    assert(stage_ == Stage::OnCall);
    const CallChoice& c = script_->call.choices.at(choice);
    if (c.reports) finding_ = FindingState::Told;
    stage_ = Stage::Called;
    return c;
}

bool Story::leave() {
    if (stage_ != Stage::Called) return false;
    stage_ = Stage::Left;
    return true;
}
