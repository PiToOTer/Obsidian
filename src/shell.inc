// ---- Clavier, boite de commandes, favoris, raccourcis, affichage (rouge et noir d'Obsidian) ----
bool gameInFront() { DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid); return pid == GetCurrentProcessId(); }
std::atomic<int> menuKey{VK_F3}, cmdKey{VK_F6};
LRESULT CALLBACK keyHook(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION && (w == WM_KEYDOWN || w == WM_SYSKEYDOWN) && gameInFront()) {
        DWORD k = ((KBDLLHOOKSTRUCT*)l)->vkCode;
        const bool active = GetTickCount64() < menuUntil;
        const bool system = k == VK_LWIN || k == VK_RWIN || k == VK_TAB || k == VK_LMENU || k == VK_RMENU || k == VK_F4;
        const bool nav = k == VK_UP || k == VK_DOWN || k == VK_LEFT || k == VK_RIGHT || k == VK_RETURN || k == VK_BACK || k == VK_F7 || k == VK_F8 ||
                   k == VK_NUMPAD0 || k == VK_NUMPAD2 || k == VK_NUMPAD4 || k == VK_NUMPAD5 || k == VK_NUMPAD6 || k == VK_NUMPAD8;
        const bool hack = hackReady && (k == VK_PRIOR || k == VK_NEXT || k == VK_END);
        if ((active && !system && (nav || typing)) || hack || (int)k == menuKey || (int)k == cmdKey) {
            { std::lock_guard<std::mutex> g(keyLock); keys.push_back(k); }
            return 1;  // le jeu ne voit pas la touche
        }
    }
    return CallNextHookEx(nullptr, code, w, l);
}
DWORD WINAPI hookThread(void*) {
    SetWindowsHookExW(WH_KEYBOARD_LL, keyHook, self, 0);
    MSG m; while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}

// ---- Lecture d'une ligne : nom, valeur, genre ----
enum { ACTION, TOGGLE, VALUE, SUBMENU };
struct Look { std::string name, value; int kind; bool on; };
bool endsWith(const std::string& s, const char* e) { const size_t n = strlen(e); return s.size() >= n && !s.compare(s.size() - n, n, e); }
Look look(const Row& r) {
    const std::string& s = r.label;
    if (r.move) {
        size_t p = s.find(" : < ");
        if (p != std::string::npos) { std::string v = s.substr(p + 5); while (!v.empty() && (v.back() == '>' || v.back() == ' ')) v.pop_back(); return {s.substr(0, p), v, VALUE, false}; }
        p = s.find(" : "); return {p == std::string::npos ? s : s.substr(0, p), p == std::string::npos ? "" : s.substr(p + 3), VALUE, false};
    }
    if (endsWith(s, "  >")) return {s.substr(0, s.size() - 3), "", SUBMENU, false};
    for (const char* on : {" : OUI", " : ACTIVE", " : ACTIF"}) if (endsWith(s, on)) return {s.substr(0, s.size() - strlen(on)), "", TOGGLE, true};
    for (const char* off : {" : non", " : desactive"}) if (endsWith(s, off)) return {s.substr(0, s.size() - strlen(off)), "", TOGGLE, false};
    return {s, "", ACTION, false};
}

// ---- References : une ligne retrouvee par sa page et son nom ----
struct Ref { int side, page; std::string name; int vk; };
const int PAGES[][2] = {{-1, 0}, {34, 0}, {34, 1}, {34, 2}, {34, 3}, {34, 4}, {2, 0}, {10, 0}, {11, 0}, {12, 0}, {13, 0}, {14, 0}, {15, 0}, {30, 0}, {30, 1}, {30, 2}, {30, 3}, {30, 4}, {30, 5}, {30, 12}, {30, 20}, {30, 21},
    {31, 1}, {31, 3}, {31, 4}, {31, 5}, {31, 6}, {31, 10}, {31, 11}, {31, 14}, {31, 20}, {31, 21}, {31, 22}, {32, 1}, {32, 2}, {32, 5}, {32, 20}, {32, 21}, {33, 0}, {33, 1}, {33, 2}, {33, 3}, {4, 0}, {61, 0}, {62, 0}};
