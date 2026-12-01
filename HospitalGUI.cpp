/* Hospital Simulation - SFML front end (SFML 2.6)
 *
 * Panels:
 *   Being Seen    - every doctor, their shift, and the patient they are treating
 *   Waiting Queue - patients in priority order with estimated wait (based on doctor skill)
 *   Lookup        - search a patient or a doctor; each result is a card linked by an arrow
 *                   to who they're paired with, plus extra details (mouse wheel scrolls)
 *
 * Controls: Space = advance one hour, P = play/pause, / = focus search,
 *           Tab = switch patient/doctor lookup, click a row to look it up,
 *           Delete removes the exact full name in the selected tab;
 *           mouse wheel scrolls the queue or the lookup results.
 */

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <vector>

#include "BTree.h"
#include "CSVLoader.h"
#include "Hospital_Types.h"
#include "Simulation.h"
#include "WaitEstimator.h"

namespace {

const unsigned WIN_W = 1280;
const unsigned WIN_H = 760;

namespace Col {
const sf::Color bg(17, 21, 29);
const sf::Color panel(27, 33, 45);
const sf::Color edge(48, 58, 78);
const sf::Color rowAlt(33, 40, 55);
const sf::Color hover(44, 54, 74);
const sf::Color text(226, 231, 240);
const sf::Color muted(140, 151, 172);
const sf::Color accent(86, 156, 255);
const sf::Color good(76, 190, 120);
const sf::Color warn(240, 180, 60);
const sf::Color bad(235, 85, 85);
}  // namespace Col

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t");
    return s.substr(a, b - a + 1);
}

std::string fit(const std::string& s, size_t n) {
    if (s.size() <= n) return s;
    if (n <= 3) return s.substr(0, n);
    return s.substr(0, n - 3) + "...";
}

std::string lastName(const std::string& s) {
    size_t sp = s.find_last_of(' ');
    return sp == std::string::npos ? s : s.substr(sp + 1);
}

std::string hourLabel(int h) {
    char buf[8];
    std::snprintf(buf, sizeof buf, "%02d:00", ((h % 24) + 24) % 24);
    return buf;
}

std::string hoursText(int h) {
    if (h < 0) return "unknown";
    return "~" + std::to_string(h) + "h";
}

sf::Color conditionColor(int c) {
    if (c >= 7) return Col::bad;
    if (c >= 4) return Col::warn;
    return Col::good;
}

struct Line {
    std::string text;
    sf::Color color;
    unsigned size;
};

struct GuiRect {
    float left;
    float top;
    float width;
    float height;

    bool contains(sf::Vector2f point) const {
        return point.x >= left && point.x < left + width &&
               point.y >= top && point.y < top + height;
    }
};

struct HitRow {
    GuiRect rect;
    bool doctor;
    std::string name;
};

// One lookup result: the person found, linked to whoever they are paired with
// linked to whoever they are paired with on the right (or a status card if nobody).
struct PairCard {
    bool doctor = false;        // the matched person is a doctor
    std::string name;
    std::string meta;
    int cond = -1;              // condition bar on the matched card (patients only)

    bool linked = false;        // has a counterpart right now
    std::string verb;           // "seeing" / "seen by"
    std::string otherName;
    std::string otherMeta;
    int otherCond = -1;         // condition bar on the counterpart card (patients only)

    std::string status;         // shown instead of a counterpart when not linked
    std::string detail;
    sf::Color statusColor = sf::Color::White;
};

// One entry in the right-hand Lookup results: either a pair of linked cards or a text line
struct LookupItem {
    bool isCard = false;
    PairCard pair;
    Line line;
};

class App {
public:
    App(sf::RenderWindow& w, const sf::Font& f, HospitalSimulation& s,
        BTree<Patient>& pt, BTree<Doctor>& dt)
        : window(w), font(f), sim(s), patientTree(pt), doctorTree(dt) {
        stepBtn = {WIN_W - 220.f, 14.f, 96.f, 34.f};
        playBtn = {WIN_W - 112.f, 14.f, 96.f, 34.f};

        rightX = 908.f;
        rightW = WIN_W - 16.f - rightX;
        patientTab = {rightX + 12.f, PANEL_Y + 44.f, 100.f, 28.f};
        doctorTab = {rightX + 116.f, PANEL_Y + 44.f, 100.f, 28.f};
        searchBox = {rightX + 12.f, PANEL_Y + 82.f, rightW - 178.f, 34.f};
        searchBtn = {rightX + rightW - 160.f, PANEL_Y + 82.f, 72.f, 34.f};
        deleteBtn = {rightX + rightW - 82.f, PANEL_Y + 82.f, 70.f, 34.f};


        sim.step();  // admit hour-0 arrivals so the board isn't empty
        refresh();
    }

