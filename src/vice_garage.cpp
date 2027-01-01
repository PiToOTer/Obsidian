// OBSIDIAN (ex Vice Garage) : menu indépendant de Kerosene (plugin ViceHook). Mode histoire, hors ligne.
#include "main.h"
#include "natives.h"
#include "weaponlist.h"
#include "nativepictures.h"
#include "hash64.h"
#include "scenariolist.h"
#include "cliplist.h"
#include "spawnlist.h"
#include "placelist.h"
#include "landmarks.h"
#include "weatherlist.h"
#include "obsidian_lang.h"
#include <algorithm>
#include <atomic>
#include <mutex>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace {
#include "vehicles.inc"
#include "slots.inc"
#include "parts.inc"
struct Entry { std::string key, name, slot; };
struct Car { std::string name; uint64_t model; std::string plate; std::vector<uint32_t> parts; };
struct Row { std::string label; std::function<void()> ok; std::function<void(int)> move; std::string id; std::function<void()> view; uint32_t pic = 0; };
HMODULE self;
std::map<std::string, std::vector<Entry>> slots;
std::vector<uint32_t> before, slotBefore;
std::string curSlot;
float ux = 0.02f, uy = 0.05f, scale = 0.70f;
std::vector<uint32_t> previewParts;
bool previewExact = false, live = false;  // live : essai non valide sur la voiture
int previewWait = 0;
std::vector<uint32_t> trackers, pending;
bool trackersRead = false;
float previewDist = 7;
int group = 0;
uint64_t readModel = 0;
std::vector<Car> garage;
std::deque<DWORD> keys;
std::mutex keyLock;
std::atomic<ULONGLONG> menuUntil{0};  // le jeu est coupe tant que le menu donne signe de vie
std::string plate = "VICE  01", typed, prompt, message;
std::function<void(std::string)> typedDone;
Entity preview; uint64_t previewModel = 0;
int page = 0, sel = 0, side = -1, tab = 0, category = 0, rgbSlot = 1, messageFrames = 0, stable = 0;
bool inside = false, frozenOn = false;
std::string wanted, shown;
Entity frozen;
bool opened = false;
int banner = -1;

void wait(int ms);
std::string nameOf(const std::string& slot);
void say(const std::string& m) { message = m; messageFrames = 240; }
Vehicle current() { return PED::GET_VEHICLE_PED_IS_USING(PLAYER::PLAYER_PED_ID(), FALSE); }
uint64_t modelOf(Vehicle v) { return vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, v); }
uint32_t hex(const std::string& s) { return strtoul(s.c_str(), nullptr, 16); }
std::string field(const std::string& o, const char* k) {
    size_t p = o.find("\"" + std::string(k) + "\":");
    if (p == std::string::npos) return "";
    p += strlen(k) + 3;
    bool quoted = o[p] == '"'; if (quoted) ++p;
    std::string r;
    for (; p < o.size(); ++p) {
        if (quoted && o[p] == '\\' && p + 1 < o.size()) { r += o[++p]; continue; }
        if (quoted ? o[p] == '"' : (o[p] == ',' || o[p] == '}')) break;
        r += o[p];
    }
    return r;
}
std::vector<Entry> catalog(const char* kind) {
    static std::map<std::string, std::vector<Entry>> cache;
    if (!cache[kind].empty()) return cache[kind];
    std::vector<Entry> out;
    int n = catalogGet(kind, nullptr, 0);
    for (int i = 0; n == 0 && i < 60; ++i) { wait(500); n = catalogGet(kind, nullptr, 0); }
    if (n <= 0) return out;
    std::vector<char> buf(n + 1, 0);
    catalogGet(kind, buf.data(), n + 1);
    std::string s = buf.data();
    bool str = false; size_t start = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        if (str) { if (s[i] == '\\') ++i; else if (s[i] == '"') str = false; continue; }
        if (s[i] == '"') str = true;
        else if (s[i] == '{') start = i;
        else if (s[i] == '}') {
            std::string o = s.substr(start, i - start + 1);
            Entry e{field(o, "key"), field(o, "name"), field(o, "slot")};
            if (e.name.empty()) e.name = e.key;
            out.push_back(e);
        }
    }
    cache[kind] = out;
    return out;
}


std::vector<uint32_t> partsOf(Vehicle v) {
    uint32_t p[256]; int n = getVehicleParts(v, p, 256);
    return std::vector<uint32_t>(p, p + (n < 0 ? 0 : n > 256 ? 256 : n));
}
bool has(const std::vector<uint32_t>& v, uint32_t x) { for (uint32_t y : v) if (y == x) return true; return false; }
void applyParts(Vehicle v, const std::vector<uint32_t>& parts) {
    for (uint32_t p : partsOf(v)) if (!has(parts, p)) removeVehiclePart(v, p);
    std::vector<uint32_t> now = partsOf(v);
    for (uint32_t p : parts) if (!has(now, p)) addVehiclePart(v, p);  // seulement ce qui manque
}
void ask(const std::string& q, std::function<void(std::string)> done) { prompt = q; typed.clear(); typedDone = done; }

#include "weapons.inc"
#include "player.inc"
#include "world.inc"

// ---- Le jeu ne reagit pas tant que le menu est ouvert ----
void block() {
    for (int k : {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_BACK, VK_NUMPAD0, VK_NUMPAD2, VK_NUMPAD4, VK_NUMPAD5, VK_NUMPAD6, VK_NUMPAD8}) blockGameKey(k);
    menuUntil = GetTickCount64() + 3000;
    if (typing) blockGameInput(VH_BLOCK_KEYBOARD);  // seulement pendant une saisie
    holdGamePad(self, "Obsidian", 0x000F);  // croix directionnelle seule (telephone)
}
void freeze(bool on) {
    if (on == frozenOn) return;
    if (on) { Vehicle v = current(); frozen = v.valid() ? v : PLAYER::PLAYER_PED_ID(); }
    if (ENTITY::DOES_ENTITY_EXIST(frozen)) ENTITY::FREEZE_ENTITY_POSITION(frozen, on ? TRUE : FALSE);
    frozenOn = on;
}
void wait(int ms) { ULONGLONG end = GetTickCount64() + ms; do { block(); scriptWait(0); } while (GetTickCount64() < end); }

// ---- Fichier du garage ----
std::wstring file() {
    wchar_t p[600]; GetModuleFileNameW(self, p, 600);
    return std::wstring(p) + L".garage.txt";
}
void store() {
    FILE* f = _wfopen(file().c_str(), L"w");
    if (!f) return say("Ecriture impossible");
    for (const Car& c : garage) {
        fprintf(f, "%s|%llx|%s|", c.name.c_str(), (unsigned long long)c.model, c.plate.c_str());
        for (uint32_t p : c.parts) fprintf(f, " %x", p);
        fputc('\n', f);
    }
    fclose(f);
}
void load() {
    FILE* f = _wfopen(file().c_str(), L"r");
    if (!f) return;
    static char line[4096];
    while (fgets(line, sizeof line, f)) {
        std::string s = line;
        size_t a = s.find('|'), b = s.find('|', a + 1), c = s.find('|', b + 1);
        if (c == std::string::npos) continue;
        Car car{s.substr(0, a), strtoull(s.c_str() + a + 1, nullptr, 16), s.substr(b + 1, c - b - 1), {}};
        char* p = &line[c + 1];
        while (*p == ' ') { uint32_t id = strtoul(p, &p, 16); if (id) car.parts.push_back(id); }
        garage.push_back(car);
    }
    fclose(f);
}

