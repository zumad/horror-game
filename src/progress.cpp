#include "progress.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <system_error>

#include "story.h"

namespace {
const char* const kHeader = "what-the-water-was-told 1";
constexpr size_t kLongest = 400, kMost = 40;  // no page has this much on it

// A line of the file is a word, a space, and everything after that.
std::string oneLine(std::string s) {
    std::replace_if(s.begin(), s.end(), [](unsigned char c) { return c < 32; }, ' ');
    return s;
}
}  // namespace

Page turned(const Story& story) {
    const FindingDef& f = story.script().finding;
    Page p{story.script().book, story.notes(), "", story.findingState() == FindingState::Told};
    if (f.carried) return p;  // what he came in with stands on the page it is from
    if (story.findingState() == FindingState::Solved) p.sentence = inFull(f);
    if (p.told && !f.fades.empty()) p.sentence = inFull(f).substr(0, inFull(f).find(" " + f.fades));
    return p;
}

Progress Progress::load(const std::filesystem::path& path) {
    std::ifstream f(path, std::ios::binary);
    std::string row;
    const auto next = [&] {
        if (!std::getline(f, row)) return false;
        while (!row.empty() && row.back() == '\r') row.pop_back();
        return true;
    };
    if (!next() || row != kHeader) return {};
    Progress p;
    Page* page = nullptr;
    bool whole = false;
    while (next()) {
        const size_t gap = std::min(row.find(' '), row.size());
        const std::string key = row.substr(0, gap), value = row.substr(std::min(gap + 1, row.size()), kLongest);
        const long number = std::strtol(value.c_str(), nullptr, 10);
        if (key == "scene") p.scene = static_cast<int>(std::clamp(number, 0L, static_cast<long>(kScenes - 1)));
        if (key == "over") p.over = number != 0;
        if (key == "endings") p.endings = static_cast<unsigned>(number) & 7u;
        if (key == "page") page = number >= 1 && number <= kScenes ? &p.pages[static_cast<size_t>(number - 1)] : nullptr;
        if (key == "title" && page) page->title = value;
        if (key == "note" && page && page->notes.size() < kMost) page->notes.push_back(value);
        if (key == "sentence" && page) page->sentence = value;
        if (key == "told" && page) page->told = number != 0;
        if (key == "end") whole = true;
    }
    return whole ? p : Progress{};
}

bool Progress::save(const std::filesystem::path& path) const {
    std::filesystem::path fresh = path;
    fresh += ".new";
    {
        std::ofstream f(fresh, std::ios::binary | std::ios::trunc);
        f << kHeader << "\nscene " << scene << "\nover " << over << "\nendings " << endings << "\n";
        for (size_t k = 0; k < pages.size(); ++k) {
            const Page& p = pages[k];
            if (p.title.empty() && p.notes.empty() && !p.told) continue;
            f << "page " << k + 1 << "\ntitle " << oneLine(p.title) << "\ntold " << p.told << "\n";
            for (const std::string& n : p.notes) f << "note " << oneLine(n) << "\n";
            if (!p.sentence.empty()) f << "sentence " << oneLine(p.sentence) << "\n";
        }
        f << "end\n";
        f.flush();
        if (!f) return false;
    }
    std::error_code failed;
    std::filesystem::rename(fresh, path, failed);
    return !failed;
}