    void run() {
        sf::Clock clock;
        float accumulated = 0.f;
        while (window.isOpen()) {
#if SFML_VERSION_MAJOR >= 3
            while (const auto event = window.pollEvent()) handleEvent(*event);
#else
            sf::Event e;
            while (window.pollEvent(e)) handleEvent(e);
#endif

            float dt = clock.restart().asSeconds();
            if (playing) {
                accumulated += dt;
                if (accumulated >= STEP_SECONDS) {
                    accumulated = 0.f;
                    advance();
                }
            } else {
                accumulated = 0.f;
            }

            draw();
        }
    }

private:
    static constexpr float PANEL_Y = 70.f;
    static constexpr float PANEL_H = 630.f;
    static constexpr float STEP_SECONDS = 1.0f;
    static constexpr float QUEUE_ROW_H = 30.f;
    static constexpr float LOOKUP_CARD_H = 76.f;  // card height in the right-hand Lookup panel
    static constexpr float LOOKUP_LINK_H = 30.f;  // gap holding the arrow between its two cards

    sf::RenderWindow& window;
    const sf::Font& font;
    HospitalSimulation& sim;
    BTree<Patient>& patientTree;
    BTree<Doctor>& doctorTree;

    bool playing = false;
    bool inputFocused = false;
    bool swallowSlash = false;
    bool doctorMode = false;
    bool hasSearched = false;
    std::string query;
    std::string lastQuery;
    std::string notice;
    int queueScroll = 0;

    std::vector<Patient> waiting;
    std::vector<WaitEstimate> estimates;
    std::vector<LookupItem> results;
    int lookupScroll = 0;  // index of the first result item shown in the Lookup panel
    std::vector<HitRow> hits;

    GuiRect stepBtn, playBtn, patientTab, doctorTab, searchBox, searchBtn, deleteBtn;
    float rightX = 0.f, rightW = 0.f;
    sf::Vector2f mouse;

    // Hour of the most recently processed simulation step
    int shownHour() const { return (sim.getHour() + 23) % 24; }

    // ---------- state ----------

    void advance() {
        sim.step();
        refresh();
    }

    void refresh() {
        waiting = sim.getWaitingInOrder();
        estimates = WaitTime::estimateQueue(sim.getHour(), sim.getDoctors(),
                                            sim.getActivePatients(), waiting);
        int maxScroll = std::max(0, static_cast<int>(waiting.size()) - visibleQueueRows());
        queueScroll = std::min(queueScroll, maxScroll);
        if (hasSearched) runLookup();
    }

    int visibleQueueRows() const {
        return static_cast<int>((PANEL_H - 86.f) / QUEUE_ROW_H);
    }

    const WaitEstimate* estimateFor(const Patient& p) const {
        for (const auto& e : estimates) {
            if (e.patientName == p.name && e.patientAge == p.age && e.patientDob == p.dob) return &e;
        }
        return nullptr;
    }

    int queuePosition(const Patient& p) const {
        for (size_t i = 0; i < waiting.size(); i++) {
            if (waiting[i].name == p.name && waiting[i].age == p.age && waiting[i].dob == p.dob) {
                return static_cast<int>(i) + 1;
            }
        }
        return -1;
    }

    // ---------- lookup ----------

    void addLine(const std::string& s, sf::Color c, unsigned size = 14) {
        // crude word wrap based on average glyph width
        size_t maxChars = static_cast<size_t>((rightW - 28.f) / (size * 0.52f));
        std::string remaining = s;
        while (remaining.size() > maxChars) {
            size_t cut = remaining.find_last_of(' ', maxChars);
            if (cut == std::string::npos || cut == 0) cut = maxChars;
            pushLine({remaining.substr(0, cut), c, size});
            remaining = "  " + trim(remaining.substr(cut));
        }
        pushLine({remaining, c, size});
    }

    void pushLine(const Line& l) {
        LookupItem item;
        item.line = l;
        results.push_back(item);
    }

    // Linked doctor/patient cards for one result
    void addCard(const PairCard& c) {
        LookupItem item;
        item.isCard = true;
        item.pair = c;
        results.push_back(item);
    }

    void startSearch(const std::string& q, bool forDoctor) {
        query = q;
        lastQuery = q;
        doctorMode = forDoctor;
        hasSearched = true;
        lookupScroll = 0;
        notice.clear();
        runLookup();
    }

    void setLookupMode(bool forDoctor) {
        doctorMode = forDoctor;
        lookupScroll = 0;
        if (hasSearched) runLookup();
    }

    void runLookup() {
        results.clear();
        if (!notice.empty()) {
            addLine(notice, Col::warn);
            addLine("", Col::text, 8);
            notice.clear();
        }
        std::string q = lower(trim(lastQuery));
        if (q.empty()) {
            addLine("Type a name - results update as you type.", Col::muted);
            return;
        }
        if (doctorMode) {
            lookupDoctors(q);
        } else {
            lookupPatients(q);
        }
    }