// ---- Apercu ----
void clearPreview() {
    if (previewModel && ENTITY::DOES_ENTITY_EXIST(preview)) {
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(preview, TRUE, TRUE);
        ENTITY::DELETE_ENTITY((Any)&preview);
    }
    previewModel = 0; shown.clear();
}
void removeTrackers(Vehicle v) {
    if (!trackersRead) {
        for (const Entry& e : catalog("part")) if (nameOf(e.slot) == "Tracker") trackers.push_back(hex(e.key));
        trackersRead = !trackers.empty();
    }
    for (uint32_t p : partsOf(v)) if (has(trackers, p)) removeVehiclePart(v, p);
}
void phantom() {  // aucune collision : ni voitures, ni arbres, ni decor, ni joueur
    ENTITY::SET_ENTITY_COMPLETELY_DISABLE_COLLISION(preview, FALSE, FALSE);
    ENTITY::SET_ENTITY_COLLISION(preview, FALSE, FALSE, FALSE);
    ENTITY::SET_ENTITY_HAS_GRAVITY(preview, FALSE);
    ENTITY::SET_ENTITY_INVINCIBLE(preview, TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(preview, TRUE);
    ENTITY::SET_ENTITY_ALPHA(preview, 160, FALSE);
}
Vector3 smooth; bool smoothSet = false;
void follow() {
    if (!previewModel || !ENTITY::DOES_ENTITY_EXIST(preview)) return;
    Vector3 pos = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), TRUE), cam = CAM::GET_FINAL_RENDERED_CAM_COORD();
    float dx = pos.x - cam.x, dy = pos.y - cam.y, dz = pos.z + 0.6f - cam.z, len = sqrtf(dx * dx + dy * dy + dz * dz);
    if (len < 0.1f) return;
    float lift = previewDist * dz / len;
    pos.x += previewDist * dx / len; pos.y += previewDist * dy / len;
    pos.z += 1.6f + (lift < -0.8f ? -0.8f : lift);  // toujours au-dessus du sol
    float k = MISC::GET_FRAME_TIME() * 14; if (k > 1 || k <= 0) k = 1;
    if (!smoothSet) { smooth = pos; smoothSet = true; }
    smooth.x += (pos.x - smooth.x) * k; smooth.y += (pos.y - smooth.y) * k; smooth.z += (pos.z - smooth.z) * k;
    phantom();  // reaffirme a chaque image : le jeu peut la reactiver en posant des pieces
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(preview, smooth, FALSE, FALSE, FALSE, 0);
    ENTITY::SET_ENTITY_HEADING(preview, (GetTickCount64() % 12566) * 0.0005f);  // tourne doucement
}
void show(uint64_t model, const std::string& plateText, const std::vector<uint32_t>* parts) {
    clearPreview();
    Ped me = PLAYER::PLAYER_PED_ID();
    Vector3 pos = ENTITY::GET_ENTITY_COORDS(me, TRUE), cam = CAM::GET_FINAL_RENDERED_CAM_COORD();
    float dx = pos.x - cam.x, dy = pos.y - cam.y, len = sqrtf(dx * dx + dy * dy);
    if (len < 0.1f) { dx = 0; dy = 1; len = 1; }
    pos.x += 7 * dx / len; pos.y += 7 * dy / len;  // du cote ou regarde la camera
    float r = atan2f(-dx, dy);
    if (!spawnVehicle(model, pos, r + 1.2f, &preview)) return say("Apparition impossible (voir ViceHook.log)");
    previewModel = model;
    vehiclePlateSet(preview, plateText.c_str());
    previewExact = parts != nullptr;
    previewParts = parts ? *parts : std::vector<uint32_t>();
    previewWait = 8;  // les pieces sont posees quelques images plus tard, sans bloquer le menu
    phantom(); smoothSet = false;
}
void finishPreview() {
    previewWait = 0;
    if (!previewModel || !ENTITY::DOES_ENTITY_EXIST(preview)) return;
    if (previewExact) applyParts(preview, previewParts);
    removeTrackers(preview);
    ENTITY::SET_ENTITY_ALPHA(preview, 160, FALSE);
}
void drive() {
    if (!previewModel) return say("Aucun apercu");
    if (previewWait) finishPreview();
    ENTITY::RESET_ENTITY_ALPHA(preview);
    ENTITY::SET_ENTITY_COLLISION(preview, TRUE, TRUE, TRUE);
    ENTITY::SET_ENTITY_HAS_GRAVITY(preview, TRUE);
    ENTITY::SET_ENTITY_INVINCIBLE(preview, FALSE);
    ENTITY::FREEZE_ENTITY_POSITION(preview, FALSE);
    PED::SET_PED_INTO_VEHICLE(PLAYER::PLAYER_PED_ID(), preview, -1);
    if (frozenOn) { if (ENTITY::DOES_ENTITY_EXIST(frozen)) ENTITY::FREEZE_ENTITY_POSITION(frozen, FALSE); frozenOn = false; }
    previewModel = 0; shown.clear(); opened = false;
}