bool known(int s, int p) { for (auto& x : PAGES) if (x[0] == s && x[1] == p) return true; return false; }
template <class F> void onPage(int s, int p, F f) {  // execute sur une autre page, puis revient
    const int ks = side, kp = page, kl = sel; const auto kh = hist;
    side = s; page = p; f(); side = ks; page = kp; sel = kl; hist = kh;
}
bool rowOf(const Ref& r, Row* out) {
    bool found = false;
    onPage(r.side, r.page, [&] { for (Row& x : rows()) if (look(x).name == r.name) { *out = x; found = true; break; } });
    return found;
}
std::vector<Ref> favourites, hotkeys;
void refs(bool write) {
    FILE* f = _wfopen((file() + L".raccourcis").c_str(), write ? L"w" : L"r");
    if (!f) { if (write) say("Ecriture impossible"); return; }
    if (write) {
        for (const Ref& r : favourites) fprintf(f, "0|%d|%d|%s\n", r.side, r.page, r.name.c_str());
        for (const Ref& r : hotkeys) fprintf(f, "%d|%d|%d|%s\n", r.vk, r.side, r.page, r.name.c_str());
    } else {
        char line[300], name[240]; Ref r;
        while (fgets(line, sizeof line, f)) if (sscanf(line, "%d|%d|%d|%239[^\r\n]", &r.vk, &r.side, &r.page, name) == 4 && r.vk >= 0 && r.vk < 256 && known(r.side, r.page)) {
            r.name = name; (r.vk ? hotkeys : favourites).push_back(r); }
    }
    fclose(f);
}
std::string keyName(int vk) {
    if (vk >= VK_F1 && vk <= VK_F24) return "F" + std::to_string(vk - VK_F1 + 1);
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::string(1, (char)vk);
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return "Num " + std::to_string(vk - VK_NUMPAD0);
    UINT sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC); wchar_t w[40] = L""; char u[120] = "";
    if (vk == VK_INSERT || vk == VK_DELETE || vk == VK_HOME || vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT) sc |= 0x100;
    if (GetKeyNameTextW(sc << 16, w, 40)) WideCharToMultiByte(CP_UTF8, 0, w, -1, u, sizeof u, nullptr, nullptr);
    return *u ? u : "#" + std::to_string(vk);
}
bool same(const Ref& a, const Ref& b) { return a.side == b.side && a.page == b.page && a.name == b.name; }
void toggleFavourite(const Ref& r) {
    for (size_t i = 0; i < favourites.size(); ++i) if (same(favourites[i], r)) { favourites.erase(favourites.begin() + i); refs(true); return say("Retire des favoris"); }
    favourites.push_back(r); refs(true); say("Ajoute aux favoris");
}
// Lance une ligne. want : -1 bascule, 0 non, 1 oui. number : valeur demandee, s'il y en a une.
void run(const Ref& ref, int want = -1, const int* number = nullptr) {
    Row r; if (!rowOf(ref, &r)) return say("Indisponible pour le moment");
    const Look l = look(r);
    if (l.kind == VALUE) {
        bool done = false;
        if (number) for (const Option& o : options()) if (o.key == l.name) { o.set(*number); done = true; break; }
        if (number && !done) return say("Cette valeur se regle avec gauche / droite");
        if (!number) onPage(ref.side, ref.page, [&] { r.move(want == 0 ? -1 : 1); });
    } else {
        if (l.kind == TOGGLE && want >= 0 && want == (int)l.on) return say(l.name + (l.on ? " : OUI" : " : non"));
        onPage(ref.side, ref.page, [&] { if (r.ok) r.ok(); });
    }
    if (l.kind != ACTION && rowOf(ref, &r)) { const Look n = look(r); say(n.kind == TOGGLE ? n.name + (n.on ? " : OUI" : " : non") : n.name + " : " + n.value); }
}