    void describeActivePatient(const Patient& p) {
        // Pull the authoritative record from the patient B-Tree (keyed on name, age, dob)
        const Patient* rec = patientTree.search(p);
        const Patient& r = rec ? *rec : p;

        addCard(patientPair(r, 0));
        addLine("Born " + r.dob + " - critical in " + std::to_string(r.timeLimitToCritical) + "h",
                conditionColor(r.conditionLevel), 13);
        if (!r.beingTreated) {
            const WaitEstimate* e = estimateFor(r);
            if (e && e->waitHours >= 0) {
                addLine("Queue #" + std::to_string(queuePosition(r)) + " of " +
                            std::to_string(waiting.size()) + ", then " + hoursText(e->treatHours) +
                            " of treatment (Dr. " + e->doctorName + ", skill " +
                            std::to_string(e->doctorSkill) + ")",
                        Col::muted, 13);
            }
        }
        addLine("", Col::text, 8);
    }

    void lookupPatients(const std::string& q) {
        int found = 0;
        for (const Patient& p : sim.getActivePatients()) {
            if (lower(p.name).find(q) == std::string::npos) continue;
            describeActivePatient(p);
            found++;
        }
        for (const Patient& p : sim.getDischargedPatients()) {
            if (lower(p.name).find(q) == std::string::npos) continue;
            addCard(patientPair(p, 2));
            addLine("Born " + p.dob, Col::muted, 13);
            addLine("", Col::text, 8);
            found++;
        }
        for (const Patient& p : sim.getScheduledPatients()) {
            if (lower(p.name).find(q) == std::string::npos) continue;
            addCard(patientPair(p, 1));
            addLine("Born " + p.dob + " - arrives at condition " + std::to_string(p.conditionLevel) +
                        "/10",
                    Col::muted, 13);
            addLine("", Col::text, 8);
            found++;
        }
        if (found == 0) addLine("No patient matching \"" + lastQuery + "\".", Col::muted);
    }

    void lookupDoctors(const std::string& q) {
        int found = 0;
        for (const Doctor& d : sim.getDoctors()) {
            if (lower(d.name).find(q) == std::string::npos) continue;
            found++;

            const Doctor* rec = doctorTree.search(d);
            const Doctor& r = rec ? *rec : d;

            addCard(doctorPair(r));
            addLine("Age " + std::to_string(r.age) + ", born " + r.dob +
                        " - treats a condition-10 patient in " +
                        hoursText(WaitTime::treatmentHours(10, r.skillLevel)),
                    Col::muted, 13);

            std::string upcoming;
            int count = 0;
            for (const auto& e : estimates) {
                if (e.doctorName == r.name && e.doctorDob == r.dob) {
                    if (count > 0) upcoming += ", ";
                    upcoming += e.patientName + " (in " + hoursText(e.waitHours) + ")";
                    if (++count == 4) break;
                }
            }
            if (count > 0) addLine("Projected next: " + upcoming, Col::muted, 13);
            addLine("", Col::text, 8);
        }
        if (found == 0) addLine("No doctor matching \"" + lastQuery + "\".", Col::muted);
    }

    void deleteRecord() {
        const std::string name = trim(query);
        lastQuery = name;
        hasSearched = true;
        if (name.empty()) {
            notice = "Search an exact full name before deleting.";
            refresh();
            return;
        }

        if (doctorMode) {
            const Doctor* match = nullptr;
            int matches = 0;
            for (const Doctor& doctor : sim.getDoctors()) {
                if (lower(doctor.name) == lower(name)) {
                    match = &doctor;
                    ++matches;
                }
            }
            if (matches != 1) {
                notice = matches == 0 ? "No doctor with that exact name to delete."
                                      : "More than one doctor has that name; deletion cancelled.";
            } else {
                const std::string keyName = match->name;
                const int age = match->age;
                const std::string dob = match->dob;
                notice = sim.removeDoctor(keyName, age, dob)
                             ? "Deleted Dr. " + keyName + " from the simulation."
                             : "Doctor was not found in the simulation.";
            }
        } else {
            const Patient* match = nullptr;
            int matches = 0;
            const auto consider = [&](const std::vector<Patient>& patients) {
                for (const Patient& patient : patients) {
                    if (lower(patient.name) == lower(name)) {
                        match = &patient;
                        ++matches;
                    }
                }
            };
            consider(sim.getActivePatients());
            consider(sim.getDischargedPatients());
            consider(sim.getScheduledPatients());

            if (matches != 1) {
                notice = matches == 0 ? "No patient with that exact name to delete."
                                      : "More than one patient has that name; deletion cancelled.";
            } else {
                const std::string keyName = match->name;
                const int age = match->age;
                const std::string dob = match->dob;
                notice = sim.removePatient(keyName, age, dob)
                             ? "Deleted " + keyName + " from the simulation."
                             : "Patient was not found in the simulation.";
            }
        }

        refresh();
    }

    // ---------- doctor-patient pairing ----------