// ---- Custom ----
const SlotName* slotInfo(const std::string& raw) {
    std::string low = raw;
    uint32_t joaat = 0;
    for (char& c : low) { c = tolower((unsigned char)c); joaat += (unsigned char)c; joaat += joaat << 10; joaat ^= joaat >> 6; }
    joaat += joaat << 3; joaat ^= joaat >> 11; joaat += joaat << 15;
    for (const SlotName& n : SLOTS) if (n.hash == hex(raw) || n.hash == joaat || !_stricmp(n.name, raw.c_str())) return &n;
    return nullptr;
}
const struct Fr { const char* en; const char* fr; int group; } FRS[] = {
{"Pro Builds","Kits complets",0},
{"Primary Paint","Couleur principale",1},
{"Secondary Paint","Couleur secondaire",1},
{"Pearlescent / Third Paint","Couleur nacree",1},
{"Fourth Paint","Quatrieme couleur",1},
{"Fifth Paint","Cinquieme couleur",1},
{"Factory Paint","Peinture d'usine",1},
{"Primary Premix","Teinte principale prete",1},
{"Secondary Premix","Teinte secondaire prete",1},
{"Third Premix","Teinte nacree prete",1},
{"Fourth Premix","Quatrieme teinte prete",1},
{"Fifth Premix","Cinquieme teinte prete",1},
{"Paint Type","Type de peinture",1},
{"Livery / Wrap","Motif / covering",1},
{"Livery Layer 2","Motif, 2e couche",1},
{"Stickers","Autocollants",1},
{"Sticker","Autocollant",1},
{"Sticker Pack","Pack d'autocollants",1},
{"Badges","Ecussons",1},
{"Badge Stickers","Ecussons autocollants",1},
{"Plaques","Plaques decoratives",1},
{"Plate Style","Style de plaque",1},
{"Plate Text","Texte de plaque",1},
{"Sun Strip","Bandeau pare-soleil",1},
{"Windscreen Stickers","Autocollants pare-brise",1},
{"Side Window Stickers","Autocollants vitres",1},
{"Rear Window Stickers","Autocollants lunette",1},
{"Spoiler Stickers","Autocollants aileron",1},
{"Headlight Stickers","Autocollants phares",1},
{"Caliper Stickers","Autocollants etriers",1},
{"Window Tint (Front)","Vitres avant",1},
{"Window Tint (Rear)","Vitres arriere",1},
{"Windscreen Tint","Pare-brise",1},
{"Rear Windscreen Tint","Lunette arriere",1},
{"Factory Window Tint","Vitres d'usine",1},
{"Windows","Vitres",1},
{"Headlights","Phares",1},
{"Headlight Tint","Teinte des phares",1},
{"Tail Light Tint","Feux arriere",1},
{"Roof Lights","Feux de toit",1},
{"Light Bar","Rampe de phares",1},
{"Sirens","Sirenes",1},
{"Siren Sound","Son de sirene",1},
{"Dirt","Salete",1},
{"Wear","Usure",1},
{"Hood","Capot",2},
{"Trunk","Coffre",2},
{"Front Bumper","Pare-chocs avant",2},
{"Rear Bumper","Pare-chocs arriere",2},
{"Side Skirts","Bas de caisse",2},
{"Spoiler","Aileron",2},
{"Fenders","Ailes",2},
{"Roof","Toit",2},
{"Exhaust","Pot d'echappement",2},
{"Bull Bars","Pare-buffle",2},
{"Bodywork","Carrosserie",2},
{"Doors","Portieres",2},
{"Trim","Finitions",2},
{"Styling","Style",2},
{"Aerials","Antennes",2},
{"Aero","Aerodynamique",2},
{"Air Intakes","Prises d'air",2},
{"Exterior Props","Accessoires exterieurs",2},
{"Snorkel","Snorkel",2},
{"Truck Bed","Benne",2},
{"Factory Truck Bed","Benne d'origine",2},
{"Cargo","Chargement",2},
{"Towing","Remorquage",2},
{"Curb Feelers","Tiges de trottoir",2},
{"Flag","Drapeau",2},
{"Engine","Moteur",3},
{"Engine Tune","Reglage moteur",3},
{"Brakes","Freins",3},
{"Brake Sets","Kit de freins",3},
{"Brake Discs","Disques de frein",3},
{"Transmission","Boite de vitesses",3},
{"Drivetrain","Transmission aux roues",3},
{"Suspension","Suspension",3},
{"Factory Suspension","Suspension d'origine",3},
{"Ride Height (Front)","Hauteur avant",3},
{"Ride Height (Rear)","Hauteur arriere",3},
{"Nitrous / Boost","Nitro / turbo",3},
{"Body Armour","Blindage",3},
{"Tyre Armour","Pneus blindes",3},
{"Tire Grip","Adherence des pneus",3},
{"Weight","Poids",3},
{"Race Prep","Preparation course",3},
{"Spec Level","Niveau de preparation",3},
{"Air Filter","Filtre a air",3},
{"Camshafts","Arbres a cames",3},
{"Cylinder Head","Culasse",3},
{"Pistons","Pistons",3},
{"Valves","Soupapes",3},
{"Ignition","Allumage",3},
{"Induction","Admission",3},
{"Intake Manifold","Collecteur d'admission",3},
{"Exhaust Manifold","Collecteur d'echappement",3},
{"Performance Exhaust","Echappement sport",3},
{"Fuel System","Carburant",3},
{"Cooling","Refroidissement",3},
{"Chassis","Chassis",3},
{"Steering Rack","Direction",3},
{"Exhaust Flames","Flammes d'echappement",3},
{"Rims","Jantes",4},
{"Factory Rims","Jantes d'origine",4},
{"Rim Lights","Neons de jantes",4},
{"Rim Colorway","Couleur des jantes",4},
{"Rim Livery","Motif des jantes",4},
{"Rim Paint Type","Peinture des jantes",4},
{"Rim Cap Stickers","Logo des jantes",4},
{"Center Caps","Caches-moyeux",4},
{"Rim Size","Taille des jantes",4},
{"Rim Size (Front)","Taille jantes avant",4},
{"Rim Size (Rear)","Taille jantes arriere",4},
{"Rim Offset","Deport",4},
{"Rim Offset (Front)","Deport avant",4},
{"Rim Offset (Rear)","Deport arriere",4},
{"Wheel Size","Taille des roues",4},
{"Wheel Size (Front)","Taille roues avant",4},
{"Wheel Size (Rear)","Taille roues arriere",4},
{"Wheel Width","Largeur des roues",4},
{"Wheel Width (Front)","Largeur avant",4},
{"Wheel Width (Rear)","Largeur arriere",4},
{"Wheel Spacing","Elargisseurs",4},
{"Wheel Spacing (Front)","Elargisseurs avant",4},
{"Wheel Spacing (Rear)","Elargisseurs arriere",4},
{"Track Width","Voie",4},
{"Track Width (Front)","Voie avant",4},
{"Track Width (Rear)","Voie arriere",4},
{"Camber","Carrossage",4},
{"Camber (Front)","Carrossage avant",4},
{"Camber (Rear)","Carrossage arriere",4},
{"Tires","Pneus",4},
{"Tires (Rear)","Pneus arriere",4},
{"Tire Sidewall","Flancs de pneus",4},
{"Tire Lettering","Lettrage des pneus",4},
{"Tire Tread","Sculpture des pneus",4},
{"Calipers","Etriers de frein",4},
{"Caliper Angle (Front)","Angle etriers avant",4},
{"Caliper Angle (Rear)","Angle etriers arriere",4},
{"Interior","Interieur",5},
{"Interior Layout","Agencement",5},
{"Interior Colorway","Couleur interieure",5},
{"Interior Props","Accessoires interieurs",5},
{"Interior Sirens","Sirenes interieures",5},
{"Seats","Sieges",5},
{"Steering Wheel","Volant",5},
{"Steering Wheel Stickers","Autocollants volant",5},
{"Radio","Radio",5},
{"Speakers","Enceintes",5},
{"Engine Bay Layout","Compartiment moteur",5},
{"Engine Bay Colorway","Couleur compartiment moteur",5},
};
const char* MENUS[] = {"Kits complets","Apparence","Carrosserie","Performance","Roues","Interieur"};
const Fr* frenchSearch(const std::string& slot);
const Fr* french(const std::string& slot) {  // memorise : evite de tout rechercher a chaque image
    static std::map<std::string, const Fr*> seen;
    auto it = seen.find(slot);
    if (it != seen.end()) return it->second;
    return seen[slot] = frenchSearch(slot);
}
const Fr* frenchSearch(const std::string& slot) {
    std::string raw = slot.rfind("Peinture ", 0) == 0 ? slot.substr(9) : slot;
    const SlotName* n = slotInfo(raw);
    if (n) for (const Fr& f : FRS) if (!strcmp(f.en, n->name)) return &f;
    return nullptr;
}
// Emplacements sans effet visible : ils ne sont plus proposes.
bool useless(const std::string& slot) {
    const SlotName* n = slotInfo(slot.rfind("Peinture ", 0) == 0 ? slot.substr(9) : slot);
    if (!n) return false;
    for (const char* x : {"Tracker", "Dirt", "Wear", "Wear Lock", "Damage Scale", "Radio", "Speakers", "Siren Sound", "Spec Level",
            "Weight", "Tire Grip", "Tyre Armour", "Body Armour", "Air Filter", "Camshafts", "Cylinder Head", "Pistons", "Valves",
            "Ignition", "Intake Manifold", "Exhaust Manifold", "Fuel System", "Cooling", "Steering Rack", "Drivetrain",
            "Engine Tune", "Animscript Boat Radar", "Animscript Boat Wind", "Tire Removal", "Boat Number Removal"})
        if (!strcmp(n->name, x)) return true;
    return false;
}
int groupOf(const std::string& slot) {
    if (useless(slot)) return -1;
    if (const Fr* f = french(slot)) return f->group;
    const SlotName* n = slotInfo(slot);
    return 1;
}
std::string nameOf(const std::string& slot) {
    if (const Fr* f = french(slot)) return f->fr;
    if (const SlotName* n = slotInfo(slot)) return n->name;
    return slot.rfind("Peinture ", 0) == 0 ? "Autre couleur " + slot.substr(9) : slot;
}
void readParts() {
    Vehicle v = current();
    if (!v.valid()) return say("Montez dans une voiture");
    say("Lecture des pieces...");
    slots.clear();
    for (const char* kind : {"paint", "part"})
        for (const Entry& e : catalog(kind))
            if (vehicleModFits(v, hex(e.key)) == 1)
                slots[std::string(strcmp(kind, "paint") ? "" : "Peinture ") + e.slot].push_back(e);
    before = partsOf(v); readModel = modelOf(v);
    say(slots.empty() ? "Aucune piece (voir ViceHook.log)" : "Atelier pret");
}
void restore() { Vehicle v = current(); if (v.valid() && modelOf(v) == readModel) applyParts(v, before); }
void fit(const std::string& slot, uint32_t id) {  // id 0 : sans piece
    Vehicle v = current();
    if (!v.valid()) return;
    for (const Entry& e : slots[slot]) if (hex(e.key) != id && has(partsOf(v), hex(e.key))) removeVehiclePart(v, hex(e.key));
    if (id) addVehiclePart(v, id);
}
std::vector<uint32_t> withSlot(std::vector<uint32_t> base, const std::string& slot, uint32_t id) {
    std::vector<uint32_t> out;
    for (uint32_t p : base) {
        bool same = false;
        for (const Entry& e : slots[slot]) same |= hex(e.key) == p;
        if (!same) out.push_back(p);
    }
    if (id) out.push_back(id);
    return out;
}
// Essai sur la vraie voiture : Entree garde, Retour remet l'etat d'avant.
std::vector<uint32_t> dead;
uint32_t checkId = 0; int checkWait = 0; std::vector<uint32_t> checkBefore;
std::wstring deadFile() { return file() + L".masque"; }
void loadDead() {
    FILE* f = _wfopen(deadFile().c_str(), L"r");
    if (!f) return;
    unsigned id; while (fscanf(f, "%x", &id) == 1) dead.push_back(id);
    fclose(f);
}
void checkEffect() {
    if (!checkWait || --checkWait) return;
    Vehicle v = current();
    if (!v.valid() || modelOf(v) != readModel) return;
    std::vector<uint32_t> now = partsOf(v);
    if (now.size() != checkBefore.size()) return;
    for (uint32_t p : now) if (!has(checkBefore, p)) return;
    dead.push_back(checkId);
    if (FILE* f = _wfopen(deadFile().c_str(), L"a")) { fprintf(f, "%x\n", checkId); fclose(f); }
    say("Sans effet sur cette voiture : piece retiree de la liste");
}
void revert() {
    if (!live) return;
    Vehicle v = current();
    if (v.valid() && modelOf(v) == readModel) applyParts(v, slotBefore);
    live = false; pending.clear();
}
void tryParts(const std::vector<uint32_t>& parts) {
    Vehicle v = current();
    if (!v.valid() || modelOf(v) != readModel) return;
    live = true; applyParts(v, parts);
}
uint32_t fitted(const std::string& slot) {
    for (const Entry& e : slots[slot]) if (has(slotBefore, hex(e.key))) return hex(e.key);
    return 0;
}
void openSlot(const std::string& slot) {
    revert(); clearPreview();
    Vehicle v = current();
    if (!v.valid()) return;
    slotBefore = partsOf(v); curSlot = slot; page = 2; stable = 0;
    sel = 0;  // le curseur part sur la piece deja posee, pour ne rien changer en ouvrant
    uint32_t now = fitted(slot);
    wanted = "p0";
    int row = 0;
    for (size_t i = 0; i < slots[slot].size(); ++i) {
        if (has(dead, hex(slots[slot][i].key))) continue;
        ++row;
        if (now && hex(slots[slot][i].key) == now) { sel = row; wanted = "p" + slots[slot][i].key; }
    }
    shown = wanted;
}
void cleanSkin() {
    revert();
    Vehicle v = current();
    if (!v.valid()) return;
    for (auto& s : slots) {
        std::string n = nameOf(s.first);
        if (n.find("utocollant") == std::string::npos && n.find("Motif") == std::string::npos) continue;
        for (const Entry& e : s.second) if (has(partsOf(v), hex(e.key))) removeVehiclePart(v, hex(e.key));
    }
    say("Motifs et autocollants retires");
}
// Aleatoire : apparence seulement, sans roues surdimensionnees ni pieces qui changent le chassis.
bool safeForRandom(const std::string& slot) {
    std::string n = nameOf(slot);
    if (slot.rfind("Peinture ", 0) == 0) return true;
    for (const char* ok : {"Motif / covering", "Autocollants", "Capot", "Coffre", "Pare-chocs avant", "Pare-chocs arriere",
                           "Bas de caisse", "Aileron", "Ailes", "Toit", "Pot d'echappement", "Jantes", "Phares"})
        if (n == ok) return true;
    return false;
}
void randomise() {
    Vehicle v = current();
    if (slots.empty() || !v.valid()) return;
    if (!live) slotBefore = partsOf(v);
    pending = slotBefore;
    for (auto& s : slots) {
        if (!safeForRandom(s.first)) continue;
        std::vector<uint32_t> ok;
        for (const Entry& e : s.second) {
            float size = 0, width = 0; uint32_t id = hex(e.key);
            vehiclePartValue(id, VH_PART_WHEEL_SIZE, &size); vehiclePartValue(id, VH_PART_WHEEL_WIDTH, &width);
            if (fabsf(size) < 0.01f && fabsf(width) < 0.01f) ok.push_back(id);
        }
        if (!ok.empty()) pending = withSlot(pending, s.first, ok[rand() % ok.size()]);
    }
    tryParts(pending);
    say("Essai : Garder pour valider, Retour pour annuler");
}

