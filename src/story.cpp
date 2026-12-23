#include "story.h"

#include <algorithm>
#include <cassert>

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
    if (seen_.insert(id).second && !def->fact.empty()) notes_.push_back(def->fact);

    if (stage_ == Stage::Searching) {
        const auto& needs = script_->finding.needs;
        if (!needs.empty() && std::all_of(needs.begin(), needs.end(), [&](const std::string& n) { return examined(n); })) {
            stage_ = script_->finding.carried ? Stage::Solved : Stage::Reasoning;
            if (!script_->finding.carried) finding_ = FindingState::Open;
        }
    }
    return def->lines;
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