    PairCard doctorPair(const Doctor& d) const {
        PairCard c;
        c.doctor = true;
        c.name = "Dr. " + d.name;
        bool on = WaitTime::onShift(d, shownHour());
        c.meta = "Skill " + std::to_string(d.skillLevel) + "  " + hourLabel(d.shiftStart) + "-" +
                 hourLabel(d.shiftEnd) + (on ? "  on shift" : "  off shift");

        if (d.isBusy) {
            const Patient* p = WaitTime::findPatient(sim.getActivePatients(), d.currentPatientName,
                                                     d.currentPatientAge, d.currentPatientDob);
            c.linked = true;
            c.verb = "seeing";
            c.otherName = d.currentPatientName;
            if (p) {
                c.otherMeta = "Age " + std::to_string(p->age) + "  cond " +
                              std::to_string(p->conditionLevel) + "/10  " +
                              hoursText(WaitTime::remainingTreatment(*p, sim.getDoctors())) + " left";
                c.otherCond = p->conditionLevel;
            } else {
                c.otherMeta = "Age " + std::to_string(d.currentPatientAge);
            }
            return c;
        }

        if (on) {
            c.status = "Available";
            c.statusColor = Col::good;
            c.detail = "Not seeing a patient";
            for (const auto& e : estimates) {
                if (e.doctorName == d.name && e.doctorDob == d.dob) {
                    c.detail = "Next likely: " + e.patientName + " (" + hoursText(e.waitHours) + ")";
                    break;
                }
            }
        } else {
            c.status = "Off shift";
            c.statusColor = Col::muted;
            c.detail = "Not seeing a patient - starts " + hourLabel(d.shiftStart);
        }
        return c;
    }

    PairCard patientPair(const Patient& p, int state) const {  // 0 active, 1 scheduled, 2 discharged
        PairCard c;
        c.name = p.name;
        c.meta = "Age " + std::to_string(p.age) + "  " + p.dob;
        if (state != 0) {
            c.status = state == 1 ? "Not arrived yet" : "Discharged";
            c.statusColor = state == 1 ? Col::muted : Col::good;
            c.detail = state == 1 ? "Expected at " + hourLabel(p.arrivalTime) + " - no doctor yet"
                                  : "Treatment finished - no doctor";
            return c;
        }

        c.cond = p.conditionLevel;
        c.meta = "Age " + std::to_string(p.age) + "  cond " + std::to_string(p.conditionLevel) + "/10";
        if (p.beingTreated) {
            const Doctor* d = WaitTime::findDoctor(sim.getDoctors(), p.assignedDoctorName,
                                                   p.assignedDoctorDob);
            c.linked = true;
            c.verb = "seen by";
            c.otherName = "Dr. " + p.assignedDoctorName;
            c.otherMeta = (d ? "Skill " + std::to_string(d->skillLevel) + "  " : std::string()) +
                          hoursText(WaitTime::remainingTreatment(p, sim.getDoctors())) +
                          " until discharge";
            return c;
        }

        c.status = "Waiting - #" + std::to_string(queuePosition(p)) + " in queue";
        c.statusColor = Col::warn;
        const WaitEstimate* e = estimateFor(p);
        c.detail = (e && e->waitHours >= 0)
                       ? "Likely Dr. " + e->doctorName + " in " + hoursText(e->waitHours)
                       : "No doctor on shift soon";
        return c;
    }

    // ---------- input ----------

    void onText(std::uint32_t unicode) {
        std::string* target = inputFocused ? &query : nullptr;
        if (!target) return;
        if (swallowSlash && unicode == '/') {
            swallowSlash = false;
            return;
        }
        swallowSlash = false;
        if (unicode == 8) {  // backspace
            if (!target->empty()) target->pop_back();
        } else if (unicode >= 32 && unicode < 127 && target->size() < 40) {
            *target += static_cast<char>(unicode);
        }
        startSearch(query, doctorMode);  // live search: results update as you type
    }

    void onWheel(sf::Vector2f p, float delta) {
        if (p.x >= rightX && p.x <= rightX + rightW && p.y >= PANEL_Y && p.y <= PANEL_Y + PANEL_H) {
            // jump one result (card) at a time
            int n = static_cast<int>(results.size());
            if (delta < 0) {
                for (int i = lookupScroll + 1; i < n; i++) {
                    if (results[i].isCard) { lookupScroll = i; break; }
                }
            } else if (delta > 0) {
                int target = 0;
                for (int i = std::min(lookupScroll, n) - 1; i > 0; i--) {
                    if (results[i].isCard) { target = i; break; }
                }
                lookupScroll = target;
            }
            return;
        }
        if (p.x >= 412.f && p.x <= 892.f) {
            int maxScroll = std::max(0, static_cast<int>(waiting.size()) - visibleQueueRows());
            queueScroll -= static_cast<int>(delta);
            queueScroll = std::max(0, std::min(queueScroll, maxScroll));
        }
    }