// ---- Enregistrement ----
void saveCar() {
    Vehicle v = current();
    if (!v.valid()) return say("Montez dans une voiture pour l'enregistrer");
    uint64_t model = modelOf(v);
    std::string name = "Voiture";
    for (const Model& m : MODELS) if (m.key == model) { name = m.name; break; }
    name += " " + std::to_string(garage.size() + 1);
    char pl[9] = ""; vehiclePlateGet(v, pl, 9);
    garage.push_back({name, model, pl, partsOf(v)}); store();
    say("Enregistree dans Mes voitures : " + name);
}

// ---- Compteur ----
// L'image du fond est dans le mod ; elle est ecrite a cote de lui au premier lancement (et peut y etre remplacee).
asm(".section .rdata,\"dr\"\n"
    ".globl obsidian_meter_png\nobsidian_meter_png:\n.incbin \"Obsidian_compteur.png\"\n"
    ".globl obsidian_meter_end\nobsidian_meter_end:\n.byte 0\n.text\n");
extern "C" const unsigned char obsidian_meter_png[], obsidian_meter_end[];
const float METER_X = 0.90f, METER_Y = 0.80f;
bool meter = false;
float meterX = METER_X, meterY = METER_Y, meterSize = 1.0f, meterAlpha = 0.9f;
int meterTex = -1;
void meterSettings(bool write) {
    FILE* f = _wfopen((file() + L".compteur").c_str(), write ? L"w" : L"r");
    if (!f) return;
    int on = meter; float x, y, z, a;
    if (write) fprintf(f, "%d %f %f %f %f", on, meterX, meterY, meterSize, meterAlpha);
    else if (fscanf(f, "%d %f %f %f %f", &on, &x, &y, &z, &a) == 5 && x >= 0 && x <= 1 && y >= 0 && y <= 1 && z >= 0.4f && z <= 2.5f && a >= 0.2f && a <= 1) {
        meter = on != 0; meterX = x; meterY = y; meterSize = z; meterAlpha = a;
    }
    fclose(f);
}
void meterNudge(float& v, float d, float lo, float hi) { v += d; v = v < lo ? lo : v > hi ? hi : v; meterSettings(true); }
void loadMeter() {
    wchar_t p[600]; GetModuleFileNameW(self, p, 600);
    std::wstring png = p; png = png.substr(0, png.find_last_of(L"\\/") + 1) + L"Obsidian_compteur.png";
    if (GetFileAttributesW(png.c_str()) == INVALID_FILE_ATTRIBUTES)
        if (FILE* f = _wfopen(png.c_str(), L"wb")) { fwrite(obsidian_meter_png, 1, obsidian_meter_end - obsidian_meter_png, f); fclose(f); }
    char u[1200] = "";
    WideCharToMultiByte(CP_UTF8, 0, png.c_str(), -1, u, sizeof u, nullptr, nullptr);
    meterTex = createTexture(u);
}
// Chiffres a 7 segments, en pixels de l'image (512 x 512), releves sur le chiffre des unites.
struct Segment { int n; float xy[12]; };
const Segment SEGMENTS[7] = {
    {4, {296.3f, 205, 351.3f, 205, 339.3f, 218.8f, 306.8f, 218.8f}},                                          // haut
    {5, {355.5f, 210, 351.3f, 251.3f, 348.3f, 254.3f, 338.8f, 245.5f, 341.5f, 220}},                          // haut droite
    {6, {348.8f, 258.8f, 350.8f, 261.3f, 346.8f, 302.5f, 344.5f, 304.3f, 333.8f, 292.5f, 336.5f, 267.5f}},    // bas droite
    {6, {297, 294.5f, 331.8f, 294.5f, 342, 305.8f, 339.5f, 308, 288, 308, 285.8f, 305.8f}},                   // bas
    {5, {289.5f, 258.8f, 299, 267.5f, 295.8f, 292.5f, 284.5f, 304.3f, 282, 301.3f}},                          // bas gauche
    {5, {293, 209.5f, 303.8f, 220, 301.3f, 245.5f, 290, 254.5f, 287.3f, 251.3f}},                             // haut gauche
    {6, {304, 250, 335.8f, 250, 344.5f, 256.3f, 335.3f, 263, 300.3f, 263, 294.3f, 256.3f}},                   // milieu
};
const unsigned char DIGITS[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
void speedometer() {
    Vehicle v = current();
    const bool preview = opened && inside && side == 4;  // visible meme a pied pendant le reglage
    if (!meter || (!v.valid() && !preview)) return;
    const float kmh = v.valid() ? ENTITY::GET_ENTITY_SPEED(v) * 3.6f : 120.0f;
    float aspect = 16.0f / 9.0f;
    HWND w = GetForegroundWindow(); RECT rc;
    if (w && GetClientRect(w, &rc) && rc.bottom) aspect = (float)rc.right / rc.bottom;
    const float unit = 0.26f * meterSize / 512;  // un pixel de l'image, en hauteur d'ecran
    auto X = [&](float x) { return meterX + (x - 256) * unit / aspect; };
    auto Y = [&](float y) { return meterY + (y - 257) * unit; };
    auto tint = [](uint32_t rgb, float a) { return rgb << 8 | (uint32_t)(255 * a * meterAlpha + 0.5f); };
    const uint32_t CYAN = 0x27F5F5, RED = 0xFF2B55;
    if (meterTex >= 0) drawImage(meterTex, X(0), Y(0), 512 * unit / aspect, 512 * unit, meterAlpha);
    // 50 traits, un tous les 6 km/h : ils s'allument avec la vitesse, le dernier en douceur.
    for (int i = 0; i < 50; ++i) {
        const float lit = kmh / 6 - i + (i == 0 ? 1 : 0);
        if (lit <= 0) break;
        const float k = lit > 1 ? 1 : lit, deg = 264.0f - 6 * i, a = deg * 0.0174533f;
        const bool big = i % 5 == 4;
        const float in = big ? 163.0f : 178.0f, out = 193.0f, wide = big ? 5.5f : 3.0f;
        const uint32_t c = deg < 89 ? RED : CYAN;
        auto line = [&](float grow, float alpha) {
            drawLine(X(256 + cosf(a) * (in - grow)), Y(257 - sinf(a) * (in - grow)), X(256 + cosf(a) * (out + grow)), Y(257 - sinf(a) * (out + grow)), (wide + 2 * grow) * unit, tint(c, alpha * k));
        };
        line(4, 0.10f); line(2, 0.18f); line(0, 1.0f);  // halo puis trait
    }
    int n = (int)(kmh + 0.5f); if (n < 0) n = 0; if (n > 999) n = 999;
    const int count = n > 99 ? 3 : n > 9 ? 2 : 1;
    const float pitch = 77.75f;
    for (int d = 0; d < count; ++d, n /= 10) {  // des unites vers les centaines, le nombre reste centre
        const float shift = -pitch * d - pitch * (3 - count) / 2;
        for (int g = 0; g < 7; ++g) {
            if (!(DIGITS[n % 10] >> g & 1)) continue;
            const Segment& seg = SEGMENTS[g];
            float mx = 0, my = 0;
            for (int i = 0; i < seg.n; ++i) { mx += seg.xy[2 * i] / seg.n; my += seg.xy[2 * i + 1] / seg.n; }
            auto poly = [&](float grow, float alpha) {
                float xy[12];
                for (int i = 0; i < seg.n; ++i) {
                    const float dx = seg.xy[2 * i] - mx, dy = seg.xy[2 * i + 1] - my;
                    xy[2 * i] = X(mx + dx + (dx > 0 ? grow : -grow) + shift); xy[2 * i + 1] = Y(my + dy + (dy > 0 ? grow : -grow));
                }
                drawPoly(xy, seg.n, tint(CYAN, alpha));
            };
            poly(5, 0.08f); poly(2.5f, 0.14f); poly(0, 1.0f);
        }
    }
}

// Nom de l'equipement, jamais un numero brut
std::string partName(const Entry& e, size_t index) {
    if (!e.name.empty() && e.name != e.key && e.name.find_first_not_of("0123456789 ") != std::string::npos) return e.name;
    uint32_t id = hex(e.key);
    const PartName* end = PARTS + sizeof PARTS / sizeof *PARTS;
    const PartName* p = std::lower_bound(PARTS, end, id, [](const PartName& a, uint32_t b) { return a.id < b; });
    if (p != end && p->id == id) return p->name;
    return nameOf(curSlot) + " " + std::to_string(index + 1);
}

void settings(bool write) {
    FILE* f = _wfopen((file() + L".ini").c_str(), write ? L"w" : L"r");
    if (!f) return;
    if (write) fprintf(f, "%f %f %f", ux, uy, scale);
    else if (fscanf(f, "%f %f %f", &ux, &uy, &scale) != 3) { ux = 0.02f; uy = 0.05f; scale = 0.70f; }
    fclose(f);
}
void nudge(float& v, float d, float lo, float hi) { v += d; v = v < lo ? lo : v > hi ? hi : v; settings(true); }

// ---- Langue ----
std::wstring langFile() { return file() + L".langue"; }
void setLang(int id) { if (!lang::set(id, langFile())) say("Ecriture impossible"); }

// ---- Profils ---- un profil garde toutes les options du mod, le compteur et la position du menu.
struct Profile { std::string name; std::map<std::string, int> values; };
std::vector<Profile> profiles;
int profile = 0; std::string activeProfile;
std::vector<Option> options() {
    std::vector<Option> o;
    // Les pages du menu inscrivent elles-memes leurs options.
    const int keep = page; std::vector<Row> none; collect = &o;
    const int pages[][2] = {{15, 0}, {30, 1}, {30, 2}, {30, 3}, {30, 4}, {30, 5}, {30, 12}, {31, 1}, {31, 3}, {31, 4}, {31, 5}, {31, 6}, {32, 1}, {32, 2}, {32, 5}};
    for (auto& p : pages) { page = p[1]; worldRows(p[0], none); }
    collect = nullptr; page = keep;
    auto flag = [&](const char* key, bool* v) { o.push_back({key, [v] { return (int)*v; }, [v](int x) { *v = x != 0; }}); };
    auto value = [&](const char* key, int* v, int lo, int hi) { o.push_back({key, [v] { return *v; }, [=](int x) { if (x >= lo && x <= hi) *v = x; }}); };
    auto real = [&](const char* key, float* v, float lo, float hi) { o.push_back({key, [v] { return (int)lroundf(*v * 1000); }, [=](int x) { const float f = x / 1000.0f; if (f >= lo && f <= hi) *v = f; }}); };
    flag("Balles explosives", &fxBoom); flag("Balles incendiaires", &fxFire); flag("Canon a voitures", &fxCars); flag("Tuer en un tir", &fxOne);
    flag("Munitions infinies", &fxAmmo); flag("Explosion geante", &fxNuke); flag("Viseur laser", &fxLaser); flag("Lance-billets", &fxMoney);
    flag("Frappe aerienne", &fxStrike); flag("Tir explosif disperse", &fxSpread); flag("Pistolet a gravite", &fxGrab);
    o.push_back({"Portal gun", [] { return (int)fxPortal; }, [](int x) { if ((x != 0) != fxPortal) setPortal(x != 0); }});
    value("Type d'explosion", &boomType, 0, 39); value("Canon", &carKind, 0, 8); value("Vitesse du canon", &carSpeed, 20, 200);
    value("Pistolet special", &gunMode, 0, 12); value("Mod d'arme", &fxMod, 0, MODCOUNT); value("Arme des gardes", &guardGun, 0, 1); value("Si on m'attaque", &wPunish, 0, 4);
    o.push_back({"Gravite", [] { return wGravity; }, [](int x) { if (x < 0 || x > 3 || x == wGravity) return; wGravity = x; MISC::SET_GRAVITY_LEVEL(x); }});
    // Heure et meteo : seulement si le joueur les a imposees (-1 : laisser celles du jeu).
    o.push_back({"Heure", [] { return wFreezeClock ? wHour : -1; }, [](int x) { if (x < 0 || x > 23) return; wHour = x; CLOCK::SET_CLOCK_TIME(x, 0, 0, FALSE); }});
    o.push_back({"Meteo", [] { return wWeatherSet ? wWeather : -1; }, [](int x) {
        if (x >= (int)(sizeof kWeatherTypes / sizeof *kWeatherTypes)) return;
        if (x < 0) { if (wWeatherSet) { wWeatherSet = false; MISC::CLEAR_WEATHER_TYPE_PERSIST(); } return; }
        wWeather = x; wWeatherSet = true; MISC::SET_WEATHER_TYPE(joaat32(kWeatherTypes[x].name), TRUE, TRUE, TRUE, 0.0f, TRUE, FALSE); }});
    // Police en dernier : "never wanted" et le niveau de recherche s'excluent.
    o.push_back({"Never wanted", [] { return (int)neverWanted; }, [](int x) { if (x || neverWanted) setNeverWanted(x != 0); }});
    o.push_back({"Niveau de recherche", [] { return pLockWanted && !neverWanted ? pWanted : 0; }, [](int x) { if (x < 0 || x > 5 || x == pWanted) return; pWanted = x; if (x) setWanted(x); }});
    flag("Compteur", &meter); real("Compteur x", &meterX, 0, 1); real("Compteur y", &meterY, 0, 1);
    real("Compteur taille", &meterSize, 0.5f, 2); real("Compteur opacite", &meterAlpha, 0.3f, 1);
    real("Menu x", &ux, 0, 0.74f); real("Menu y", &uy, 0.01f, 0.45f); real("Menu taille", &scale, 0.5f, 1);
    return o;
}
void profilesFile(bool write) {
    FILE* f = _wfopen((file() + L".profils").c_str(), write ? L"w" : L"r");
    if (!f) { if (write) say("Ecriture impossible"); return; }
    if (write) {
        for (const Profile& p : profiles) {
            fprintf(f, "[%s]\n", p.name.c_str());
            for (const auto& v : p.values) fprintf(f, "%s=%d\n", v.first.c_str(), v.second);
        }
    } else {
        char line[256];
        while (fgets(line, sizeof line, f)) {
            std::string s = line; while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
            const size_t eq = s.rfind('=');
            if (s.size() > 2 && s[0] == '[' && s.back() == ']') profiles.push_back({s.substr(1, s.size() - 2), {}});
            else if (eq != std::string::npos && !profiles.empty()) profiles.back().values[s.substr(0, eq)] = atoi(s.c_str() + eq + 1);
        }
    }
    fclose(f);
}
void profileSave(int i) {
    profiles[i].values.clear();
    for (const Option& o : options()) profiles[i].values[o.key] = o.get();
    activeProfile = profiles[i].name; profilesFile(true);
    say("Profil enregistre : " + profiles[i].name);
}
void profileLoad(int i) {
    const Profile p = profiles[i];
    for (const Option& o : options()) { auto v = p.values.find(o.key); if (v != p.values.end()) o.set(v->second); }
    settings(true); meterSettings(true);
    activeProfile = p.name; say("Profil charge : " + p.name);
}
// Nom tape au clavier : 24 lettres au plus, sans espaces autour. Vide si le nom est refuse.
std::string profileName(std::string t, int self) {
    t = t.substr(0, 24);
    const size_t a = t.find_first_not_of(' '), b = t.find_last_not_of(' ');
    t = a == std::string::npos ? "" : t.substr(a, b - a + 1);
    if (t.empty()) { say("Nom vide"); return t; }
    for (int i = 0; i < (int)profiles.size(); ++i) if (i != self && profiles[i].name == t) { say("Ce nom existe deja"); return ""; }
    return t;
}
void profileRows(std::vector<Row>& r) {
    auto act = [&](const std::string& label, std::function<void()> f) { r.push_back({label, f, nullptr, "", nullptr}); };
    if (page == 0) {
        act("Creer un profil", [] { ask("Nom du profil", [](std::string t) {
            t = profileName(t, -1); if (t.empty()) return;
            profiles.push_back({t, {}}); profileSave((int)profiles.size() - 1); }); });
        for (int i = 0; i < (int)profiles.size(); ++i)
            act(profiles[i].name + (profiles[i].name == activeProfile ? " : ACTIF" : "") + "  >", [i] { profile = i; page = 1; sel = 0; });
        return;
    }
    if (profile >= (int)profiles.size()) { page = 0; sel = 0; return profileRows(r); }
    act("Charger ce profil", [] { profileLoad(profile); });
    act("Enregistrer les options actuelles", [] { profileSave(profile); });
    act("Renommer : " + profiles[profile].name, [] {
        const int i = profile;
        ask("Nouveau nom", [i](std::string t) {
            t = profileName(t, i); if (t.empty() || i >= (int)profiles.size()) return;
            if (activeProfile == profiles[i].name) activeProfile = t;
            profiles[i].name = t; profilesFile(true); say("Profil renomme : " + t); });
        typed = profiles[i].name; });
    act("Supprimer ce profil", [] { const int i = profile; ask("Tapez OUI", [i](std::string t) {
        if ((t != "OUI" && t != "YES") || i >= (int)profiles.size()) return;
        if (activeProfile == profiles[i].name) activeProfile.clear();
        profiles.erase(profiles.begin() + i); profilesFile(true); page = 0; sel = 0; say("Profil supprime"); }); });
}

// ---- Ancien nom ---- le mod s'appelait ViceGarage.asi : on recopie ses fichiers la premiere fois, sans toucher aux originaux.
void importOldFiles() {
    const std::wstring now = file();
    const size_t cut = now.find_last_of(L"\\/") + 1;
    const std::wstring old = now.substr(0, cut) + L"ViceGarage.asi.garage.txt";
    if (!_wcsicmp(old.c_str(), now.c_str())) return;
    for (const wchar_t* end : {L"", L".ini", L".masque", L".armes", L".positions"})
        CopyFileW((old + end).c_str(), (now + end).c_str(), TRUE);  // TRUE : ne remplace jamais un fichier existant
}

// ---- Pages ----
void showModel(const Model& m) {
    std::vector<uint32_t> none;
    show(m.key, plate, nullptr);
    if (m.preset && previewModel) addVehiclePart(preview, m.preset);
}
std::vector<Row> rows() {
    std::vector<Row> r;
    auto act = [&](const std::string& label, std::function<void()> f) { r.push_back({label, f, nullptr, "", nullptr}); };
    if (side == -1) {
        act("Faire apparaitre  >", [] { side = 0; page = 0; sel = 0; });
        act("Personnalisation  >", [] {
            Vehicle v = current();
            if (!v.valid()) return say("Montez dans une voiture");
            if (slots.empty() || modelOf(v) != readModel) { slots.clear(); readParts(); }
            side = 1; page = 0; sel = 0; });
        act("Reparer et laver", [] {
            Vehicle v = current();
            if (!v.valid()) return say("Montez dans une voiture");
            VEHICLE::SET_VEHICLE_FIXED(v); VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, 0.0f); GRAPHICS::WASH_DECALS_FROM_VEHICLE(v, 1.0f);
            say("Voiture reparee et lavee");
        });
        act("Conduite  >", [] { side = 2; page = 0; sel = 0; });
        act("Mes voitures  >", [] { side = 3; page = 0; sel = 0; });
    }
    if (side == 10) {
        act("Prendre une arme  >", [] { side = 11; page = 0; sel = 0; });
        act("Armurerie  >", [] { side = 12; page = 0; sel = 0; if (!armed) nextArmed(0); });
        act("Fun  >", [] { side = 13; page = 0; sel = 0; });
        act("Mods d'armes  >", [] { side = 14; page = 0; sel = 0; });
        act("Options de tir  >", [] { side = 15; page = 0; sel = 0; });
        act("Enregistrer mes armes sorties", [] { saveLoadout(file() + L".armes"); });
        act("Reprendre mes armes enregistrees", [] { loadLoadout(file() + L".armes"); });
        act("Munitions au max (toutes les armes sorties)", [] { for (const VhAmmo& a : held()) pedAmmoSet(PLAYER::PLAYER_PED_ID(), a.weapon, a.magazineSize, 9999); say("Munitions remplies"); });
    }
    if (side == 11 && page == 0) {
        for (int g = 0; g < (int)(sizeof kWeapons / sizeof *kWeapons); ++g)
            act(std::string(WGROUPS[g]) + "  >", [g] { wgroup = g; page = 1; sel = 0; });
        act("Tout prendre (armes a feu)", [] { for (int g = 0; g < 9; ++g) for (int i = 0; i < kWeapons[g].count; ++i) giveWeapon(PLAYER::PLAYER_PED_ID(), kWeapons[g].weapons[i].key); say("Armes recues"); });
    }
    if (side == 11 && page == 1)
        for (int i = 0; i < kWeapons[wgroup].count; ++i) {
            uint32_t key = kWeapons[wgroup].weapons[i].key;
            r.push_back({kWeapons[wgroup].weapons[i].name, [key] { give(key); }, nullptr, "", nullptr, key});
        }
    if (side == 12) {
        r.push_back({"Arme : < " + (armed ? weaponName(armed) : std::string("aucune")) + " >", nullptr, [](int d) { nextArmed(d); }, "", nullptr, armed});
        r.push_back({"Remplir les munitions", [] { fill(9999); }, nullptr, "", nullptr, armed});
        r.push_back({"Chargeur seul (sans reserve)", [] { fill(0); }, nullptr, "", nullptr, armed});
        struct S { const char* fr; const char* stat; };
        for (S st : {S{"Dispersion", "accuracy_spread"}, S{"Recul maximum", "recoil_accuracy_max"},
                     S{"Duree du recul", "recoil_error_time"}, S{"Recuperation", "recoil_recovery_rate"}}) {
            float x = 0; bool ok = armed && weaponStatGet(armed, st.stat, &x);
            char t[64]; if (ok) snprintf(t, sizeof t, "%s : < %.2f >", st.fr, x); else snprintf(t, sizeof t, "%s : indisponible", st.fr);
            r.push_back({t, nullptr, [st](int d) { float x; if (armed && weaponStatGet(armed, st.stat, &x)) {
                x = d > 0 ? x * 1.25f + 0.05f : (x - 0.05f) / 1.25f; weaponStatSet(armed, st.stat, x < 0 ? 0 : x > 100 ? 100 : x); } }, "", nullptr, armed});
        }
        r.push_back({"Precision parfaite, sans recul", [] { if (armed) { weaponStatSet(armed, "accuracy_spread", 0); weaponStatSet(armed, "recoil_accuracy_max", 0); weaponStatSet(armed, "recoil_error_time", 0); say("Applique"); } }, nullptr, "", nullptr, armed});
        r.push_back({"Reglages d'origine", [] { if (armed) { weaponStatClear(armed, nullptr); say("Arme d'origine"); } }, nullptr, "", nullptr, armed});
    }
    worldRows(side, r);
    if (side == 14)
        for (int i = 0; i < MODCOUNT; ++i)
            act(std::string(MODS[i]) + (fxMod == i + 1 ? " : ACTIF" : ""), [i] { fxMod = fxMod == i + 1 ? 0 : i + 1; marked = false; });
    if (side == 13) {
        auto flip = [&](const char* label, bool* v) { act(std::string(label) + (*v ? " : OUI" : " : non"), [v] { *v = !*v; }); };
        act(std::string("Portal gun") + (fxPortal ? " : OUI" : " : non"), [] { setPortal(!fxPortal); });
        r.back().pic = PORTALPIC;
        flip("Balles explosives", &fxBoom);
        flip("Balles incendiaires", &fxFire);
        flip("Canon a voitures", &fxCars);
        flip("Tuer en un tir", &fxOne);
        flip("Munitions infinies", &fxAmmo);
        flip("Explosion geante", &fxNuke);
        flip("Viseur laser", &fxLaser);
        flip("Lance-billets (5000 $ par sac)", &fxMoney);
        flip("Frappe aerienne", &fxStrike);
        flip("Tir explosif disperse", &fxSpread);
        flip("Pistolet a gravite (viser / tirer)", &fxGrab);
        act("Tout desactiver", [] { fxBoom = fxFire = fxCars = fxOne = fxAmmo = fxNuke = fxLaser = fxStrike = fxSpread = fxGrab = fxMoney = fxPortal = holding = false; fxMod = 0; gunMode = 0; bombs.clear(); say("Effets coupes"); });
        r.push_back({"Type d'explosion : < " + std::to_string(boomType) + " >", nullptr, [](int d) { boomType = (boomType + d + 40) % 40; }, "", nullptr});
        const char* kinds[] = {"supersportives", "sportives", "muscle cars", "berlines", "SUV", "utilitaires", "services", "motos", "velos"};
        r.push_back({std::string("Canon : < ") + kinds[carKind] + " >", nullptr, [](int d) { carKind = (carKind + d + 9) % 9; }, "", nullptr});
        r.push_back({"Vitesse du canon : < " + std::to_string(carSpeed) + " >", nullptr, [](int d) { carSpeed += 10 * d; carSpeed = carSpeed < 20 ? 20 : carSpeed > 200 ? 200 : carSpeed; }, "", nullptr});
        const char* modes[] = {"normal", "supprimer", "pousser", "geler", "teleporter", "lancer en l'air", "enflammer", "reparer", "attirer", "apesanteur", "repeindre", "invisible", "creer vehicule"};
        r.push_back({std::string("Pistolet special : < ") + modes[gunMode] + " >", nullptr, [](int d) { gunMode = (gunMode + d + 13) % 13; }, "", nullptr});
    }
    if (side == 0) {
        if (page == 0) {
            for (int c = 0; c < 9; ++c) act(std::string(CATS[c]) + "  >", [c] { category = c; page = 1; sel = 0; });
            act("Chercher par nom", [] { ask("Nom", [](std::string q) {
                int index[9] = {};
                for (const Model& m : MODELS) {
                    std::string n = m.name; for (char& ch : n) ch = toupper((unsigned char)ch);
                    if (n.find(q) != std::string::npos) { category = m.cat; page = 1; sel = index[m.cat]; inside = true; return; }
                    ++index[m.cat];
                }
                say("Introuvable"); }); });
            act("Plaque : " + plate, [] { ask("Plaque", [](std::string t) { if (!t.empty()) plate = t.substr(0, 8); }); });
        } else {
            for (const Model& m : MODELS) {
                if (m.cat != category) continue;
                const Model* p = &m;
                r.push_back({m.name, [p] { if (shown.empty()) showModel(*p); drive(); }, nullptr,
                             "m" + std::to_string(p - MODELS), [p] { showModel(*p); }});
            }
        }
    }
    if (side == 1 && page == 0) {
        for (int g = 0; g < 6; ++g) {
            bool any = false;
            for (auto& s : slots) any |= groupOf(s.first) == g;
            if (any) act(std::string(MENUS[g]) + "  >", [g] { revert(); group = g; page = 1; sel = 0; });
        }
        act("Aleatoire : essayer", randomise);
        if (live) {
            act("Garder cet essai", [] { live = false; pending.clear(); say("Essai garde"); });
            act("Annuler cet essai", revert);
        }
        act("Couleur libre (RGB), peinture 1", [] { ask("RRGGBB", [](std::string t) { revert(); Vehicle v = current(); uint32_t p, c; float d;
            if (v.valid()) vehiclePaintNearest(v, 1, hex(t), &p, &c, &d); }); });
        act("Retirer motifs et autocollants", cleanSkin);
        act("Annuler tous les changements", [] { live = false; pending.clear(); restore(); });
        act(">> ENREGISTRER MA VOITURE <<", [] { live = false; pending.clear(); saveCar(); });
    }
    if (side == 1 && page == 1)
        for (auto& s : slots) {
            std::string k = s.first;
            if (groupOf(k) != group) continue;
            act(nameOf(k) + "  >", [k] { openSlot(k); });
        }
    if (side == 1 && page == 2) {
        auto keep = [](uint32_t id) { if (id && !has(slotBefore, id)) { checkId = id; checkBefore = slotBefore; checkWait = 20; } tryParts(withSlot(slotBefore, curSlot, id)); live = false; page = 1; sel = 0; say("Piece posee"); };
        r.push_back({"Sans piece / origine", [keep] { keep(0); }, nullptr, "p0", [] { tryParts(withSlot(slotBefore, curSlot, 0)); }});
        size_t index = 0;
        for (const Entry& e : slots[curSlot]) {
            uint32_t id = hex(e.key);
            if (has(dead, id)) { ++index; continue; }
            r.push_back({partName(e, index++), [id, keep] { keep(id); }, nullptr,
                         "p" + e.key, [id] { tryParts(withSlot(slotBefore, curSlot, id)); }});
        }
    }
    if (side == 4) {
        act(std::string("Compteur de vitesse : ") + (meter ? "ACTIVE" : "desactive"), [] { meter = !meter; meterSettings(true); });
        r.push_back({"Gauche / droite : < >", nullptr, [](int d) { meterNudge(meterX, 0.01f * d, 0.04f, 0.96f); }, "", nullptr});
        r.push_back({"Haut / bas : < >", nullptr, [](int d) { meterNudge(meterY, 0.01f * d, 0.06f, 0.94f); }, "", nullptr});
        r.push_back({"Taille du compteur : " + std::to_string((int)(meterSize * 100 + 0.5f)) + " %", nullptr, [](int d) { meterNudge(meterSize, 0.05f * d, 0.5f, 2.0f); }, "", nullptr});
        r.push_back({"Opacite : " + std::to_string((int)(meterAlpha * 100 + 0.5f)) + " %", nullptr, [](int d) { meterNudge(meterAlpha, 0.05f * d, 0.3f, 1.0f); }, "", nullptr});
        act("Position d'origine", [] { meterX = METER_X; meterY = METER_Y; meterSize = 1.0f; meterAlpha = 0.9f; meterSettings(true); });
    }
    if (side == 5) {
        r.push_back({"Gauche / droite : < >", nullptr, [](int d) { nudge(ux, 0.02f * d, 0, 0.74f); }, "", nullptr});
        r.push_back({"Haut / bas : < >", nullptr, [](int d) { nudge(uy, 0.02f * d, 0.01f, 0.45f); }, "", nullptr});
        r.push_back({"Taille du menu : " + std::to_string((int)(scale * 100 + 0.5f)) + " %", nullptr, [](int d) { nudge(scale, 0.05f * d, 0.5f, 1.0f); }, "", nullptr});
        act("Position d'origine", [] { ux = 0.02f; uy = 0.05f; scale = 0.70f; settings(true); });
    }
    if (side == 50) profileRows(r);
    if (side == 40)
        for (int i = 0; i < lang::COUNT; ++i)
            act(std::string(lang::kNames[i]) + (lang::current() == i ? " : ACTIF" : ""), [i] { setLang(i); });
    if (side == 2) {
        struct H { const char* n; uint32_t f; };
        for (H h : {H{"Vitesse max (m/s)", VH_HANDLING_SPEED_CAP}, H{"Adherence", VH_HANDLING_GRIP},
                    H{"Freinage", VH_HANDLING_BRAKE_FORCE}, H{"Masse (kg)", VH_HANDLING_MASS}}) {
            float x = 0; Vehicle v = current();
            if (v.valid()) vehicleHandlingGet(v, h.f, &x);
            char t[80]; snprintf(t, sizeof t, "%s : < %.2f >", h.n, x);
            r.push_back({t, nullptr, [h](int d) { Vehicle v = current(); float x;
                if (v.valid() && vehicleHandlingGet(v, h.f, &x)) vehicleHandlingSet(v, h.f, x * (d > 0 ? 1.1f : 0.9f)); }, "", nullptr});
        }
        act("Remettre la conduite d'origine", [] { Vehicle v = current(); if (v.valid()) vehicleHandlingReset(v); });
    }
    if (side == 3) act(">> ENREGISTRER MA VOITURE <<", saveCar);
    if (side == 3)
        for (size_t i = 0; i < garage.size(); ++i) {
            auto view = [i] { show(garage[i].model, garage[i].plate, &garage[i].parts); };
            r.push_back({garage[i].name, [view] { if (shown.empty()) view(); drive(); }, nullptr, "g" + std::to_string(i), view});
            act("    Supprimer " + garage[i].name, [i] { ask("Tapez OUI", [i](std::string t) {
                if (t == "OUI" || t == "YES") { garage.erase(garage.begin() + i); store(); clearPreview(); } }); });
        }
    return r;
}