// ---- Boite de commandes ----
struct Command { std::string shown, search; std::function<void(int, const int*)> go; };
std::vector<Command> commands; bool cmdOpen = false; std::string cmdText; int cmdSel = 0; std::vector<int> cmdHits; int cmdLang = -1;
int cmdWant = -1, cmdNumber = 0; bool cmdHasNumber = false;
std::string plain(const std::string& s) {  // majuscules, sans signes
    std::string o; for (unsigned char c : s) o += c < 128 && isalnum(c) ? (char)toupper(c) : ' ';
    return o;
}
void buildCommands() {
    if (cmdLang == lang::current() && !commands.empty()) return;
    cmdLang = lang::current(); commands.clear();
    for (auto& p : PAGES) onPage(p[0], p[1], [&] { for (const Row& r : rows()) {
        const Look l = look(r); if (l.kind == SUBMENU || l.name.empty()) continue;
        const Ref ref{p[0], p[1], l.name, 0};
        commands.push_back({l.name, plain(aliasOf(l.name) + l.name + " " + lang::tr(l.name)), [ref](int w, const int* n) { run(ref, w, n); }});
    } });
    auto add = [&](const char* kind, const std::string& name, std::function<void()> f) {
        const std::string s = std::string(kind) + " : " + name; commands.push_back({s, plain(s + " " + lang::tr(kind)), [f](int, const int*) { f(); }}); };
    for (const Model& m : MODELS) { const Model* p = &m; add("Voiture", m.name, [p] { showModel(*p); if (previewModel) { finishPreview(); drive(); } }); }
    for (const WeaponGroup& g : kWeapons) for (int i = 0; i < g.count; ++i) { uint32_t k = g.weapons[i].key; add("Arme", g.weapons[i].name, [k] { give(k); }); }
    for (const Landmark& q : kLandmarks) { const Landmark* p = &q; add("Aller", q.name, [p] { Vector3 d; d.x = p->x; d.y = p->y; d.z = p->z; jumpTo(d); }); }
    for (const MapPlace& q : kPlaces) { const MapPlace* p = &q; add("Aller", q.name, [p] { Vector3 d; d.x = p->x; d.y = p->y; jumpTo(d); }); }
}
std::vector<std::string> words(const std::string& s) { std::vector<std::string> w; std::string c; for (char x : s + " ") { if (x == ' ') { if (!c.empty()) w.push_back(c); c.clear(); } else c += x; } return w; }
void findCommands() {
    cmdHits.clear(); cmdSel = 0; cmdWant = -1; cmdHasNumber = false;
    std::vector<std::string> w = words(cmdText); if (w.empty()) return;
    auto search = [&](const std::vector<std::string>& q) {
        std::vector<std::pair<int, int>> best;
        for (int i = 0; i < (int)commands.size(); ++i) {
            const std::string& s = commands[i].search; int score = (int)s.size(); bool all = true;
            for (const std::string& x : q) { const size_t at = s.find(x); if (at == std::string::npos) { all = false; break; } if (at == 0) score -= 60; else if (s[at - 1] == ' ') score -= 30; }
            if (all) best.push_back({score, i});
        }
        std::stable_sort(best.begin(), best.end(), [](auto& a, auto& b) { return a.first < b.first; });
        for (size_t i = 0; i < best.size() && i < 8; ++i) cmdHits.push_back(best[i].second);
    };
    search(w);
    if (!cmdHits.empty() || w.size() < 2) return;
    const std::string last = w.back(); w.pop_back();  // dernier mot : OUI, NON ou un nombre
    if (last == "OUI" || last == "ON" || last == "YES") cmdWant = 1;
    else if (last == "NON" || last == "OFF" || last == "NO") cmdWant = 0;
    else if (last.size() < 8 && last.find_first_not_of("0123456789") == std::string::npos) { cmdHasNumber = true; cmdNumber = atoi(last.c_str()); }
    else return;
    search(w);
}
void openCommands() { buildCommands(); cmdOpen = true; cmdText.clear(); cmdHits.clear(); cmdSel = 0; }