    void handleEvent(const sf::Event& e) {
#if SFML_VERSION_MAJOR >= 3
        if (e.is<sf::Event::Closed>()) {
            window.close();
        } else if (const auto* moved = e.getIf<sf::Event::MouseMoved>()) {
            mouse = window.mapPixelToCoords(moved->position);
        } else if (const auto* pressed = e.getIf<sf::Event::MouseButtonPressed>()) {
            if (pressed->button == sf::Mouse::Button::Left) {
                onClick(window.mapPixelToCoords(pressed->position));
            }
        } else if (const auto* scrolled = e.getIf<sf::Event::MouseWheelScrolled>()) {
            onWheel(window.mapPixelToCoords(scrolled->position), scrolled->delta);
        } else if (const auto* entered = e.getIf<sf::Event::TextEntered>()) {
            onText(static_cast<std::uint32_t>(entered->unicode));
        } else if (const auto* pressed = e.getIf<sf::Event::KeyPressed>()) {
            onKey(pressed->code);
        }
#else
        switch (e.type) {
            case sf::Event::Closed:
                window.close();
                break;

            case sf::Event::MouseMoved:
                mouse = window.mapPixelToCoords({e.mouseMove.x, e.mouseMove.y});
                break;

            case sf::Event::MouseButtonPressed:
                if (e.mouseButton.button == sf::Mouse::Left) {
                    onClick(window.mapPixelToCoords({e.mouseButton.x, e.mouseButton.y}));
                }
                break;

            case sf::Event::MouseWheelScrolled:
                onWheel(window.mapPixelToCoords({e.mouseWheelScroll.x, e.mouseWheelScroll.y}),
                        e.mouseWheelScroll.delta);
                break;

            case sf::Event::TextEntered:
                onText(static_cast<std::uint32_t>(e.text.unicode));
                break;

            case sf::Event::KeyPressed:
                onKey(e.key.code);
                break;

            default:
                break;
        }
#endif
    }

    void onKey(sf::Keyboard::Key key) {
        if (key == sf::Keyboard::Key::Tab) {
            setLookupMode(!doctorMode);
            return;
        }
        if (inputFocused) {
            if (key == sf::Keyboard::Key::Enter) startSearch(query, doctorMode);
            if (key == sf::Keyboard::Key::Escape) inputFocused = false;
            return;
        }
        if (key == sf::Keyboard::Key::Space) advance();
        if (key == sf::Keyboard::Key::P) playing = !playing;
        if (key == sf::Keyboard::Key::Slash) {
            inputFocused = true;
            swallowSlash = true;
        }
        if (key == sf::Keyboard::Key::Escape) window.close();
    }

    void onClick(sf::Vector2f p) {
        if (stepBtn.contains(p)) { advance(); return; }
        if (playBtn.contains(p)) { playing = !playing; return; }
        if (patientTab.contains(p)) { setLookupMode(false); return; }
        if (doctorTab.contains(p)) { setLookupMode(true); return; }
        if (searchBox.contains(p)) { inputFocused = true; return; }
        if (searchBtn.contains(p)) { startSearch(query, doctorMode); inputFocused = false; return; }
        if (deleteBtn.contains(p)) { deleteRecord(); inputFocused = false; return; }

        inputFocused = false;
        for (const auto& h : hits) {
            if (h.rect.contains(p)) {
                startSearch(h.name, h.doctor);
                return;
            }
        }
    }

    // ---------- drawing ----------

    void text(const std::string& s, float x, float y, unsigned size, sf::Color c, bool bold = false) {
#if SFML_VERSION_MAJOR >= 3
        sf::Text t(font, s, size);
#else
        sf::Text t(s, font, size);
#endif
        t.setFillColor(c);
        t.setPosition({x, y});
        if (bold) t.setStyle(sf::Text::Bold);
        window.draw(t);
    }

    float textWidth(const std::string& s, unsigned size) const {
#if SFML_VERSION_MAJOR >= 3
        sf::Text t(font, s, size);
#else
        sf::Text t(s, font, size);
#endif
#if SFML_VERSION_MAJOR >= 3
        return t.getLocalBounds().size.x;
#else
        return t.getLocalBounds().width;
#endif
    }

    void rect(GuiRect r, sf::Color fill, sf::Color outline = sf::Color::Transparent) {
        sf::RectangleShape shape({r.width, r.height});
        shape.setPosition({r.left, r.top});
        shape.setFillColor(fill);
        if (outline != sf::Color::Transparent) {
            shape.setOutlineColor(outline);
            shape.setOutlineThickness(1.f);
        }
        window.draw(shape);
    }

    void button(GuiRect r, const std::string& label, bool active) {
        bool hot = r.contains(mouse);
        rect(r, active ? Col::accent : (hot ? Col::hover : Col::rowAlt), Col::edge);
        float w = textWidth(label, 15);
        text(label, r.left + (r.width - w) / 2.f, r.top + (r.height - 20.f) / 2.f, 15,
             active ? sf::Color::White : Col::text);
    }

    void panel(float x, float w, const std::string& title, const std::string& subtitle) {
        rect({x, PANEL_Y, w, PANEL_H}, Col::panel, Col::edge);
        text(title, x + 12.f, PANEL_Y + 8.f, 19, Col::text, true);
        text(subtitle, x + 12.f + textWidth(title, 19) + 14.f, PANEL_Y + 13.f, 13, Col::muted);
    }

    void conditionBar(float x, float y, float w, int cond) {
        rect({x, y, w, 5.f}, Col::edge);
        rect({x, y, w * std::max(0, std::min(cond, 10)) / 10.f, 5.f}, conditionColor(cond));
    }