// Crochets Windows : le jeu lit le clavier sans passer par ViceHook, on coupe donc a la source.
bool gameInFront() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}
LRESULT CALLBACK keyHook(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION && (w == WM_KEYDOWN || w == WM_SYSKEYDOWN) && gameInFront()) {
        DWORD k = ((KBDLLHOOKSTRUCT*)l)->vkCode;
        bool active = GetTickCount64() < menuUntil;
        bool system = k == VK_LWIN || k == VK_RWIN || k == VK_TAB || k == VK_LMENU || k == VK_RMENU || k == VK_F4;
        bool nav = k == VK_UP || k == VK_DOWN || k == VK_LEFT || k == VK_RIGHT || k == VK_RETURN || k == VK_BACK ||
                   k == VK_NUMPAD0 || k == VK_NUMPAD2 || k == VK_NUMPAD4 || k == VK_NUMPAD5 || k == VK_NUMPAD6 || k == VK_NUMPAD8;
        if ((active && !system && (nav || typing)) || k == VK_F3) {
            { std::lock_guard<std::mutex> g(keyLock); keys.push_back(k); }
            return 1;  // le jeu ne voit pas la touche
        }
    }
    return CallNextHookEx(nullptr, code, w, l);
}
DWORD WINAPI hookThread(void*) {
    SetWindowsHookExW(WH_KEYBOARD_LL, keyHook, self, 0);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}

