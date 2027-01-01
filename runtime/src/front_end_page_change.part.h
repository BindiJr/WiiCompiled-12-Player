// Part of front_end_page.cpp: the page change, a row at a time (page_change.h has the numbers and which row an item is in;
// docs/8-player/108). MKW_FRONT_END_PAGE_ROWS=0: the whole page slides as one (StepAnims' kAnimPageOut, kAnimPageIn).
// Only one page's items show at a time, as the original's: the old page's go, then the new one's come. Join and Rules are
// one page element: while Join goes out nothing of Rules is drawn into it, and the other way round (PageHeld).
bool PageRows() {
    static const bool s_on = [] {
        const char* v = EnvSwitches::Get("MKW_FRONT_END_PAGE_ROWS");
        return v == nullptr || v[0] != '0';
    }();
    return s_on;
}
struct PageChange {
    enum Phase { kNone, kOut, kIn } phase = kNone;
    int from = -1, to = -1; // the views: front_end::Screen(), kRulesView
    bool back = false;
    float at = 0;                         // NowFrames() the phase began
    float last = page_change::kLastDelay; // the last row's delay
    int rows[2] = {};                     // (for the log: out, in)
    float began = 0, longest = 0;         // (and the longest time between two drawn frames)
};
PageChange g_change;
constexpr int kRulesView = 9;
int ViewNow() { return front_end::Screen() == 0 && front_end::RulesOpen() ? kRulesView : static_cast<int>(front_end::Screen()); }
const char* ContainerOf(int view) {
    static const char* const kIds[13] = {"lobby", "chars", "courses", "panels", "panels", "twist", "ctable", "ctable", "twist", "lobby", "address", "globe", "homes"};
    return kIds[view % 13];
}
bool SameContainer(int a, int b) { return std::strcmp(ContainerOf(a), ContainerOf(b)) == 0; }
// The old page is still going out of the element the new one is drawn in: the new one waits.
bool PageHeld() { return PageRows() && g_change.phase == PageChange::kOut && SameContainer(g_change.from, g_change.to); }
int PageOrder(int screen);