    void draw() {
        hits.clear();
        window.clear(Col::bg);
        drawHeader();
        drawBeingSeen();
        drawQueue();
        drawLookup();
        drawFooter();
        window.display();
    }

    void drawHeader() {
        text("ER Patient Board", 16.f, 14.f, 26, Col::text, true);
        text("Hour " + hourLabel(shownHour()), 270.f, 20.f, 20, Col::accent, true);

        size_t seen = 0;
        for (const auto& d : sim.getDoctors()) seen += d.isBusy ? 1 : 0;
        std::string stats = "Being seen " + std::to_string(seen) + "    Waiting " +
                            std::to_string(waiting.size()) + "    Discharged " +
                            std::to_string(sim.getDischargedCount());
        text(stats, 420.f, 23.f, 16, Col::muted);

        button(stepBtn, "Step", false);
        button(playBtn, playing ? "Pause" : "Play", playing);
    }

    void drawBeingSeen() {
        const float x = 16.f, w = 380.f;
        panel(x, w, "Being Seen", "doctors & current patients");

        const float rowH = 68.f;
        float y = PANEL_Y + 44.f;
        int i = 0;
        for (const Doctor& d : sim.getDoctors()) {
            if (y + rowH > PANEL_Y + PANEL_H - 6.f) break;
            GuiRect row{x + 6.f, y, w - 12.f, rowH - 4.f};
            bool hot = row.contains(mouse);
            rect(row, hot ? Col::hover : (i % 2 ? Col::rowAlt : Col::panel));
            hits.push_back({row, true, d.name});

            bool on = WaitTime::onShift(d, shownHour());
            text("Dr. " + fit(d.name, 20), x + 14.f, y + 6.f, 16, on ? Col::text : Col::muted, true);
            std::string meta = "Skill " + std::to_string(d.skillLevel) + "   " + hourLabel(d.shiftStart) +
                               "-" + hourLabel(d.shiftEnd);
            text(meta, x + w - 14.f - textWidth(meta, 13), y + 9.f, 13, Col::muted);

            if (d.isBusy) {
                const Patient* p = WaitTime::findPatient(sim.getActivePatients(), d.currentPatientName,
                                                         d.currentPatientAge, d.currentPatientDob);
                int cond = p ? p->conditionLevel : 0;
                std::string left = p ? hoursText(WaitTime::remainingTreatment(*p, sim.getDoctors())) : "?";
                text("Seeing " + fit(d.currentPatientName, 18), x + 14.f, y + 30.f, 14, Col::warn);
                std::string right = "cond " + std::to_string(cond) + "  " + left + " left";
                text(right, x + w - 14.f - textWidth(right, 13), y + 31.f, 13, Col::text);
                conditionBar(x + 14.f, y + 52.f, w - 28.f, cond);
            } else if (on) {
                text("Available", x + 14.f, y + 30.f, 14, Col::good);
            } else {
                text("Off shift - starts " + hourLabel(d.shiftStart), x + 14.f, y + 30.f, 14, Col::muted);
            }

            y += rowH;
            i++;
        }
    }

    void drawQueue() {
        const float x = 412.f, w = 480.f;
        panel(x, w, "Waiting Queue", "priority order, est. wait by doctor skill");

        const float cols[] = {x + 12.f, x + 40.f, x + 208.f, x + 262.f, x + 332.f, x + 402.f};
        const char* heads[] = {"#", "Patient", "Cond", "Critical", "Est. wait", "Doctor"};
        float hy = PANEL_Y + 46.f;
        for (int c = 0; c < 6; c++) text(heads[c], cols[c], hy, 13, Col::muted, true);
        rect({x + 8.f, hy + 22.f, w - 16.f, 1.f}, Col::edge);

        if (waiting.empty()) {
            text("No one is waiting.", x + 14.f, PANEL_Y + 84.f, 15, Col::muted);
            return;
        }

        float y = PANEL_Y + 76.f;
        int rows = visibleQueueRows();
        for (int i = queueScroll; i < static_cast<int>(waiting.size()) && i < queueScroll + rows; i++) {
            const Patient& p = waiting[i];
            const WaitEstimate* e = estimateFor(p);

            GuiRect row{x + 6.f, y, w - 12.f, QUEUE_ROW_H - 2.f};
            bool hot = row.contains(mouse);
            rect(row, hot ? Col::hover : (i % 2 ? Col::rowAlt : Col::panel));
            hits.push_back({row, false, p.name});

            float ty = y + 5.f;
            text(std::to_string(i + 1), cols[0], ty, 14, Col::muted);
            text(fit(p.name, 20), cols[1], ty, 14, Col::text);
            text(std::to_string(p.conditionLevel), cols[2], ty, 14, conditionColor(p.conditionLevel), true);
            if (p.timeLimitToCritical <= 0) {
                text("NOW", cols[3], ty, 14, Col::bad, true);
            } else {
                text(std::to_string(p.timeLimitToCritical) + "h", cols[3], ty, 14,
                     p.timeLimitToCritical <= 2 ? Col::bad : Col::text);
            }
            if (e && e->waitHours >= 0) {
                text(hoursText(e->waitHours), cols[4], ty, 14, e->waitHours <= 1 ? Col::good : Col::text);
                text(fit("Dr. " + lastName(e->doctorName), 11), cols[5], ty, 14, Col::muted);
            } else {
                text("unknown", cols[4], ty, 14, Col::bad);
            }
            y += QUEUE_ROW_H;
        }

        int total = static_cast<int>(waiting.size());
        if (total > rows) {
            std::string more = std::to_string(queueScroll + 1) + "-" +
                               std::to_string(std::min(total, queueScroll + rows)) + " of " +
                               std::to_string(total) + " (scroll)";
            text(more, x + w - 14.f - textWidth(more, 12), PANEL_Y + 13.f, 12, Col::muted);
        }
    }

