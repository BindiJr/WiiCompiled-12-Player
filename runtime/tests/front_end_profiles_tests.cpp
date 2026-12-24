// The name tags' file and its rules (front_end_profiles.cpp; doc 115 section 7): a rename keeps the id, the picks and the
// controllers; a delete retires the id and can be taken back; a change cut off between its two files finishes at the next
// start.
#include "../src/front_end_profiles.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fp = front_end_profiles;
namespace fs = std::filesystem;
namespace {
int g_failed = 0;
void Check(bool ok, const char* what, int line) {
    if (ok) return;
    ++g_failed;
    std::printf("FAILED line %d: %s\n", line, what);
}
#define CHECK(x) Check((x), #x, __LINE__)

const fs::path kDir = fs::temp_directory_path() / "mkw-front-end-profiles-tests";
const fs::path kTags = kDir / "name-tags.txt", kIds = kDir / "name-tags-ids.txt";
std::string Read(const fs::path& f) {
    std::ifstream in(f, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}
void Put(const fs::path& f, const std::string& text) { std::ofstream(f, std::ios::binary | std::ios::trunc) << text; }
void Fresh() {
    std::error_code ec;
    fs::remove_all(kDir, ec);
    fs::create_directories(kDir, ec);
    fp::Load(kTags);
}
void Three() {
    Fresh();
    fp::Add("Alex");
    fp::Add("Riley");
    fp::Add("Toni");
    fp::SetPicks("Riley", {true, 7, 3, 0, -1});
    fp::SetLast("serial 1", "Riley");
    fp::SetLast("serial 2", "Toni");
    CHECK(fp::Save());
}
bool Riley(const char* name, const std::string& id) { // (Riley's things, under this name)
    const int i = fp::IndexOf(name);
    if (i < 0) return false;
    const fp::Tag& t = fp::All()[static_cast<size_t>(i)];
    return t.name == name && t.id == id && t.picks.any && t.picks.card == 7 && t.picks.slot == 3 && t.picks.drift == 0;
}

void RenameRules() {
    Three();
    const std::string id = fp::IdOf("Riley");
    CHECK(id.size() == 16);
    CHECK(fp::Rename("Riley", "") == fp::Change::Empty);
    CHECK(fp::Rename("Riley", "   ") == fp::Change::Empty);
    CHECK(fp::Rename("Riley", "alex") == fp::Change::Taken); // (whatever the case)
    CHECK(fp::Rename("Nobody", "Sam") == fp::Change::None);
    CHECK(Riley("Riley", id));
    CHECK(fp::Rename("Riley", "Aaron") == fp::Change::Ok);
    CHECK(Riley("Aaron", id) && fp::IndexOf("Riley") < 0 && fp::All()[0].name == "Aaron"); // (A to Z again)
    CHECK(fp::LastOf("serial 1") == "Aaron" && fp::LastOf("serial 2") == "Toni");
    fp::Load(kTags);
    CHECK(Riley("Aaron", id) && fp::All().size() == 3 && fp::LastOf("serial 1") == "Aaron");
    CHECK(fp::Rename("Aaron", "aARON") == fp::Change::Ok); // (only its capitals)
    fp::Load(kTags);
    CHECK(Riley("aARON", id));
    // The old name is free, and starts fresh.
    CHECK(fp::Add("Riley") && fp::IdOf("Riley") != id && fp::Save());
    fp::Load(kTags);
    CHECK(Riley("aARON", id) && fp::IdOf("Riley") != id && fp::All().size() == 4);
}
void DeleteRules() {
    Three();
    const std::string id = fp::IdOf("Riley");
    CHECK(fp::AllDeleted().empty());
    CHECK(fp::Delete("Nobody") == fp::Change::None);
    CHECK(fp::Delete("riley") == fp::Change::Ok);
    CHECK(fp::IndexOf("Riley") < 0 && fp::LastOf("serial 1").empty());
    fp::Load(kTags);
    CHECK(fp::IndexOf("Riley") < 0 && fp::All().size() == 2);
    CHECK(fp::AllDeleted().size() == 1 && fp::AllDeleted()[0].id == id && fp::AllDeleted()[0].name == "Riley");
    CHECK(fp::Restore("0123456789abcdef") == fp::Change::None);
    // A new Riley is someone else, and the old one can't come back on top of them.
    CHECK(fp::Add("Riley") && fp::Save());
    const std::string other = fp::IdOf("Riley");
    CHECK(other != id);
    CHECK(fp::Restore(id) == fp::Change::Taken);
    CHECK(fp::Rename("Riley", "Riley B") == fp::Change::Ok);
    CHECK(fp::Restore(id) == fp::Change::Ok);
    CHECK(Riley("Riley", id) && fp::IdOf("Riley B") == other && fp::AllDeleted().empty());
    fp::Load(kTags);
    CHECK(Riley("Riley", id) && fp::IdOf("Riley B") == other && fp::AllDeleted().empty());
}
// Every moment a change can be cut off at: the files as they were, the ids file alone written, both written, all done.
// `after` is what must be there however far it got past the first file.
template <class C, class A>
void CutOff(C&& change, A&& after) {
    const std::string tags = Read(kTags), ids = Read(kIds);
    CHECK(change() == fp::Change::Ok);
    after();
    const std::string tagsDone = Read(kTags), idsDone = Read(kIds);
    // The marked ids file is the first thing written: caught by letting the tags file's own write fail.
    Put(kTags, tags);
    Put(kIds, ids);
    fp::Load(kTags);
    fs::create_directory(kTags.string() + ".new");
    CHECK(change() == fp::Change::NotSaved);
    CHECK(Read(kTags) == tags);
    fs::remove(kTags.string() + ".new");
    fp::Load(kTags); // (it was put back)
    const std::string idsBack = Read(kIds);
    CHECK(idsBack.find('+') == std::string::npos);
    Put(kIds, ids);
    fp::Load(kTags);
    CHECK(change() == fp::Change::Ok);
    after();
    CHECK(Read(kTags) == tagsDone && Read(kIds) == idsDone);
}
void Interrupted() {
    Three();
    const std::string id = fp::IdOf("Riley"), row = "id\t" + id + "\tRiley\n";
    const auto with = [&](std::string text, const std::string& to) {
        const size_t at = text.find(row);
        CHECK(at != std::string::npos);
        return text.replace(at, row.size(), to);
    };
    const std::string tags = Read(kTags), ids = Read(kIds);
    // A rename: the ids written, the tags not.
    const std::string renamed = with(ids, "id\t" + id + "\tSam\tRiley\n");
    Put(kIds, renamed);
    fp::Load(kTags);
    CHECK(Riley("Sam", id) && fp::IndexOf("Riley") < 0 && fp::All().size() == 3 && fp::LastOf("serial 1") == "Sam");
    CHECK(Read(kIds) == with(ids, "id\t" + id + "\tSam\n"));
    // Both written, the mark still there.
    const std::string tagsAfter = Read(kTags);
    Put(kIds, renamed);
    fp::Load(kTags);
    CHECK(Riley("Sam", id) && fp::All().size() == 3 && Read(kTags) == tagsAfter);
    // A delete: the ids written, the tags not; then both.
    const std::string gone = with(ids, "gone\t" + id + "\tRiley\tRiley\t7\t3\t0\t-1\n");
    Put(kTags, tags);
    Put(kIds, gone);
    fp::Load(kTags);
    CHECK(fp::IndexOf("Riley") < 0 && fp::All().size() == 2 && fp::AllDeleted().size() == 1 && fp::LastOf("serial 1").empty());
    Put(kIds, gone);
    fp::Load(kTags);
    CHECK(fp::IndexOf("Riley") < 0 && fp::All().size() == 2 && fp::AllDeleted().size() == 1);
    // Brought back: the ids written, the tags not.
    Put(kIds, with(ids, "id\t" + id + "\tRiley\t+\t7\t3\t0\t-1\n"));
    fp::Load(kTags);
    CHECK(Riley("Riley", id) && fp::All().size() == 3 && fp::AllDeleted().empty());
    CHECK(Read(kIds) == ids);
    // Writes that fail, and what every change leaves.
    Three();
    CutOff([] { return fp::Rename("Riley", "Sam"); }, [&] { CHECK(fp::IndexOf("Sam") >= 0 && fp::IndexOf("Riley") < 0); });
    Three();
    CutOff([] { return fp::Delete("Riley"); }, [&] { CHECK(fp::IndexOf("Riley") < 0 && fp::AllDeleted().size() == 1); });
    CutOff([] { return fp::AllDeleted().empty() ? fp::Change::None : fp::Restore(fp::AllDeleted()[0].id); },
           [&] { CHECK(fp::IndexOf("Riley") >= 0 && fp::AllDeleted().empty()); });
}
void OldFiles() {
    // From before ids; from before this screen (no marks, "gone" by hand).
    Fresh();
    Put(kTags, "tags\t1\ntag\tAlex\t-1\t0\t1\t-1\ntag\tRiley\t7\t3\t0\t-1\npad\tserial 1\tRiley\n");
    fp::Load(kTags);
    const std::string id = fp::IdOf("Riley");
    CHECK(Riley("Riley", id) && id.size() == 16);
    fp::Load(kTags);
    CHECK(fp::IdOf("Riley") == id);
    Put(kIds, "ids\t1\nid\t" + id + "\tRiley\ngone\t0123456789abcdef\tAlex\n");
    fp::Load(kTags);
    CHECK(fp::All().size() == 2 && fp::IdOf("Alex") != "0123456789abcdef"); // (a tag of that name stays)
    // An ids file that doesn't read: nothing is changed, nothing written.
    const std::string bad = "ids\t1\nid\t" + id + "\tRiley\nid\tzz";
    Put(kIds, bad);
    fp::Load(kTags);
    const std::string tags = Read(kTags);
    CHECK(fp::Rename("Riley", "Sam") == fp::Change::NotSaved && fp::Delete("Riley") == fp::Change::NotSaved);
    CHECK(fp::IndexOf("Riley") >= 0 && Read(kTags) == tags && Read(kIds) == bad);
}
} // namespace

int main() {
    RenameRules();
    DeleteRules();
    Interrupted();
    OldFiles();
    std::error_code ec;
    fs::remove_all(kDir, ec);
    std::printf(g_failed == 0 ? "front_end_profiles: all passed\n" : "front_end_profiles: %d FAILED\n", g_failed);
    return g_failed != 0;
}