// The page's items: its element's children, and those of the layers that only hold others.
bool IsLayer(Rml::Element* e) { return e->IsClassSet("stack") || e->GetId() == "agrid" || e->GetId() == "cgrid"; }
template <class F> void ForItems(Rml::Element* of, bool hidden, const F& f) {
    if (of == nullptr) return;
    for (int i = 0; i < of->GetNumChildren(); ++i) {
        Rml::Element* e = of->GetChild(i);
        if (!hidden && !e->IsVisible()) continue;
        if (IsLayer(e)) ForItems(e, hidden, f);
        else f(e);
    }
}
template <class F> void ForDocs(const F& f) {
    Rml::ElementDocument* const main = g_doc;
    for (Rml::ElementDocument* doc : {main, g_doc2}) {
        if (doc == nullptr) continue;
        g_doc = doc;
        f();
    }
    g_doc = main;
}
void RestItems(int view) { // every item back in its place
    ForDocs([&] {
        ForItems(Find(ContainerOf(view)), true, [](Rml::Element* e) {
            if (!e->HasAttribute("data-slid")) return;
            e->RemoveAttribute("data-slid");
            const std::string own = e->GetAttribute<Rml::String>("data-transform", "");
            if (own.empty()) e->RemoveProperty("transform");
            else e->SetProperty("transform", own);
        });
    });
}
// The items of `view` where they are `frames` into its way out or in. Returns the last row's delay.
float SlideItems(int view, float frames, bool in, int& most) {
    std::vector<Rml::Element*> items;
    std::vector<page_change::Box> boxes;
    const float dp = Dp();
    std::vector<Rml::Element*> hidden; // (one shown this frame counts as shown from the next: it waits off the side too)
    ForItems(Find(ContainerOf(view)), true, [&](Rml::Element* e) {
        if (!e->IsVisible(true)) return hidden.push_back(e);
        const Rml::Vector2f at = e->GetAbsoluteOffset(Rml::BoxArea::Border), size = e->GetBox().GetSize(Rml::BoxArea::Border);
        const float k = e->IsClassSet("jb") ? static_cast<float>(front_end::g_join.box) / 426.3f : 1.0f; // (Join's boxes: laid out large, drawn small)
        items.push_back(e);
        boxes.push_back({at.x / dp, at.y / dp, size.x * k / dp, size.y * k / dp});
    });
    int rows = 0;
    const std::vector<int> row = page_change::RowsOf(boxes, rows);
    most = std::max(most, rows);
    float last = 0;
    for (size_t i = 0; i < items.size(); ++i) last = std::max(last, page_change::RowDelay(row[i], rows, g_change.back));
    items.insert(items.end(), hidden.begin(), hidden.end());
    for (size_t i = 0; i < items.size(); ++i) {
        const float delay = i < row.size() ? page_change::RowDelay(row[i], rows, g_change.back) : in ? page_change::kLastDelay : 0.0f;
        // (Over its own transform, which Join's boxes are drawn small by.)
        std::string own = items[i]->GetAttribute<Rml::String>("data-transform", "");
        if (own.empty() && items[i]->IsClassSet("jb")) own = "scale(0.516)";
        char buf[64];
        std::snprintf(buf, sizeof(buf), "translateX(%.1fdp) ", page_change::Offset(frames, delay, in, g_change.back) * PageSlide());
        items[i]->SetAttribute("data-slid", true);
        items[i]->SetProperty("transform", buf + own);
    }
    return last;
}
void ShowOutgoing(bool on) {
    if (SameContainer(g_change.from, g_change.to)) return;
    ForDocs([&] { SetClass("page", ("out-" + std::string(ContainerOf(g_change.from))).c_str(), on); });
}
void EndPageOut() {
    ShowOutgoing(false);
    RestItems(g_change.from);
}
// Before the page is drawn: a new page begins the change; the old one gone, the new one comes in.
uint32_t g_changeAsked = 0; // (page_change::g_asked as this frame's page has it)
void BeginPageRows() {
    g_changeAsked = page_change::g_asked.load();
    const float now = NowFrames();
    static float s_drawn = 0;
    const float since = now - s_drawn;
    g_change.longest = std::max(g_change.longest, since);
    s_drawn = now;
    const int view = ViewNow();
    if (view != g_change.to) {
        if (g_change.phase == PageChange::kOut) EndPageOut();
        else if (g_change.phase == PageChange::kIn) RestItems(g_change.to);
        const int from = g_change.to;
        const auto place = [](int v) { return v == kRulesView ? 0.5f : static_cast<float>(PageOrder(v)); };
        // (Cup is over to the next cup: on.)
        const bool on = from < 0 || (from >= 5 && from != kRulesView && front_end::Screen() != 0) || place(view) > place(from);
        g_change = {from < 0 ? PageChange::kIn : PageChange::kOut, from, view, !on, now, page_change::kLastDelay, {}, now, from < 0 ? 0 : since};
        for (Anim& a : g_anims) { // (a button's light would stay behind)
            if (a.target == Find("back")) continue;
            EndAnim(a);
            a.target = nullptr;
        }
        std::erase_if(g_anims, [](const Anim& a) { return a.target == nullptr; });
        if (from >= 0) ShowOutgoing(true);
    } else if (g_change.phase == PageChange::kOut && now - g_change.at >= page_change::kMoveFrames + g_change.last) {
        EndPageOut();
        g_change.phase = PageChange::kIn;
        g_change.at = now + page_change::kLeadFrames;
        g_change.last = page_change::kLastDelay;
    }
}
// (Join's pointers wait for the page: they belong to no row.)
void SetChanging(bool on) { ForDocs([&] { SetClass("page", "changing", on); }); }
void SetTextOpacity(float opacity) {
    ForDocs([&] {
        for (const char* id : {"title", "band"}) {
            Rml::Element* e = Find(id);
            if (e == nullptr) continue;
            if (opacity >= 1.0f) e->RemoveProperty("opacity");
            else e->SetProperty("opacity", std::to_string(opacity));
        }
    });
}
// After it is drawn: every item where it is this frame, on both TVs.
void StepPageRows() {
    if (g_change.phase == PageChange::kNone) return page_change::g_done.store(g_changeAsked); // (pads count again)
    const float f = NowFrames() - g_change.at;
    SetChanging(true);
    if (g_change.phase == PageChange::kOut) {
        float last = 0;
        ForDocs([&] {
            last = std::max(last, SlideItems(g_change.from, f, false, g_change.rows[0]));
            int rows = 0;
            if (!SameContainer(g_change.from, g_change.to)) SlideItems(g_change.to, -1000.0f, true, rows); // (laid out, off the side)
        });
        g_change.last = last;
        SetTextOpacity(page_change::TitleOpacity(f, false));
        return;
    }
    if (f >= page_change::kMoveFrames + g_change.last) {
        RestItems(g_change.to);
        SetTextOpacity(1.0f);
        SetChanging(false);
        RT_LOGF("front-end", "front end: page: %d to %d%s: %d rows out, %d in, %.0f frames, longest between two drawn %.1f%c", g_change.from, g_change.to,
                g_change.back ? " (back)" : "", g_change.rows[0], g_change.rows[1], NowFrames() - g_change.began, g_change.longest, 10);
        g_change.phase = PageChange::kNone;
        return;
    }
    float last = 0;
    ForDocs([&] { last = std::max(last, SlideItems(g_change.to, f, true, g_change.rows[1])); });
    if (f > 0.0f) g_change.last = last; // (laid out by now)
    if (g_change.from >= 0) SetTextOpacity(page_change::TitleOpacity(f, true));
}
// The focused option's frame at rest: the game's fuchi_pattern (VSSettingRadioOption's Loop group, the only thing in it), a
// soft checker turning once in 100 frames, so the frame's two ends trade dark and bright every 25. The words stay still.
void PlaceFocusRing() {
    static constexpr float kTurn = 2.0f * 3.14159265f / 50.0f;
    const std::string bright = std::to_string(std::clamp(0.5f + 0.72f * std::sin(NowFrames() * kTurn), 0.0f, 1.0f));
    ForDocs([&] {
        Rml::Element* const ring = Find("ring");
        Rml::Element* const stack = Find("lstack");
        if (ring == nullptr || stack == nullptr) return;
        Rml::Element* on = nullptr;
        for (int i = 0; i < stack->GetNumChildren() && on == nullptr; ++i) {
            Rml::Element* e = stack->GetChild(i);
            if (e->IsClassSet("grown") && !e->IsClassSet("hide") && !e->GetId().empty()) on = e;
        }
        SetClass("ring", "hide", on == nullptr);
        if (on == nullptr) return;
        CopyPlace(*on, *ring);
        SetProp("ring2", "opacity", bright);
        if (g_change.phase != PageChange::kNone) return; // (moved with the page's other items)
        if (const Rml::Property* p = on->GetLocalProperty("transform")) ring->SetProperty("transform", p->ToString());
        else ring->RemoveProperty("transform");
    });
}