    void drawLookup() {
        panel(rightX, rightW, "Lookup", "patient or doctor");
        button(patientTab, "Patient", !doctorMode);
        button(doctorTab, "Doctor", doctorMode);

        rect(searchBox, Col::bg, inputFocused ? Col::accent : Col::edge);
        std::string shown = query;
        if (shown.empty() && !inputFocused) {
            text(doctorMode ? "Search doctor name..." : "Search patient name...",
                 searchBox.left + 10.f, searchBox.top + 7.f, 15, Col::muted);
        } else {
            // blink a caret while focused
            bool caret = inputFocused && (static_cast<int>(blink.getElapsedTime().asSeconds() * 2) % 2 == 0);
            text(fit(shown, 18) + (caret ? "|" : ""), searchBox.left + 10.f, searchBox.top + 7.f, 15, Col::text);
        }
        button(searchBtn, "Search", false);
        button(deleteBtn, "Delete", false);

        float y = searchBox.top + searchBox.height + 16.f;
        if (!hasSearched) {
            text("Click a row in either list, or start", rightX + 14.f, y, 14, Col::muted);
            text("typing a name - results update live.", rightX + 14.f, y + 20.f, 14, Col::muted);
            return;
        }

        const float x = rightX + 14.f, w = rightW - 28.f;
        const float bottom = PANEL_Y + PANEL_H - 8.f;
        const float moreH = 18.f;  // room kept for the "more below" hint
        lookupScroll = std::max(0, std::min(lookupScroll, static_cast<int>(results.size()) - 1));
        if (lookupScroll > 0) {
            text("^ more above (scroll up)", x, y - 4.f, 12, Col::muted);
            y += moreH - 4.f;
        }
        for (size_t i = static_cast<size_t>(lookupScroll); i < results.size(); i++) {
            const LookupItem& item = results[i];
            float h = item.isCard ? LOOKUP_CARD_H * 2.f + LOOKUP_LINK_H + 6.f : item.line.size + 6.f;
            bool last = i + 1 == results.size();
            if (y + h > bottom - (last ? 0.f : moreH)) {
                text("v more below (scroll down)", x, bottom - 14.f, 12, Col::muted);
                break;
            }
            if (item.isCard) {
                const PairCard& c = item.pair;
                GuiRect self{x, y, w, LOOKUP_CARD_H};
                GuiRect other{x, y + LOOKUP_CARD_H + LOOKUP_LINK_H, w, LOOKUP_CARD_H};
                vconnector(x + 30.f, self.top + self.height + 3.f, other.top - 3.f, c.linked, c.verb);
                pairCards(c, self, other);
            } else {
                text(item.line.text, x, y, item.line.size, item.line.color);
            }
            y += h;
        }
    }

    // Matched person's card plus the counterpart card (or a status card if unpaired)
    void pairCards(const PairCard& c, GuiRect self, GuiRect other) {
        std::string selfLookup = c.doctor ? c.name.substr(4) : c.name;  // strip "Dr. "
        personCard(self, c.doctor, c.name, c.meta, c.cond, selfLookup);
        if (c.linked) {
            std::string otherLookup = c.doctor ? c.otherName : c.otherName.substr(4);
            personCard(other, !c.doctor, c.otherName, c.otherMeta, c.otherCond, otherLookup);
        } else {
            statusCard(other, c);
        }
    }

    // Arrow pointing down from a result card to its counterpart; dashed when unpaired
    void vconnector(float x, float y0, float y1, bool linked, const std::string& label) {
        if (linked) {
            rect({x - 1.f, y0, 2.f, y1 - y0 - 8.f}, Col::good);
            sf::ConvexShape head(3);
            head.setPoint(0, {x, y1});
            head.setPoint(1, {x - 6.f, y1 - 9.f});
            head.setPoint(2, {x + 6.f, y1 - 9.f});
            head.setFillColor(Col::good);
            window.draw(head);
            text(label, x + 12.f, (y0 + y1) / 2.f - 9.f, 12, Col::good);
        } else {
            for (float yy = y0; yy < y1; yy += 9.f) rect({x - 1.f, yy, 2.f, std::min(5.f, y1 - yy)}, Col::edge);
        }
    }