const int SIDES[] = {-1, 10, 30, 31, 32, 4, 5, 50, 40};
const int TABS = sizeof SIDES / sizeof *SIDES;
void frame() {
    for (;;) {
        DWORD k;
        { std::lock_guard<std::mutex> g(keyLock); if (keys.empty()) break; k = keys.front(); keys.pop_front(); }
        if (!typedDone) {  // pave numerique, comme Stand
            if (k == VK_NUMPAD8) k = VK_UP; else if (k == VK_NUMPAD2) k = VK_DOWN;
            else if (k == VK_NUMPAD4) k = VK_LEFT; else if (k == VK_NUMPAD6) k = VK_RIGHT;
            else if (k == VK_NUMPAD5) k = VK_RETURN; else if (k == VK_NUMPAD0) k = VK_BACK;
        }
        if (typedDone) {
            if (k == VK_RETURN) { auto f = typedDone; typedDone = nullptr; f(typed); }
            else if (k == VK_ESCAPE) typedDone = nullptr;
            else if (k == VK_BACK) { if (!typed.empty()) typed.pop_back(); }
            else if ((k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9') || k == VK_SPACE) typed += (char)k;
            else if (k >= VK_NUMPAD0 && k <= VK_NUMPAD9) typed += (char)('0' + k - VK_NUMPAD0);
            continue;
        }
        if (k == VK_F3) { if (opened) { revert(); if (side == 1 && page == 2) { page = 1; sel = 0; } } opened = !opened; if (!opened) { clearPreview(); freeze(false); } continue; }
        if (!opened) continue;
        if (!inside) {  // barre de gauche
            if (k == VK_UP || k == VK_DOWN) { tab = (tab + (k == VK_UP ? TABS - 1 : 1)) % TABS; side = SIDES[tab]; page = 0; sel = 0; }
            if (k == VK_RETURN || k == VK_RIGHT) { side = SIDES[tab]; sel = 0; page = 0; hist.clear();
                inside = true; }
            if (k == VK_BACK) { opened = false; clearPreview(); freeze(false); }
            continue;
        }
        if (k == VK_BACK) {
            revert();
            if (side == 1 && page == 2) { page = 1; sel = 0; }
            else if (side >= 30 && side <= 32 && !hist.empty()) { page = hist.back().first; sel = hist.back().second; hist.pop_back(); }
            else if (page) { sel = side == 0 ? category : side == 11 ? wgroup : 0; page = 0; }
            else if (side >= 11 && side <= 15) { sel = side - 11; side = 10; }
            else if (side >= 0 && side <= 3) { sel = side; side = -1; }
            else inside = false;
            clearPreview(); continue;
        }
        auto r = rows(); int n = r.size();
        if (!n) continue;
        if (sel >= n) sel = n - 1;
        if (k == VK_UP) sel = (sel + n - 1) % n;
        if (k == VK_DOWN) sel = (sel + 1) % n;
        if ((k == VK_LEFT || k == VK_RIGHT) && r[sel].move) r[sel].move(k == VK_LEFT ? -1 : 1);
        else if ((k == VK_LEFT || k == VK_RIGHT) && n > 12) { sel += k == VK_LEFT ? -12 : 12; sel = sel < 0 ? 0 : sel >= n ? n - 1 : sel; }  // page par page
        if (k == VK_RETURN && r[sel].ok) r[sel].ok();
    }
    if (messageFrames > 0) { --messageFrames; drawText(lang::tr(message).c_str(), 0.5f, 0.9f, 0.025f, 0xFFFFFFFF, 1); }
    speedometer();
    weaponTick();
    playerTick();
    worldTick();
    prewarm();
    if (opened && side == 11 && page == 1) preloadGroup(wgroup);
    checkEffect();
    if (previewWait && --previewWait == 0) finishPreview();
    if (opened) follow();
    if (!opened) { menuUntil = 0; return; }
    block(); typing = (bool)typedDone;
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
    const char* tabs[] = {"Vehicule", "Arme", "Joueur", "Monde", "Jeu", "Compteur", "Position HUD", "Profils", "Langue"};
    for (int i = 0; i < TABS; ++i) {
        bool on = tab == i;
        drawRect(X, TOP + ROW * i, SIDE, ROW - 0.001f, on ? (inside ? 0x6E0A1AFF : RED) : DARK);
        drawText(lang::tr(tabs[i]).c_str(), X + 0.008f * scale, TOP + ROW * i + 0.009f * scale, 0.020f * scale, WHITE, 0);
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
        const std::string lab = lang::shorten(lang::tr(r[i].label), lang::current() == lang::RU ? 36 : 40);
        drawText(lab.c_str(), LX + 0.008f * scale, y + 0.009f * scale, 0.020f * scale, WHITE, 0);
    }
    if (inside && n > 12) drawText((std::to_string(sel + 1) + " / " + std::to_string(n) + "   " + lang::tr("gauche / droite : page")).c_str(), X + W, TOP + ROW * 12 + 0.035f * scale, 0.018f * scale, WHITE, 2);
    if (side == 1 && page == 2) drawText(lang::tr("Entree : garder   Retour : annuler").c_str(), LX, TOP + ROW * 12 + 0.01f, 0.022f * scale, WHITE, 0);
    if (inside && sel < n && r[sel].pic) {
        float pw = 0.11f * scale, px = X + W + 0.012f;
        if (px + pw > 1) px = X - pw - 0.012f;
        weaponPicture(r[sel].pic, px, TOP, pw, aspect);
    }
    if (typedDone) drawText((lang::tr(prompt) + " : " + typed + "_").c_str(), LX, TOP + ROW * 12 + 0.01f, 0.025f * scale, 0xFF4D5EFF, 0);
}
void loadBanner() {
    wchar_t p[600]; GetModuleFileNameW(self, p, 600);
    std::wstring dir = p; dir = dir.substr(0, dir.find_last_of(L"\\/") + 1) + L"Obsidian_banniere.png";
    char u[1200] = "";
    WideCharToMultiByte(CP_UTF8, 0, dir.c_str(), -1, u, sizeof u, nullptr, nullptr);
    banner = createTexture(u);
    std::wstring gun = dir.substr(0, dir.find_last_of(L"\\/") + 1) + L"PortalGun.png";
    if (GetFileAttributesW(gun.c_str()) != INVALID_FILE_ATTRIBUTES) {
        WideCharToMultiByte(CP_UTF8, 0, gun.c_str(), -1, u, sizeof u, nullptr, nullptr);
        portalTex = createTexture(u);
    }
}
void script() { importOldFiles(); lang::load(langFile()); load(); loadDead(); settings(false); meterSettings(false); profilesFile(false); loadBanner(); loadMeter(); positions(false); for (;;) { frame(); scriptWait(0); } }
}  // namespace

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        self = module;
        HMODULE pinned;  // reste charge : le fil des crochets ne doit pas perdre son code
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)&hookThread, &pinned);
        CloseHandle(CreateThread(nullptr, 0, hookThread, nullptr, 0, nullptr));
        scriptRegister(module, script);
        scriptRegisterAdditionalThread(module, feedCars);
    }
    if (reason == DLL_PROCESS_DETACH) scriptUnregister(self);
    return TRUE;
}