// ---- Themes et reglages ----
struct Theme { const char* name; uint32_t colour; };
const Theme THEMES[] = {{"Rouge", 0xC8102EFF}};
const int THEMECOUNT = sizeof THEMES / sizeof *THEMES;
int theme = 0; bool listActive = false, autoState = false; int binding = 0; Ref bindRef;  // binding : 1 menu, 2 commandes, 3 raccourci
bool stateLoaded = false; ULONGLONG stateAt = 0, startAt = 0; std::string stateLast;
uint32_t accent() { return THEMES[theme].colour; }
void shellFile(bool write) {
    FILE* f = _wfopen((file() + L".options").c_str(), write ? L"w" : L"r"); if (!f) return;
    int a = theme, b = listActive, c = autoState, d = menuKey, e = cmdKey;
    if (write) fprintf(f, "%d %d %d %d %d", a, b, c, d, e);
    else if (fscanf(f, "%d %d %d %d %d", &a, &b, &c, &d, &e) == 5) {
        if (a >= 0 && a < THEMECOUNT) theme = a; listActive = b != 0; autoState = c != 0;
        if (d > 7 && d < 256 && e > 7 && e < 256 && d != e) { menuKey = d; cmdKey = e; }
    }
    fclose(f);
}
void stateTick() {  // garde les options d'une partie a l'autre, si demande
    const ULONGLONG now = GetTickCount64(); if (!startAt) startAt = now;
    if (!autoState || now - stateAt < 5000 || now - startAt < 15000 || !ENTITY::DOES_ENTITY_EXIST(PLAYER::PLAYER_PED_ID())) return;
    stateAt = now; const std::wstring path = file() + L".etat";
    if (!stateLoaded) {
        stateLoaded = true; std::map<std::string, int> v; char line[256];
        if (FILE* f = _wfopen(path.c_str(), L"r")) {
            while (fgets(line, sizeof line, f)) if (char* eq = strrchr(line, '=')) v[std::string(line, eq - line)] = atoi(eq + 1);
            fclose(f);
            for (const Option& o : options()) { auto i = v.find(o.key); if (i != v.end() && i->second != o.get()) o.set(i->second); }
            say("Options retablies");
        }
    }
    std::string all; for (const Option& o : options()) all += o.key + "=" + std::to_string(o.get()) + "\n";
    if (all == stateLast) return;
    stateLast = all; if (FILE* f = _wfopen(path.c_str(), L"w")) { fputs(all.c_str(), f); fclose(f); }
}
void favouriteRows(std::vector<Row>& r) {
    for (const Ref& f : favourites) { Row x; if (rowOf(f, &x)) {
        const Ref ref = f; const bool value = (bool)x.move;
        x.ok = value ? std::function<void()>() : [ref] { run(ref); };
        if (value) x.move = [ref](int d) { Row y; if (rowOf(ref, &y) && y.move) onPage(ref.side, ref.page, [&] { y.move(d); }); };
        r.push_back(x); } }
    if (r.empty()) r.push_back({"Aucun favori : F7 sur une ligne pour l'ajouter", nullptr, nullptr, "", nullptr});
}
void settingRows(std::vector<Row>& r) {
    Menu m{r};
    m.flip("Afficher les options actives", &listActive, [](bool) { shellFile(true); });
    m.flip("Garder mes options au prochain lancement", &autoState, [](bool on) { stateLoaded = true; stateLast.clear(); (void)on; shellFile(true); });
    m.act("Touche du menu (" + keyName(menuKey) + ")", [] { binding = 1; });
    m.act("Touche des commandes (" + keyName(cmdKey) + ")", [] { binding = 2; });
    for (size_t i = 0; i < hotkeys.size(); ++i) { const Ref h = hotkeys[i];
        m.act("Retirer le raccourci " + keyName(h.vk) + " (" + lang::tr(h.name) + ")", [h] {
            for (size_t k = 0; k < hotkeys.size(); ++k) if (hotkeys[k].vk == h.vk) { hotkeys.erase(hotkeys.begin() + k); break; }
            refs(true); say("Raccourci retire"); }); }
}
void bindKey(DWORD k) {
    const int what = binding; binding = 0;
    if (k == VK_ESCAPE) return say("Annule");
    for (DWORD bad : {(DWORD)VK_UP, (DWORD)VK_DOWN, (DWORD)VK_LEFT, (DWORD)VK_RIGHT, (DWORD)VK_RETURN, (DWORD)VK_BACK, (DWORD)VK_F7, (DWORD)VK_F8, (DWORD)menuKey.load(), (DWORD)cmdKey.load()})
        if (k == bad) return say("Touche deja prise par le menu");
    for (size_t i = 0; i < hotkeys.size(); ++i) if (hotkeys[i].vk == (int)k || (what == 3 && same(hotkeys[i], bindRef))) hotkeys.erase(hotkeys.begin() + i--);
    if (what == 1) menuKey = k; else if (what == 2) cmdKey = k; else { bindRef.vk = (int)k; hotkeys.push_back(bindRef); }
    shellFile(true); refs(true); say("Touche choisie : " + keyName(k));
}
void hotkeyTick(bool busy) {
    static bool was[256] = {};
    const bool front = gameInFront(); const std::vector<Ref> list = hotkeys;
    for (const Ref& h : list) { const bool down = front && keyHeld(h.vk); if (down && !was[h.vk] && !busy) run(h); was[h.vk] = down; }
}