    // A person card: role tag, name, one line of details, optional condition bar.
    // Clicking it opens the full record in the Lookup panel.
    void personCard(GuiRect r, bool isDoctor, const std::string& name, const std::string& meta,
                    int cond, const std::string& lookupName) {
        bool hot = r.contains(mouse);
        rect(r, hot ? Col::hover : Col::rowAlt, Col::edge);
        sf::Color role = isDoctor ? Col::accent : Col::warn;
        rect({r.left, r.top, 4.f, r.height}, role);
        hits.push_back({r, isDoctor, lookupName});

        size_t nameChars = static_cast<size_t>((r.width - 24.f) / 8.6f);
        size_t metaChars = static_cast<size_t>((r.width - 24.f) / 6.4f);
        text(isDoctor ? "DOCTOR" : "PATIENT", r.left + 14.f, r.top + 8.f, 11, role, true);
        text(fit(name, nameChars), r.left + 14.f, r.top + 26.f, 16, Col::text, true);
        text(fit(meta, metaChars), r.left + 14.f, r.top + 49.f, 12, Col::muted);
        if (cond >= 0) conditionBar(r.left + 14.f, r.top + r.height - 11.f, r.width - 28.f, cond);
    }

    // Placeholder in the counterpart slot when the person isn't paired with anyone
    void statusCard(GuiRect r, const PairCard& c) {
        rect(r, Col::panel, Col::edge);
        size_t chars = static_cast<size_t>((r.width - 24.f) / 6.6f);
        // vertically centre the (up to) three lines so short cards still fit
        const float base = r.top + std::max(4.f, (r.height - 68.f) / 2.f);
        text(fit(c.status, chars), r.left + 12.f, base, 15, c.statusColor, true);
        // wrap the detail onto at most two lines
        std::string d = c.detail, second;
        if (d.size() > chars) {
            size_t cut = d.find_last_of(' ', chars);
            if (cut == std::string::npos || cut == 0) cut = chars;
            second = trim(d.substr(cut));
            d = d.substr(0, cut);
        }
        text(d, r.left + 12.f, base + 26.f, 12, Col::muted);
        if (!second.empty()) text(fit(second, chars), r.left + 12.f, base + 44.f, 12, Col::muted);
    }

    void drawFooter() {
        float y = PANEL_Y + PANEL_H + 12.f;
        text("Space: next hour   P: play/pause   /: search   Tab: patient/doctor   Delete requires an exact name",
             16.f, y, 13, Col::muted);
        text("Treatment time = ceil(condition / (2 x skill)) hours. Queue is projected in priority order "
             "across doctor shifts; new urgent arrivals can push estimates back.",
             16.f, y + 20.f, 13, Col::muted);
    }

    sf::Clock blink;
};

bool loadFont(sf::Font& font) {
    const char* candidates[] = {
        "assets/font.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arial.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
    };
    for (const char* path : candidates) {
#if SFML_VERSION_MAJOR >= 3
        if (font.openFromFile(path)) return true;
#else
        if (font.loadFromFile(path)) return true;
#endif
    }
    return false;
}

}  // namespace

int main() {
    std::srand(static_cast<unsigned>(std::time(nullptr)));

    BTree<Doctor> doctorTree(3);
    BTree<Patient> patientTree(3);
    std::vector<Doctor> roster;
    std::vector<Patient> scheduled;

    if (!CSVLoader::loadDoctors("doctors.csv", doctorTree, &roster)) return 1;
    if (!CSVLoader::loadPatients("patients.csv", scheduled)) return 1;

    sf::Font font;
    if (!loadFont(font)) {
        std::cerr << "Error: no font found. Put a .ttf file at assets/font.ttf\n";
        return 1;
    }

    HospitalSimulation sim(patientTree, doctorTree, roster, scheduled);

    // Shrink the window on small/scaled displays; the view keeps the 1280 x WIN_H layout
    // coordinates, and all mouse input goes through mapPixelToCoords.
    sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
#if SFML_VERSION_MAJOR >= 3
    float deskW = static_cast<float>(desktop.size.x), deskH = static_cast<float>(desktop.size.y);
#else
    float deskW = static_cast<float>(desktop.width), deskH = static_cast<float>(desktop.height);
#endif
    float scale = std::min({1.f, (deskW - 20.f) / WIN_W, (deskH - 90.f) / WIN_H});
    unsigned winW = static_cast<unsigned>(WIN_W * scale);
    unsigned winH = static_cast<unsigned>(WIN_H * scale);

#if SFML_VERSION_MAJOR >= 3
    sf::RenderWindow window(sf::VideoMode({winW, winH}), "Hospital Simulation",
                            sf::Style::Titlebar | sf::Style::Close);
#else
    sf::RenderWindow window(sf::VideoMode(winW, winH), "Hospital Simulation",
                            sf::Style::Titlebar | sf::Style::Close);
#endif
    window.setView(sf::View(sf::FloatRect({0.f, 0.f}, {static_cast<float>(WIN_W), static_cast<float>(WIN_H)})));
    window.setFramerateLimit(60);

    App app(window, font, sim, patientTree, doctorTree);
    app.run();
    return 0;
}