// ---- Navigation ----
const int SIDES[] = {-1, 10, 30, 31, 32, 4, 5, 50, 40, 60, 33, 62, 61};
const char* TABNAMES[] = {"Vehicule", "Arme", "Joueur", "Monde", "Jeu", "Compteur", "Position HUD", "Profils", "Langue", "Favoris", "Outils", "Bac a sable", "Reglages"};
const int TABS = sizeof SIDES / sizeof *SIDES;
std::vector<std::string> trail;  // chemin affiche en haut
void closeMenu() { revert(); if (side == 1 && page == 2) { page = 1; sel = 0; } opened = false; clearPreview(); freeze(false); }
bool refHere(int i, const std::vector<Row>& r, Ref* out) {
    if (i < 0 || i >= (int)r.size()) return false;
    if (side == 60) { int k = 0; for (const Ref& f : favourites) { Row x; if (!rowOf(f, &x)) continue; if (k++ == i) { *out = f; return true; } } return false; }
    const Look l = look(r[i]); if (!known(side, page) || l.kind == SUBMENU) return false;
    if (side == 61 && l.kind == ACTION) return false;
    *out = {side, page, l.name, 0}; return true;
}
void back() {
    revert();
    if (!trail.empty()) trail.pop_back();
    if (side == 1 && page == 2) { page = 1; sel = 0; }
    else if (((side >= 30 && side <= 34)) && !hist.empty()) { page = hist.back().first; sel = hist.back().second; hist.pop_back(); }
    else if (side == 34) { side = -1; page = 0; sel = 3; }
    else if (page) { sel = side == 0 ? category : side == 11 ? wgroup : 0; page = 0; }
    else if (side >= 11 && side <= 15) { sel = side - 11; side = 10; }
    else if (side >= 0 && side <= 3) { sel = side == 2 ? 4 : side == 3 ? 5 : side; side = -1; }
    else { inside = false; trail.clear(); }
    clearPreview();
}
void key(DWORD k) {
    if (snake.on) return snakeKey(k);
    if (binding) return bindKey(k);
    if (typedDone) {
        if (k == VK_RETURN) { auto f = typedDone; typedDone = nullptr; f(typed); }
        else if (k == VK_ESCAPE) typedDone = nullptr;
        else if (k == VK_BACK) { if (!typed.empty()) typed.pop_back(); }
        else if ((k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9') || k == VK_SPACE) typed += (char)k;
        else if (k >= VK_NUMPAD0 && k <= VK_NUMPAD9) typed += (char)('0' + k - VK_NUMPAD0);
        return;
    }
    if (cmdOpen) {
        if (k == VK_ESCAPE || (int)k == cmdKey || (k == VK_BACK && cmdText.empty())) { cmdOpen = false; return; }
        const int n = (int)cmdHits.size();
        if (k == VK_UP && n) cmdSel = (cmdSel + n - 1) % n;
        else if (k == VK_DOWN && n) cmdSel = (cmdSel + 1) % n;
        else if (k == VK_RETURN) { if (!n) return say("Commande introuvable"); cmdOpen = false; const Command c = commands[cmdHits[cmdSel]]; c.go(cmdWant, cmdHasNumber ? &cmdNumber : nullptr); }
        else {
            if (k == VK_BACK) cmdText.pop_back();
            else if (cmdText.size() < 40 && ((k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9') || (k == VK_SPACE && !cmdText.empty()))) cmdText += (char)k;
            else if (cmdText.size() < 40 && k >= VK_NUMPAD0 && k <= VK_NUMPAD9) cmdText += (char)('0' + k - VK_NUMPAD0);
            else return;
            findCommands();
        }
        return;
    }
    if (k == VK_NUMPAD8) k = VK_UP; else if (k == VK_NUMPAD2) k = VK_DOWN; else if (k == VK_NUMPAD4) k = VK_LEFT; else if (k == VK_NUMPAD6) k = VK_RIGHT;
    else if (k == VK_NUMPAD5) k = VK_RETURN; else if (k == VK_NUMPAD0) k = VK_BACK;
    if ((int)k == cmdKey) return openCommands();
    if ((int)k == menuKey) { if (opened) closeMenu(); else opened = true; return; }
    if (k == VK_PRIOR || k == VK_NEXT || k == VK_END) return hackKey(k);
    if (!opened) return;
    if (!inside) {
        if (k == VK_UP || k == VK_DOWN) { tab = (tab + (k == VK_UP ? TABS - 1 : 1)) % TABS; side = SIDES[tab]; page = 0; sel = 0; }
        if (k == VK_RETURN || k == VK_RIGHT) { side = SIDES[tab]; sel = 0; page = 0; hist.clear(); trail.clear(); inside = true; }
        if (k == VK_BACK) closeMenu();
        return;
    }
    if (k == VK_BACK) return back();
    auto r = rows(); const int n = (int)r.size(); if (!n) return;
    if (sel >= n) sel = n - 1;
    Ref ref;
    if (k == VK_F7) { if (refHere(sel, r, &ref)) toggleFavourite(ref); else say("Cette ligne ne peut pas etre un favori"); return; }
    if (k == VK_F8) { if (refHere(sel, r, &ref)) { bindRef = ref; binding = 3; } else say("Pas de raccourci possible ici"); return; }
    if (k == VK_UP) sel = (sel + n - 1) % n;
    if (k == VK_DOWN) sel = (sel + 1) % n;
    if ((k == VK_LEFT || k == VK_RIGHT) && r[sel].move) r[sel].move(k == VK_LEFT ? -1 : 1);
    else if ((k == VK_LEFT || k == VK_RIGHT) && n > 12) { sel += k == VK_LEFT ? -12 : 12; sel = sel < 0 ? 0 : sel >= n ? n - 1 : sel; }
    if (k == VK_RETURN && r[sel].ok) {
        const Look l = look(r[sel]); const int os = side, op = page;
        r[sel].ok();
        if (opened && l.kind == SUBMENU && (side != os || page != op)) trail.push_back(l.name);
    }
}

// ---- Affichage ----
const uint32_t INK = 0xFFFFFFFF, SOFT = 0xC9BFC3FF, BASE = 0x0D0B10F0, PANEL = 0x1C1217EE, LIFT = 0xC8102EFF;
float aspectNow() { HWND w = GetForegroundWindow(); RECT rc; return w && GetClientRect(w, &rc) && rc.bottom ? (float)rc.right / rc.bottom : 16.0f / 9.0f; }
void drawMenu() {
    auto r = rows(); int n = r.size();
    if (sel >= n) sel = n ? n - 1 : 0;
    // Apercu immediat : des que la selection se pose sur une voiture.
    std::string id = inside && n ? r[sel].id : "";
    if (id != wanted) { wanted = id; stable = 0; } else ++stable;
    if (!id.empty() && id != shown && stable >= (id[0] == 'p' ? 3 : 14) && !typedDone) { r[sel].view(); shown = id; }
    // Disposition : banniere, barre laterale, liste. Rouge et noir.
    float aspect = 16.0f / 9.0f;
    HWND w = GetForegroundWindow(); RECT rc;
    if (w && GetClientRect(w, &rc) && rc.bottom) aspect = (float)rc.right / rc.bottom;
    const float X = ux, Y = uy, W = 0.36f * scale, SIDE = 0.10f * scale, ROW = 0.04f * scale;
    const float IW = W, H = banner >= 0 ? IW * aspect * 412 / 816 : 0.07f * scale, TOP = Y + H + 0.008f * scale;
    const uint32_t RED = 0xC8102EFF, DARK = 0x0D0B10F0, PANEL = 0x1C1217EE, WHITE = 0xFFFFFFFF;
    drawRect(X - 0.003f, Y - 0.005f, W + 0.006f, H + 0.010f, RED);
    drawRect(X, Y, W, H, DARK);
    if (banner >= 0) drawImage(banner, X + (W - IW) / 2, Y, IW, H, 1.0f);  // image entiere ; le nom est dessus
    else drawText("OBSIDIAN", X + W / 2, Y + H / 2 - 0.017f * scale, 0.032f * scale, WHITE, 1);
    for (int i = 0; i < TABS; ++i) {
        bool on = tab == i;
        drawRect(X, TOP + ROW * i, SIDE, ROW - 0.001f, on ? (inside ? 0x6E0A1AFF : RED) : DARK);
        const std::string name = lang::tr(TABNAMES[i]);  // un nom long est reduit pour tenir dans la barre
        float size = 0.020f * scale; const float wide = getTextWidth(name.c_str(), size), room = SIDE - 0.012f * scale;
        if (wide > room) size *= room / wide;
        drawText(name.c_str(), X + 0.008f * scale, TOP + ROW * i + 0.009f * scale, size, WHITE, 0);
    }
    const float LX = X + SIDE + 0.004f * scale, LW = W - SIDE - 0.004f * scale;
    int first = inside && sel > 11 ? sel - 11 : 0;
    static float cursor = -1;  // le surlignage glisse d'une ligne a l'autre
    for (int i = first; i < n && i < first + 12; ++i) drawRect(LX, TOP + ROW * (i - first), LW, ROW - 0.001f, PANEL);
    if (inside && n) {
        float goal = TOP + ROW * (sel - first), k = MISC::GET_FRAME_TIME() * 20;
        if (cursor < 0 || fabsf(goal - cursor) > ROW * 3 || k > 1) cursor = goal; else cursor += (goal - cursor) * k;
        drawRect(LX, cursor, LW, ROW - 0.001f, RED);
    } else cursor = -1;
    for (int i = first; i < n && i < first + 12; ++i) {
        float y = TOP + ROW * (i - first);
        // noms du jeu tres longs : on garde le debut et la fin (les lettres russes sont plus larges)
        const std::string lab = lang::shorten(lang::tr(r[i].label), lang::current() >= lang::ZH ? 24 : lang::current() == lang::RU ? 36 : 40);
        float size = 0.020f * scale; const float wide = getTextWidth(lab.c_str(), size), room = LW - 0.014f * scale;
        if (wide > room) size *= room / wide;
        drawText(lab.c_str(), LX + 0.008f * scale, y + 0.009f * scale, size, WHITE, 0);
    }
    if (inside && n > 12) drawText((std::to_string(sel + 1) + " / " + std::to_string(n) + "   " + lang::tr("gauche / droite : page")).c_str(), X + W, TOP + ROW * 12 + 0.035f * scale, 0.018f * scale, WHITE, 2);
    if (side == 1 && page == 2) drawText(lang::tr("Entree : garder   Retour : annuler").c_str(), LX, TOP + ROW * 12 + 0.01f, 0.022f * scale, WHITE, 0);
    if (inside && sel < n && r[sel].pic) {
        float pw = 0.11f * scale, px = X + W + 0.012f;
        if (px + pw > 1) px = X - pw - 0.012f;
        weaponPicture(r[sel].pic, px, TOP, pw, aspect);
    }
    if (typedDone) drawText((lang::tr(prompt) + " : " + typed + "_").c_str(), LX, TOP + ROW * 12 + 0.01f, 0.025f * scale, 0xFF4D5EFF, 0);
    else if (binding) drawText(lang::tr("Appuyez sur une touche (Echap : annuler)").c_str(), LX, TOP + ROW * 12 + 0.01f, 0.022f * scale, 0xFF4D5EFF, 0);
    Ref ref; if (inside && refHere(sel, r, &ref)) {  // favori et raccourci de la ligne choisie
        std::string tag; for (const Ref& f : favourites) if (same(f, ref)) tag = lang::tr("Favori");
        for (const Ref& k : hotkeys) if (same(k, ref)) tag += (tag.empty() ? "" : "   ") + keyName(k.vk);
        if (!tag.empty()) drawText(tag.c_str(), LX, TOP + ROW * 12 + 0.035f * scale, 0.018f * scale, 0xFF4D5EFF, 0);
    }
}
void drawCommands() {
    const float w = 0.36f, x = 0.5f - w / 2, y = 0.16f, rh = 0.032f; const uint32_t A = accent(); const int n = (int)cmdHits.size();
    drawRect(x, y, w, 0.052f, BASE); drawRect(x, y, w, 0.003f, A);
    if (typedDone) return drawText((lang::tr(prompt) + " : " + typed + "_").c_str(), x + 0.012f, y + 0.015f, 0.022f, INK, 0);
    if (cmdText.empty()) drawText(lang::tr("Tapez une commande, une voiture, une arme ou un lieu").c_str(), x + 0.012f, y + 0.016f, 0.020f, SOFT, 0);
    else drawText(("> " + cmdText + "_").c_str(), x + 0.012f, y + 0.014f, 0.023f, INK, 0);
    for (int i = 0; i < n; ++i) { const float yy = y + 0.052f + rh * i;
        drawRect(x, yy, w, rh, i == cmdSel ? LIFT : PANEL); if (i == cmdSel) drawRect(x, yy, 0.002f, rh, A);
        drawText(lang::shorten(lang::tr(commands[cmdHits[i]].shown), 52, 30).c_str(), x + 0.012f, yy + 0.0065f, 0.019f, i == cmdSel ? INK : SOFT, 0); }
    if (!cmdText.empty() && !n) { drawRect(x, y + 0.052f, w, rh, PANEL); drawText(lang::tr("Commande introuvable").c_str(), x + 0.012f, y + 0.0585f, 0.019f, SOFT, 0); }
}
void drawActive() {
    static std::vector<std::string> on; static ULONGLONG at = 0; const ULONGLONG now = GetTickCount64();
    if (now - at > 500) { at = now; on.clear(); for (auto& p : PAGES) if (p[0] != 61 && p[0] != 4) onPage(p[0], p[1], [&] { for (const Row& r : rows()) { const Look l = look(r); if (l.kind == TOGGLE && l.on && l.name != "Animations en boucle" && l.name != "Objet fixe") on.push_back(l.name); } }); }
    float y = 0.16f; for (size_t i = 0; i < on.size() && i < 16; ++i) { const std::string t = lang::shorten(lang::tr(on[i]), 34); const float w = getTextWidth(t.c_str(), 0.017f) + 0.014f;
        drawRect(0.988f - w, y, w, 0.025f, 0x0B0B10C8); drawRect(0.988f, y, 0.002f, 0.025f, accent()); drawText(t.c_str(), 0.982f, y + 0.0035f, 0.017f, INK, 2); y += 0.027f; }
}
// Manette : LB + croix bas ouvre ou ferme ; croix pour se deplacer, A valider, B retour, X favori.
void padTick() {
    static WORD was = 0; static ULONGLONG again = 0;
    VhPad p{}; if (!gameInFront() || !getPadState(&p)) { was = 0; padGrab = padFling = false; return; }
    const WORD b = p.buttons; const ULONGLONG now = GetTickCount64();
    const bool lb = b & 0x0100;
    padGrab = lb && (b & 0x4000); padFling = lb && (b & 0x8000);
    if (lb) holdGamePad(self, "Obsidian-combo", 0xC002);
    auto push = [](DWORD k) { std::lock_guard<std::mutex> g(keyLock); keys.push_back(k); };
    const WORD fresh = b & ~was; was = b;
    if (lb) { if (fresh & 0x0002) push(menuKey); return; }
    if (!opened) return;
    WORD go = fresh;
    if (fresh & 0x000F) again = now + 350; else if ((b & 0x000F) && now >= again) { go |= b & 0x000F; again = now + 90; }
    const bool asking = typedDone || binding || cmdOpen;
    if (go & 0x0001) push(VK_UP);
    if (go & 0x0002) push(VK_DOWN);
    if (go & 0x0004) push(VK_LEFT);
    if (go & 0x0008) push(VK_RIGHT);
    if (go & 0x1000) push(VK_RETURN);
    if (go & 0x2000) push(asking ? VK_ESCAPE : VK_BACK);
    if (go & 0x4000) push(VK_F7);
}
void frame() {
    padTick();
    for (;;) { DWORD k; { std::lock_guard<std::mutex> g(keyLock); if (keys.empty()) break; k = keys.front(); keys.pop_front(); } key(k); }
    if (messageFrames > 0) { --messageFrames; drawText(lang::tr(message).c_str(), 0.5f, 0.9f, 0.025f, 0xFFFFFFFF, 1); }
    speedometer(); weaponTick(); playerTick(); worldTick(); carTick(); sceneTick(); arTick(accent()); extraTick(accent()); sandboxTick(); statTick(); prewarm(); stateTick();
    hackTick(opened || cmdOpen, accent());
    if (hackReady) for (int k : {VK_PRIOR, VK_NEXT, VK_END}) blockGameKey(k);
    hotkeyTick(typedDone || cmdOpen || binding || snake.on);
    if (listActive) drawActive();
    if (opened && side == 11 && page == 1) preloadGroup(wgroup);
    checkEffect();
    if (previewWait && --previewWait == 0) finishPreview();
    if (opened) follow();
    const bool entering = typedDone || cmdOpen || binding || snake.on;
    if (!opened && !entering) { menuUntil = 0; typing = false; return; }
    typing = entering; block();
    if (snake.on) { snakeDraw(accent(), aspectNow()); return; }
    if (opened) drawMenu();
    if (cmdOpen || (typedDone && !opened)) drawCommands();
}
void script() {
    importOldFiles(); lang::load(langFile()); load(); loadDead(); settings(false); meterSettings(false); profilesFile(false); refs(false); shellFile(false); loadMeter(); loadBanner(); positions(false);
    for (;;) { frame(); scriptWait(0); }
}
