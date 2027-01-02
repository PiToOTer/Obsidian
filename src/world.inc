// ---- Joueur, Arme (options), Monde, Jeu : d'apres la liste de commandes de Stand (sans online, voitures ni vetements) ----
// Listes du jeu (animations, lieux, personnages, objets) : fichiers du menu d'exemple de ViceHook, licence MIT.
std::vector<std::pair<int, int>> hist;  // pages parentes des sous-menus
void go(int p) { hist.push_back({page, sel}); page = p; sel = 0; }
std::wstring file();

bool pGod = false, pDemi = false, pJump = false, pRun = false, pSprint = false, pSwim = false, pStamina = false, pNoRagdoll = false,
     pInvisible = false, pFly = false, pSuperFly = false, pNoBlood = false, pPolice = false, pEveryone = false, pWet = false,
     pBreath = false, pSoft = false, pDrunk = false, pLockWanted = false, jumped = false, flying = false;
int pWanted = 0, pJumpPower = 16, pSprintSpeed = 14, pFlySpeed = 15, pMaxHealth = 0, pRegen = 1;
Vector3 deathPos; bool hasDeath = false, wasDead = false;
bool aNoRecoil = false, aBottomless = false, aRapid = false, aMagic = false, aTrigger = false, aMelee = false;
ULONGLONG lastRapid = 0, lastTrigger = 0, lastMelee = 0;
bool wWeatherSet = false, wFreezeClock = false, wNoTraffic = false, wNoPeds = false, wNoTrains = false, wStorm = false, wFarLights = false,
     wRealTime = false, wEsp = false, wLines = false, wDistance = false, wAutoTp = false;
int wHour = 12, wWeather = 0, wRain = 0, wGravity = 0, wClockSpeed = 0, wWater = 0, wWaves = -1, wRange = 80, wPunish = 0;
ULONGLONG lastStorm = 0, lastClock = 0;
int gSpeed = 100, gAimSlow = 100, gCamSpeed = 12, freeCam = 0, gFilter = -1;
bool gNight = false, gThermal = false, gFirstPerson = false, gNoShake = false, gNoIdle = false, gNoCine = false, gNoStunts = false,
     iClock = false, iSpeed = false, iFps = false, iPos = false, iCount = false, aimSlowed = false;
Vector3 camPos, lastAutoTp, beforeTp; bool hasBeforeTp = false;
Vector3 slot_[5]; bool used[5] = {};
ULONGLONG playerSlow = 0, groupSlow = 0;
int revealStep = -1;
int aGroup = 0, cGroup = 0, cDict = 0, oCat = 0, oGroup = 0, pedGroup = 0, placeKind = 0, filterGroup = 0;

uint32_t joaat32(const char* s) {
    uint32_t h = 0; for (; *s; ++s) { h += (unsigned char)tolower((unsigned char)*s); h += h << 10; h ^= h >> 6; }
    h += h << 3; h ^= h >> 11; h += h << 15; return h;
}
bool keyHeld(int k) { return (GetAsyncKeyState(k) & 0x8000) != 0; }
void camWay(float& dx, float& dy, float& dz, Vector3& rot) {
    rot = CAM::GET_GAMEPLAY_CAM_ROT(2);
    dx = -sinf(rot.z) * cosf(rot.x); dy = cosf(rot.z) * cosf(rot.x); dz = sinf(rot.x);
}
// Deplacement libre au clavier : ZQSD (ou WASD), Espace monte, Ctrl descend, Maj accelere.
Vector3 steer(float speed) {
    float dx, dy, dz; Vector3 r; camWay(dx, dy, dz, r);
    float f = (keyHeld('Z') || keyHeld('W') ? 1.0f : 0.0f) - (keyHeld('S') ? 1.0f : 0.0f);
    float s = (keyHeld('D') ? 1.0f : 0.0f) - (keyHeld('Q') || keyHeld('A') ? 1.0f : 0.0f);
    float u = (keyHeld(VK_SPACE) ? 1.0f : 0.0f) - (keyHeld(VK_CONTROL) ? 1.0f : 0.0f);
    if (keyHeld(VK_SHIFT)) speed *= 3;
    Vector3 v = r;
    v.x = (dx * f + cosf(r.z) * s) * speed; v.y = (dy * f + sinf(r.z) * s) * speed; v.z = (dz * f + u) * speed;
    return v;
}
Vector3 myPos() { return ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), TRUE); }
float dist(const Vector3& a, const Vector3& b) { float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z; return sqrtf(x * x + y * y + z * z); }
Vector3 ahead(float metres) {
    float dx, dy, dz; Vector3 r; camWay(dx, dy, dz, r);
    Vector3 p = myPos(); float l = sqrtf(dx * dx + dy * dy); if (l < 0.1f) return p;
    p.x += metres * dx / l; p.y += metres * dy / l; return p;
}
void erase(Entity e) {
    if (ENTITY::DOES_ENTITY_EXIST(e)) { ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE); ENTITY::DELETE_ENTITY((Any)&e); }
}

// ---- Gardes du corps ----
std::vector<Ped> guards;
bool guardsStay = false, guardsGod = false;
int guardGun = 0;
const uint32_t GUARDGUNS[] = {0x29EB8AE0, 0x7F0243FE};
ULONGLONG guardAttackAt = 0;
bool isGuard(const Ped& p) { for (const Ped& g : guards) if (g == p) return true; return false; }
std::vector<Entity> nearby(int kind, float radius) {
    static Entity all[256]; Ped me = PLAYER::PLAYER_PED_ID(); Vector3 at = myPos(); Vehicle mine = current();
    int n = worldGetNear(kind, &at, radius, all, 256);
    std::vector<Entity> out;
    for (int i = 0; i < (n > 256 ? 256 : n); ++i)
        if (all[i] != me && !(mine.valid() && all[i] == mine) && !isGuard(all[i]) && ENTITY::DOES_ENTITY_EXIST(all[i])) out.push_back(all[i]);
    return out;
}
void eachPed(const char* done, std::function<void(Ped)> f) {
    std::vector<Entity> list = nearby(VH_WORLD_PEDS, 50.0f);
    for (const Ped& p : list) f(p);
    say(std::string(done) + " : " + std::to_string(list.size()) + " passant(s)");
}
Entity myGroup() {
    Ped me = PLAYER::PLAYER_PED_ID();
    Entity g = PED::GET_PED_GROUP_INDEX(me);
    if (!g.valid()) { g = PED::CREATE_GROUP(0); PED::SET_PED_AS_GROUP_LEADER(me, g, TRUE); PED::SET_GROUP_SEPARATION_RANGE(g, 999.0f); }
    return g;
}
void addGuard(Ped g) {
    if (!g.valid() || !ENTITY::DOES_ENTITY_EXIST(g)) return say("Personne a prendre");
    if (guards.size() >= 7) return say("Equipe complete (7)");
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(g, TRUE, TRUE);
    PED::SET_PED_AS_GROUP_MEMBER(g, myGroup());
    PED::SET_PED_RELATIONSHIP_GROUP_HASH(g, PED::GET_PED_RELATIONSHIP_GROUP_HASH(PLAYER::PLAYER_PED_ID()));
    PED::SET_PED_COMBAT_ABILITY(g, 2); PED::SET_PED_ACCURACY(g, 60); PED::SET_PED_KEEP_TASK(g, TRUE);
    giveWeapon(g, GUARDGUNS[guardGun]);
    guards.push_back(g);
    say("Gardes : " + std::to_string(guards.size()));
}
uint64_t pedKey(const char* name) {
    for (int g = 0; g < kPeds.count; ++g) for (int i = 0; i < kPeds.groups[g].count; ++i)
        if (!strcmp(kPeds.groups[g].models[i].name, name)) return kPeds.groups[g].models[i].key;
    return 0;
}
void spawnGuard() {
    uint64_t key = pedKey("s_m_x_aa_privatesecurityhighend_00");
    Ped g;
    if (!key || !spawnPed(key, ahead(2.5f), 0.0f, &g)) return say("Apparition impossible (voir ViceHook.log)");
    addGuard(g);
}
void guardsFollow() {
    guardsStay = false;
    for (Ped g : guards) { TASK::CLEAR_PED_TASKS(g, TRUE, FALSE); PED::SET_PED_AS_GROUP_MEMBER(g, myGroup()); }
}
void guardsAttack() {
    alignas(16) Ped t;
    PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), (Any)&t);
    if (!t.valid() || !ENTITY::IS_ENTITY_A_PED(t)) return say("Visez d'abord quelqu'un (clic droit)");
    guardAttackAt = GetTickCount64();
    for (Ped g : guards) TASK::TASK_COMBAT_PED(g, t, 0, 16, 0, 0);
    say("Attaque");
}
void guardsDismiss() {
    for (Ped g : guards) if (ENTITY::DOES_ENTITY_EXIST(g)) { PED::REMOVE_PED_FROM_GROUP(g); erase(g); }
    guards.clear(); guardsStay = false; say("Gardes renvoyes");
}
void guardsTick() {
    for (size_t i = 0; i < guards.size(); ++i)
        if (!ENTITY::DOES_ENTITY_EXIST(guards[i]) || ENTITY::IS_ENTITY_DEAD(guards[i])) guards.erase(guards.begin() + i--);
    Ped me = PLAYER::PLAYER_PED_ID(); Vector3 at = myPos();
    for (Ped g : guards) {
        if (guardsGod) ENTITY::SET_ENTITY_INVINCIBLE(g, TRUE);
        if (guardsStay || GetTickCount64() < guardAttackAt + 15000 || PED::IS_PED_IN_COMBAT(g, Entity{})) continue;
        if (dist(ENTITY::GET_ENTITY_COORDS(g, TRUE), at) > 10.0f) TASK::TASK_GO_TO_ENTITY(g, me, -1, 3.0f, 3.0f);
    }
}

// ---- Animations ----
struct { std::string dict, clip; bool loop = true; ULONGLONG until = 0; } anim;
bool animLoop = true;
void playClip(const std::string& dict, const std::string& clip) {
    anim.dict = dict; anim.clip = clip; anim.loop = animLoop; anim.until = GetTickCount64() + 3000;
    STREAMING::REQUEST_ANIM_DICT((int)joaat32(dict.c_str()));
}
void animTick() {  // attend que l'animation soit chargee, sans bloquer le menu
    if (!anim.until) return;
    int d = (int)joaat32(anim.dict.c_str()), c = (int)joaat32(anim.clip.c_str());
    if (!STREAMING::HAS_ANIM_DICT_LOADED(d)) { if (GetTickCount64() > anim.until) { anim.until = 0; say("Animation introuvable"); } return; }
    anim.until = 0;
    alignas(16) static uint8_t b[0x100]; memset(b, 0, sizeof b);
    auto put = [](int at, const void* v, size_t n) { memcpy(b + 8 + at, v, n); };
    const uint32_t ids[] = {(uint32_t)d, (uint32_t)c};
    const float one = 1.0f, blend = 0.125f, minusOne = -1.0f;
    const int32_t forever = -1;
    const uint64_t flags[] = {anim.loop ? 1u : 0u, 1, 0x8000};
    put(0, ids, 8); put(12, &one, 4); put(16, &one, 4); put(24, &blend, 4); put(28, &blend, 4); put(32, &forever, 4);
    put(48, flags, 24); put(72, &minusOne, 4);
    TASK::CLEAR_PED_TASKS(PLAYER::PLAYER_PED_ID(), TRUE, FALSE);
    TASK::PLAY_ENTITY_SCRIPTED_ANIM(PLAYER::PLAYER_PED_ID(), (Any)b);
}
std::vector<std::string> clipsOf(const char* joined) {
    std::vector<std::string> out; std::string s = joined; size_t a = 0;
    for (size_t b; (b = s.find('|', a)) != std::string::npos; a = b + 1) out.push_back(s.substr(a, b - a));
    out.push_back(s.substr(a));
    return out;
}
std::string shortDict(const char* d) {  // les deux derniers morceaux du nom
    std::string s = d; size_t a = s.rfind('@');
    if (a != std::string::npos && a) { size_t b = s.rfind('@', a - 1); if (b != std::string::npos) s = s.substr(b + 1); }
    for (char& c : s) if (c == '@' || c == '_') c = ' ';
    return s.size() > 34 ? s.substr(s.size() - 34) : s;
}
const std::vector<std::pair<const char*, std::string>>& dances() {
    static std::vector<std::pair<const char*, std::string>> list;
    if (list.empty())
        for (const ClipGroup& g : kClipGroups) for (int i = 0; i < g.count; ++i)
            if (strstr(g.dicts[i].dict, "danc"))
                for (const std::string& c : clipsOf(g.dicts[i].clips)) list.push_back({g.dicts[i].dict, c});
    return list;
}

// ---- Objets et personnages crees par le menu ----
std::vector<Entity> myObjects, myPeds;
void makeObject(uint64_t key) {
    Object o;
    if (!spawnObject(key, ahead(3.0f), &o)) return say("Objet refuse (voir ViceHook.log)");
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(o, TRUE, TRUE);
    ENTITY::SET_ENTITY_DYNAMIC(o, TRUE);
    myObjects.push_back(o); say("Objet cree");
}
void makePed(uint64_t key) {
    Ped p;
    if (!spawnPed(key, ahead(3.0f), 0.0f, &p)) return say("Personnage refuse (voir ViceHook.log)");
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(p, TRUE, TRUE);
    myPeds.push_back(p); say("Personnage cree");
}
void eraseAll(std::vector<Entity>& list) { for (Entity e : list) erase(e); list.clear(); say("Supprimes"); }

// ---- Teleportation et positions ----
void jumpTo(const Vector3& dest) { beforeTp = myPos(); hasBeforeTp = true; startTeleportTo(dest); }
void moveMe(const Vector3& p) {
    beforeTp = myPos(); hasBeforeTp = true;
    Vehicle v = current();
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(v.valid() ? (Entity)v : (Entity)PLAYER::PLAYER_PED_ID(), p, FALSE, FALSE, FALSE, 0);
}
void positions(bool write) {
    FILE* f = _wfopen((file() + L".positions").c_str(), write ? L"w" : L"r");
    if (!f) return;
    for (int i = 0; i < 5; ++i) {
        int u = used[i];
        if (write) fprintf(f, "%d %f %f %f\n", u, slot_[i].x, slot_[i].y, slot_[i].z);
        else if (fscanf(f, "%d %f %f %f", &u, &slot_[i].x, &slot_[i].y, &slot_[i].z) == 4) used[i] = u != 0;
    }
    fclose(f);
}
void copyPosition() {
    Vector3 p = myPos(); char t[96]; snprintf(t, sizeof t, "%.2f, %.2f, %.2f", p.x, p.y, p.z);
    if (!OpenClipboard(nullptr)) return say("Presse-papiers occupe");
    EmptyClipboard();
    HGLOBAL m = GlobalAlloc(GMEM_MOVEABLE, strlen(t) + 1);
    if (m) { memcpy(GlobalLock(m), t, strlen(t) + 1); GlobalUnlock(m); SetClipboardData(CF_TEXT, m); }
    CloseClipboard(); say(std::string("Copie : ") + t);
}

void setFreeCam(bool on) {
    Ped me = PLAYER::PLAYER_PED_ID();
    if (on && !freeCam) {
        camPos = CAM::GET_FINAL_RENDERED_CAM_COORD();
        freeCam = CAM::CREATE_CAMERA_WITH_PARAMS(joaat32("DEFAULT_SCRIPTED_CAMERA"), camPos, CAM::GET_GAMEPLAY_CAM_ROT(2), 60.0f, TRUE, 2);
        if (!freeCam) return say("Le jeu refuse la camera");
        CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE, 0);
        ENTITY::FREEZE_ENTITY_POSITION(me, TRUE);
        say("Camera libre : ZQSD, Espace, Ctrl, Maj");
    } else if (!on && freeCam) {
        CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
        CAM::DESTROY_CAM(freeCam, FALSE); freeCam = 0;
        ENTITY::FREEZE_ENTITY_POSITION(me, FALSE);
    }
}
void setWanted(int n) {
    pWanted = n; if (neverWanted && n) setNeverWanted(false);
    Ped me = PLAYER::PLAYER_PED_ID(); PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me); if (n) PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me, n);
}
void noRecoil(bool on) {
    for (const VhAmmo& a : held()) {
        if (!on) weaponStatClear(a.weapon, nullptr);
        else for (const char* s : {"accuracy_spread", "recoil_accuracy_max", "recoil_error_time"}) weaponStatSet(a.weapon, s, 0);
    }
}

const char* GRAVITIES[] = {"normale", "faible", "lunaire", "tres faible"};
const char* PUNISH[] = {"rien", "geler", "exploser", "supprimer", "enflammer"};

void waterLevel(int metres) { VEHICLE::VI_SET_GLOBAL_WATER_LEVEL_OFFSET((float)metres); }
void waves(int v) { MISC::WATER_OVERRIDE_SET_STRENGTH(v < 0 ? -1.0f : v / 10.0f); }
void distantLights(bool off) { GRAPHICS::_DISABLE_FAR_ARTIFICIAL_LIGHTS(off ? TRUE : FALSE); }

// ---- Fabrique de lignes ----
// Une option enregistrable dans un profil. Quand "collect" est branche, flip et number y inscrivent les leurs :
// toute nouvelle option faite avec eux entre donc toute seule dans les profils.
struct Option { std::string key; std::function<int()> get; std::function<void(int)> set; };
std::vector<Option>* collect = nullptr;
struct Menu {
    std::vector<Row>& r;
    void act(const std::string& label, std::function<void()> f) { r.push_back({label, f, nullptr, "", nullptr}); }
    void sub(const std::string& label, int p, std::function<void()> before = nullptr) {
        act(label + "  >", [p, before] { if (before) before(); go(p); }); }
    void flip(const std::string& label, bool* v, std::function<void(bool)> after = nullptr) {
        if (collect) collect->push_back({label, [v] { return (int)*v; }, [v, after](int x) {
            const bool on = x != 0, changed = on != *v; *v = on; if (after && (changed || on)) after(on); }});
        act(label + (*v ? " : OUI" : " : non"), [v, after] { *v = !*v; if (after) after(*v); }); }
    void choose(const std::string& label, std::function<void(int)> f) { r.push_back({label, nullptr, f, "", nullptr}); }
    void number(const std::string& label, int* v, int step, int lo, int hi, const char* unit = "", std::function<void()> after = nullptr) {
        if (collect) collect->push_back({label, [v] { return *v; }, [=](int x) {
            x = x < lo ? lo : x > hi ? hi : x; if (x == *v) return; *v = x; if (after) after(); }});
        choose(label + " : < " + std::to_string(*v) + unit + " >", [=](int d) {
            *v += d * step; *v = *v < lo ? lo : *v > hi ? hi : *v; if (after) after(); }); }
};

void playerMore(Menu m); void worldMore(Menu m); void gameMore(Menu m); void weaponMore(Menu m); void setGravity(int level);
void playerRows(Menu m) {
    if (page >= 20) return playerMore(m);
    Ped me = PLAYER::PLAYER_PED_ID(); (void)me;
    if (page == 0) {
        m.act(std::string("Never wanted : ") + (neverWanted ? "OUI" : "non"), [] { setNeverWanted(!neverWanted); });
        m.sub("Sante", 1); m.sub("Deplacement", 2); m.sub("Apparence", 3); m.sub("Police et passants", 4);
        m.sub("Animations", 5); m.sub("Gardes du corps", 12); m.sub("Joueur, suite", 20); m.sub("Statistiques du personnage", 21);
    } else if (page == 1) {
        m.flip("Invincible", &pGod, [](bool on) { if (!on) { Ped me = PLAYER::PLAYER_PED_ID(); ENTITY::SET_ENTITY_INVINCIBLE(me, FALSE); ENTITY::SET_ENTITY_CAN_BE_DAMAGED(me, TRUE); } });
        m.flip("Demi-invincible (soin continu)", &pDemi);
        m.act("Me soigner", [] {
            Ped me = PLAYER::PLAYER_PED_ID();
            ENTITY::SET_ENTITY_HEALTH(me, ENTITY::GET_ENTITY_MAX_HEALTH(me, FALSE), Entity{}, FALSE, FALSE);
            for (int i = 0; i < 6; ++i) { float v = PED::VI_GET_PED_VITAL_MAX(me, i); if (v > 0) PED::VI_SET_PED_VITAL(me, v, i); }
            say("Soigne"); });
        m.number("Sante maximum (0 = jeu)", &pMaxHealth, 250, 0, 5000, "", [] { if (!pMaxHealth) return; Ped me = PLAYER::PLAYER_PED_ID();
            PED::SET_PED_MAX_HEALTH(me, pMaxHealth); ENTITY::SET_ENTITY_MAX_HEALTH(me, pMaxHealth); ENTITY::SET_ENTITY_HEALTH(me, pMaxHealth, Entity{}, FALSE, FALSE); });
        m.number("Regeneration", &pRegen, 1, 0, 20, " x", [] { PLAYER::SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER(PLAYER::GET_PLAYER_INDEX(), (float)pRegen); });
        m.flip("Respirer sous l'eau", &pBreath, [](bool on) { PED::SET_PED_MAX_TIME_UNDERWATER(PLAYER::PLAYER_PED_ID(), on ? 100000.0f : 15.0f); });
        m.act("Revenir ou je suis mort", [] { if (!hasDeath) return say("Pas de mort enregistree"); jumpTo(deathPos); });
    } else if (page == 2) {
        m.flip("Voler (ZQSD, Espace, Ctrl)", &pFly);
        m.number("Vitesse de vol", &pFlySpeed, 5, 5, 100);
        m.flip("Super vol (tres rapide)", &pSuperFly);
        m.flip("Super saut", &pJump);
        m.number("Puissance du saut", &pJumpPower, 4, 8, 60);
        m.flip("Atterrissage doux", &pSoft);
        m.flip("Course rapide", &pRun, [](bool on) { if (!on) PED::SET_PED_MOVE_RATE_OVERRIDE(PLAYER::PLAYER_PED_ID(), 1.0f); });
        m.flip("Super course (en sprintant)", &pSprint);
        m.number("Vitesse de la super course", &pSprintSpeed, 2, 8, 60);
        m.flip("Nage rapide", &pSwim);
        m.flip("Endurance infinie", &pStamina);
        m.flip("Ne jamais tomber (ragdoll)", &pNoRagdoll, [](bool on) { if (!on) PED::SET_PED_CAN_RAGDOLL(PLAYER::PLAYER_PED_ID(), TRUE); });
        m.flip("Mode ivre", &pDrunk, [](bool on) { PED::_SET_PED_DRUNKNESS(PLAYER::PLAYER_PED_ID(), on ? TRUE : FALSE, on ? 1.0f : 0.0f); });
        m.act("Recevoir un parachute", [] { PED::VI_GIVE_PARACHUTE_TO_PED(PLAYER::PLAYER_PED_ID(), TRUE, 0); say("Parachute donne"); });
        m.act("Avancer de 5 m (passe les murs)", [] { moveMe(ahead(5.0f)); });
        m.act("Monter de 100 m", [] { Vector3 p = myPos(); p.z += 100; moveMe(p); });
    } else if (page == 3) {
        m.flip("Invisible", &pInvisible, [](bool on) { ENTITY::SET_ENTITY_VISIBLE(PLAYER::PLAYER_PED_ID(), on ? FALSE : TRUE); });
        m.flip("Pas de sang", &pNoBlood);
        m.flip("Toujours mouille", &pWet, [](bool on) { if (!on) PED::CLEAR_PED_WETNESS(PLAYER::PLAYER_PED_ID()); });
        m.act("Me secher et me nettoyer", [] { Ped me = PLAYER::PLAYER_PED_ID(); PED::CLEAR_PED_WETNESS(me); PED::CLEAR_PED_BLOOD_DAMAGE(me); say("Propre"); });
    } else if (page == 4) {
        m.choose("Niveau de recherche : < " + std::to_string(pWanted) + " >", [](int d) { setWanted((pWanted + d + 6) % 6); });
        m.flip("Verrouiller ce niveau", &pLockWanted);
        m.flip("La police m'ignore", &pPolice, [](bool on) { PLAYER::SET_POLICE_IGNORE_PLAYER(PLAYER::PLAYER_PED_ID(), on ? TRUE : FALSE); });
        m.flip("Tout le monde m'ignore", &pEveryone, [](bool on) { PLAYER::SET_EVERYONE_IGNORE_PLAYER(PLAYER::PLAYER_PED_ID(), on ? TRUE : FALSE); });
    } else if (page == 5) {
        m.act("Arreter l'animation", [] { anim.until = 0; TASK::CLEAR_PED_TASKS(PLAYER::PLAYER_PED_ID(), TRUE, FALSE); });
        m.flip("Animations en boucle", &animLoop);
        m.sub("Scenarios (s'asseoir, s'allonger...)", 6); m.sub("Danses", 8); m.sub("Toutes les animations", 9);
    } else if (page == 6) {
        for (int g = 0; g < (int)(sizeof kScenarioGroups / sizeof *kScenarioGroups); ++g)
            if (!kScenarioGroups[g].animal) m.sub(kScenarioGroups[g].title, 7, [g] { aGroup = g; });
    } else if (page == 7) {
        const ScenarioGroup& g = kScenarioGroups[aGroup];
        for (int i = 0; i < g.count; ++i) { uint32_t h = g.items[i].hash; m.act(g.items[i].name, [h] {
            Ped me = PLAYER::PLAYER_PED_ID(); TASK::CLEAR_PED_TASKS(me, TRUE, FALSE);
            TASK::TASK_START_SCENARIO_IN_PLACE_HASH(me, h, -1, TRUE, 0, ENTITY::GET_ENTITY_HEADING(me), FALSE); }); }
    } else if (page == 8) {
        for (auto& d : dances()) { const char* dict = d.first; std::string clip = d.second;
            m.act(shortDict(dict) + " " + clip, [dict, clip] { playClip(dict, clip); }); }
    } else if (page == 9) {
        for (int g = 0; g < (int)(sizeof kClipGroups / sizeof *kClipGroups); ++g) m.sub(kClipGroups[g].title, 10, [g] { cGroup = g; });
    } else if (page == 10) {
        for (int i = 0; i < kClipGroups[cGroup].count; ++i) m.sub(shortDict(kClipGroups[cGroup].dicts[i].dict), 11, [i] { cDict = i; });
    } else if (page == 11) {
        const ClipDict& d = kClipGroups[cGroup].dicts[cDict];
        const char* dict = d.dict;
        for (const std::string& c : clipsOf(d.clips)) m.act(c, [dict, c] { playClip(dict, c); });
    } else if (page == 12) {
        m.act("Faire apparaitre un garde", spawnGuard);
        m.act("Recruter le passant le plus proche", [] { std::vector<Entity> l = nearby(VH_WORLD_PEDS, 30.0f); if (l.empty()) return say("Personne a proximite"); addGuard(l.front()); });
        m.choose(std::string("Arme des nouveaux gardes : < ") + (guardGun ? "Pistolet" : ".50") + " >", [](int d) { guardGun ^= 1; });
        m.act("Me suivre", guardsFollow);
        m.act("Rester ici", [] { guardsStay = true; for (Ped g : guards) TASK::TASK_STAND_STILL(g, -1); });
        m.act("Attaquer ma cible", guardsAttack);
        m.flip("Gardes invincibles", &guardsGod, [](bool on) { if (!on) for (Ped g : guards) ENTITY::SET_ENTITY_INVINCIBLE(g, FALSE); });
        m.act("Les faire venir a moi", [] { for (Ped g : guards) ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g, ahead(2.0f), FALSE, FALSE, FALSE, 0); });
        m.act("Renvoyer mes gardes", guardsDismiss);
    }
}

void weaponExtraRows(Menu m) {
    m.flip("Chargeur sans fond", &aBottomless, [](bool on) { WEAPON::VI_SET_PED_INFINITE_AMMO_ALL_WEAPONS(PLAYER::PLAYER_PED_ID(), on ? TRUE : FALSE); });
    m.flip("Sans recul ni dispersion (toutes)", &aNoRecoil, noRecoil);
    m.flip("Tir rapide (viser + tirer)", &aRapid);
    m.flip("Balles a tete chercheuse", &aMagic);
    m.flip("Tir automatique sur la cible visee", &aTrigger);
    m.flip("Super coups au corps a corps", &aMelee);
    weaponMore(m);
    m.act("Vider les munitions", [] { for (const VhAmmo& a : held()) pedAmmoSet(PLAYER::PLAYER_PED_ID(), a.weapon, 0, 0); say("Munitions videes"); });
    m.act("Munitions au max", [] { for (const VhAmmo& a : held()) pedAmmoSet(PLAYER::PLAYER_PED_ID(), a.weapon, a.magazineSize, 9999); say("Munitions remplies"); });
}

void worldMenu(Menu m) {
    if (page >= 20) return worldMore(m);
    if (page == 0) {
        m.sub("Teleportation", 6); m.sub("Temps et meteo", 1); m.sub("Circulation et nettoyage", 3);
        m.sub("Passants", 4); m.sub("ESP (reperage)", 5); m.sub("Creer des objets", 11); m.sub("Creer des personnages", 14); m.sub("Ambiance et vent", 20); m.sub("Punitions et nettoyage", 21); m.sub("Marqueur", 22);
    } else if (page == 1) {
        m.choose("Heure : < " + std::to_string(wHour) + " h >", [](int d) { wHour = (wHour + d + 24) % 24; CLOCK::SET_CLOCK_TIME(wHour, 0, 0, FALSE); });
        m.flip("Figer l'heure", &wFreezeClock, [](bool on) { CLOCK::PAUSE_CLOCK(on ? TRUE : FALSE, FALSE); });
        m.flip("Heure reelle du PC", &wRealTime);
        m.number("Horloge acceleree", &wClockSpeed, 1, 0, 60, " min/s");
        int n = (int)(sizeof kWeatherTypes / sizeof *kWeatherTypes);
        m.choose(std::string("Meteo : < ") + kWeatherTypes[wWeather % n].name + " >", [n](int d) {
            wWeather = (wWeather + d + n) % n; wWeatherSet = true; MISC::SET_WEATHER_TYPE(joaat32(kWeatherTypes[wWeather].name), TRUE, TRUE, TRUE, 0.0f, TRUE, FALSE); });
        m.act("Meteo d'origine", [] { wWeatherSet = false; MISC::CLEAR_WEATHER_TYPE_PERSIST(); MISC::SET_RAIN(-1.0f); wRain = 0; say("Meteo du jeu"); });
        m.number("Pluie", &wRain, 1, 0, 4, " / 4", [] { MISC::SET_RAIN(wRain * 0.25f); });
        m.act("Un eclair", [] { MISC::FORCE_LIGHTNING_FLASH(); });
        m.flip("Eclairs en continu", &wStorm);
        m.choose(std::string("Gravite : < ") + GRAVITIES[wGravity] + " >", [](int d) { setGravity((wGravity + d + 4) % 4); });
        m.number("Niveau de l'eau", &wWater, 2, -20, 20, " m", [] { waterLevel(wWater); });
        m.number("Force des vagues (-1 = jeu)", &wWaves, 1, -1, 10, "", [] { waves(wWaves); });
        m.flip("Couper les lumieres lointaines", &wFarLights, [](bool on) { distantLights(on); });
    } else if (page == 3) {
        m.flip("Sans circulation", &wNoTraffic);
        m.flip("Sans pietons", &wNoPeds);
        m.flip("Sans trains", &wNoTrains, [](bool on) { VEHICLE::SET_RANDOM_TRAINS(on ? FALSE : TRUE); if (on) VEHICLE::DELETE_ALL_TRAINS(); });
        m.act("Nettoyer la zone", [] { MISC::CLEAR_AREA(myPos(), 60.0f, 0); say("Zone nettoyee"); });
        m.act("Supprimer les vehicules proches", [] { int n = 0; for (Entity e : nearby(VH_WORLD_VEHICLES, 60.0f)) { erase(e); ++n; } say("Vehicules supprimes : " + std::to_string(n)); });
        m.act("Supprimer les passants proches", [] { eachPed("Supprimes", [](Ped p) { erase(p); }); });
        m.act("Supprimer mes objets crees", [] { eraseAll(myObjects); });
        m.act("Supprimer mes personnages crees", [] { eraseAll(myPeds); });
    } else if (page == 4) {
        m.act("Geler", [] { eachPed("Geles", [](Ped p) { ENTITY::FREEZE_ENTITY_POSITION(p, TRUE); }); });
        m.act("Degeler", [] { eachPed("Degeles", [](Ped p) { ENTITY::FREEZE_ENTITY_POSITION(p, FALSE); }); });
        m.act("Mains en l'air", [] { eachPed("Mains en l'air", [](Ped p) { TASK::TASK_HANDS_UP(p, 8000, PLAYER::PLAYER_PED_ID(), -1, 0); }); });
        m.act("Les faire se battre entre eux", [] { std::vector<Entity> l = nearby(VH_WORLD_PEDS, 50.0f);
            for (size_t i = 0; i + 1 < l.size(); i += 2) { TASK::TASK_COMBAT_PED(l[i], l[i + 1], 0, 16, 0, 0); TASK::TASK_COMBAT_PED(l[i + 1], l[i], 0, 16, 0, 0); }
            say("Bagarre : " + std::to_string(l.size()) + " passant(s)"); });
        m.act("Les faire venir vers moi", [] { eachPed("En route", [](Ped p) { TASK::TASK_GO_TO_ENTITY(p, PLAYER::PLAYER_PED_ID(), -1, 2.0f, 2.0f); }); });
        m.act("Lancer en l'air", [] { eachPed("Envoyes", [](Ped p) { Vector3 v; v.z = 25; ENTITY::SET_ENTITY_VELOCITY(p, v); }); });
        m.act("Enflammer", [] { eachPed("Enflammes", [](Ped p) { ignite(p); }); });
        m.act("Exploser", [] { eachPed("Exploses", [](Ped p) { FIRE::ADD_EXPLOSION(ENTITY::GET_ENTITY_COORDS(p, TRUE), 2, 1.0f, TRUE, FALSE, 0.5f); }); });
        m.act("Supprimer", [] { eachPed("Supprimes", [](Ped p) { erase(p); }); });
        m.choose(std::string("Si on m'attaque : < ") + PUNISH[wPunish] + " >", [](int d) { wPunish = (wPunish + d + 5) % 5; });
    } else if (page == 5) {
        m.flip("Boites autour des passants", &wEsp);
        m.flip("Lignes vers les passants", &wLines);
        m.flip("Distance des passants", &wDistance);
        m.number("Portee", &wRange, 20, 20, 300, " m");
    } else if (page == 6) {
        m.act("A mon marqueur", [] { beforeTp = myPos(); hasBeforeTp = true; startTeleport(); });
        m.flip("Aller automatiquement au marqueur", &wAutoTp);
        m.act("Annuler la derniere teleportation", [] { if (!hasBeforeTp) return say("Rien a annuler"); Vector3 p = beforeTp; jumpTo(p); });
        m.sub("Lieux de la carte", 8); m.sub("Missions", 7); m.sub("Mes positions", 10);
        m.act("Copier ma position", copyPosition);
        m.act("Coller : aller a la position copiee", [] {
            if (!OpenClipboard(nullptr)) return say("Presse-papiers occupe");
            HANDLE h = GetClipboardData(CF_TEXT); Vector3 p; bool ok = false;
            if (h) { if (const char* t = (const char*)GlobalLock(h)) { ok = sscanf(t, "%f, %f, %f", &p.x, &p.y, &p.z) == 3; GlobalUnlock(h); } }
            CloseClipboard();
            if (ok) jumpTo(p); else say("Pas de position copiee"); });
    } else if (page == 7) {
        for (const Landmark& l : kLandmarks) { const Landmark* p = &l; m.act(l.name, [p] { Vector3 d; d.x = p->x; d.y = p->y; d.z = p->z; jumpTo(d); }); }
    } else if (page == 8) {
        for (int k = 0; k < (int)(sizeof kPlaceKinds / sizeof *kPlaceKinds); ++k) m.sub(kPlaceKinds[k], 9, [k] { placeKind = k; });
    } else if (page == 9) {
        for (const MapPlace& l : kPlaces) if (l.kind == placeKind) { const MapPlace* p = &l; m.act(l.name, [p] { Vector3 d; d.x = p->x; d.y = p->y; jumpTo(d); }); }
    } else if (page == 10) {
        for (int i = 0; i < 5; ++i) {
            m.act("Enregistrer ici : position " + std::to_string(i + 1), [i] { slot_[i] = myPos(); used[i] = true; positions(true); say("Position enregistree"); });
            m.act(std::string("Aller a la position ") + std::to_string(i + 1) + (used[i] ? "" : " (vide)"), [i] { if (!used[i]) return say("Position vide"); jumpTo(slot_[i]); });
        }
    } else if (page == 11) {
        for (int c = 0; c < (int)(sizeof kProps / sizeof *kProps); ++c) m.sub(kProps[c].title, 12, [c] { oCat = c; });
        m.act("Supprimer le dernier objet", [] { if (myObjects.empty()) return say("Aucun objet"); erase(myObjects.back()); myObjects.pop_back(); });
        m.act("Supprimer tous mes objets", [] { eraseAll(myObjects); });
    } else if (page == 12) {
        for (int g = 0; g < kProps[oCat].count; ++g) m.sub(kProps[oCat].groups[g].title, 13, [g] { oGroup = g; });
    } else if (page == 13) {
        const SpawnGroup& g = kProps[oCat].groups[oGroup];
        for (int i = 0; i < g.count; ++i) { uint64_t k = g.models[i].key; m.act(g.models[i].name, [k] { makeObject(k); }); }
    } else if (page == 14) {
        for (int g = 0; g < kPeds.count; ++g) m.sub(kPeds.groups[g].title, 15, [g] { pedGroup = g; });
        m.act("Supprimer mes personnages", [] { eraseAll(myPeds); });
    } else if (page == 15) {
        const SpawnGroup& g = kPeds.groups[pedGroup];
        for (int i = 0; i < g.count; ++i) { uint64_t k = g.models[i].key; m.act(g.models[i].name, [k] { makePed(k); }); }
    }
}

void gameRows(Menu m) {
    if (page >= 20) return gameMore(m);
    if (page == 0) {
        m.sub("Camera", 1); m.sub("Ecran et filtres", 2); m.sub("Divers", 5); m.sub("Informations a l'ecran", 20); m.sub("Radio, photo et Snake", 21);
    } else if (page == 1) {
        m.act(std::string("Camera libre") + (freeCam ? " : OUI" : " : non"), [] { setFreeCam(!freeCam); });
        m.number("Vitesse de la camera libre", &gCamSpeed, 4, 4, 80);
        m.act("Me teleporter a la camera", [] { if (!freeCam) return say("Activez la camera libre"); Vector3 p = camPos; setFreeCam(false); jumpTo(p); });
        m.flip("Forcer la premiere personne", &gFirstPerson, [](bool on) { if (!cameraViewModeSet(on ? 2 : -1) && on) { gFirstPerson = false; say("Impossible sur cette version"); } });
        m.flip("Sans secousses de camera", &gNoShake);
        m.flip("Sans camera d'inactivite", &gNoIdle, [](bool on) { _UNNAMED::VI_SET_IDLE_CAMERA_DISABLED(on ? TRUE : FALSE); });
        m.flip("Sans camera cinematique", &gNoCine);
    } else if (page == 2) {
        m.flip("Vision nocturne", &gNight, [](bool on) { _UNNAMED::SET_NIGHTVISION(on ? TRUE : FALSE); });
        m.flip("Vision thermique", &gThermal, [](bool on) { GRAPHICS::SET_SEETHROUGH(on ? TRUE : FALSE); });
        m.sub("Filtres d'image", 3);
        m.act("Retirer le filtre", [] { GRAPHICS::CLEAR_TIMECYCLE_MODIFIER(); });
        m.flip("Afficher l'heure", &iClock);
        m.flip("Afficher la vitesse", &iSpeed);
        m.flip("Afficher les images/seconde", &iFps);
        m.flip("Afficher ma position", &iPos);
        m.flip("Afficher le nombre de passants", &iCount);
    } else if (page == 3) {
        for (int g = 0; g < (int)(sizeof kTimecycles / sizeof *kTimecycles); ++g) m.sub(kTimecycles[g].title, 4, [g] { filterGroup = g; });
    } else if (page == 4) {
        for (int i = 0; i < kTimecycles[filterGroup].count; ++i) { const char* n = kTimecycles[filterGroup].names[i];
            m.act(n, [n] { GRAPHICS::SET_TRANSITION_TIMECYCLE_MODIFIER((int)joaat32(n), 0.0f); }); }
    } else if (page == 5) {
        m.number("Vitesse du temps", &gSpeed, 10, 10, 100, " %", [] { MISC::SET_TIME_SCALE(gSpeed / 100.0f); });
        m.number("Ralenti en visant", &gAimSlow, 10, 10, 100, " %");
        m.flip("Pas de cascades au ralenti", &gNoStunts, [](bool on) { MISC::SET_STUNT_JUMPS_CAN_TRIGGER(on ? FALSE : TRUE); });
        m.act("Reveler toute la carte", [] { revealStep = 0; say("Revelation en cours..."); });
        for (int amount : {10000, 100000, 1000000})
            m.act("Ajouter " + std::to_string(amount) + " $", [amount] { say(moneyAdd(VH_MONEY_WALLET, amount) ? "Argent ajoute" : "Le jeu refuse (voir ViceHook.log)"); });
    }
}

void worldRows(int side, std::vector<Row>& r) {
    Menu m{r};
    if (side == 15) weaponExtraRows(m);
    if (side == 30) playerRows(m);
    if (side == 31) worldMenu(m);
    if (side == 32) gameRows(m);
}

void box(float x1, float y1, float x2, float y2, uint32_t c) {
    drawLine(x1, y1, x2, y1, 0.002f, c); drawLine(x1, y2, x2, y2, 0.002f, c);
    drawLine(x1, y1, x1, y2, 0.002f, c); drawLine(x2, y1, x2, y2, 0.002f, c);
}
void espTick() {
    if (!(wEsp || wLines || wDistance)) return;
    Vector3 at = myPos();
    for (const Entity& p : nearby(VH_WORLD_PEDS, (float)wRange)) {
        Vector3 feet = ENTITY::GET_ENTITY_COORDS(p, TRUE), head = feet; float d = dist(feet, at); feet.z -= 1.0f; head.z += 0.9f;
        float fx, fy, hx, hy;
        if (!worldToScreen(&feet, &fx, &fy) || !worldToScreen(&head, &hx, &hy)) continue;
        float w = fabsf(fy - hy) * 0.14f;
        if (wEsp) box(hx - w, hy, hx + w, fy, 0xFF3048FF);
        if (wLines) drawLine(0.5f, 1.0f, fx, fy, 0.0012f, 0xFF3048C0);
        if (wDistance) { char t[16]; snprintf(t, sizeof t, "%d m", (int)d); drawText(t, hx, hy - 0.022f, 0.016f, 0xFFFFFFFF, 1); }
    }
}
void infoTick() {
    float y = 0.02f;
    auto line = [&](const char* t) { drawText(lang::tr(t).c_str(), 0.985f, y, 0.019f, 0xFFFFFFFF, 2); y += 0.025f; };
    char t[96];
    if (iClock) { snprintf(t, sizeof t, "%02d:%02d", CLOCK::GET_CLOCK_HOURS(), CLOCK::GET_CLOCK_MINUTES()); line(t); }
    if (iSpeed) { Vehicle v = current(); snprintf(t, sizeof t, "%d km/h", (int)(ENTITY::GET_ENTITY_SPEED(v.valid() ? (Entity)v : (Entity)PLAYER::PLAYER_PED_ID()) * 3.6f)); line(t); }
    if (iFps) { static float fps = 60; float f = MISC::GET_FRAME_TIME(); if (f > 0) fps += (1 / f - fps) * 0.05f; snprintf(t, sizeof t, "%d img/s", (int)(fps + 0.5f)); line(t); }
    if (iPos) { Vector3 p = myPos(); snprintf(t, sizeof t, "X %.0f  Y %.0f  Z %.0f", p.x, p.y, p.z); line(t); }
    if (iCount) { snprintf(t, sizeof t, "Passants proches : %d", (int)nearby(VH_WORLD_PEDS, 100.0f).size()); line(t); }
}
void fireAt(const Vector3& from, const Vector3& to, uint32_t gun) {
    MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS(from, to, 30, TRUE, gun, PLAYER::PLAYER_PED_ID(), TRUE, -1.0f, FALSE);
}
void combatTick() {
    Ped me = PLAYER::PLAYER_PED_ID();
    ULONGLONG now = GetTickCount64();
    bool aiming = (aRapid || aTrigger) && PLAYER::IS_PLAYER_FREE_AIMING(PLAYER::GET_PLAYER_INDEX());
    bool shooting = aMagic && PED::IS_PED_SHOOTING(me);
    uint32_t gun = 0;
    if (aiming || shooting) { alignas(16) uint64_t h[2] = {}; WEAPON::GET_CURRENT_PED_WEAPON(me, (Any)h, TRUE, 0); gun = (uint32_t)h[0]; if (!gun) gun = armed; }
    if (aiming && aRapid && gun && keyHeld(VK_LBUTTON) && now - lastRapid > 45) {
        lastRapid = now;
        float dx, dy, dz; Vector3 r; camWay(dx, dy, dz, r);
        Vector3 from = myPos(), cam = CAM::GET_FINAL_RENDERED_CAM_COORD(), to = cam;
        to.x += 200 * dx; to.y += 200 * dy; to.z += 200 * dz; from.x += dx; from.y += dy; from.z += 0.6f + dz;
        fireAt(from, to, gun);
    }
    if (aiming && aTrigger && gun && now - lastTrigger > 250) {
        alignas(16) Ped t;
        if (PLAYER::GET_ENTITY_PLAYER_IS_FREE_AIMING_AT(PLAYER::GET_PLAYER_INDEX(), (Any)&t) && t.valid() && ENTITY::IS_ENTITY_A_PED(t) && !isGuard(t)) {
            lastTrigger = now;
            Vector3 to = ENTITY::GET_ENTITY_COORDS(t, TRUE); to.z += 0.4f;
            Vector3 from = myPos(); from.z += 0.6f;
            fireAt(from, to, gun);
        }
    }
    if (shooting && gun) {  // la cible la plus proche du centre de l'ecran
        Entity best; float score = 0.2f;
        for (const Entity& p : nearby(VH_WORLD_PEDS, 100.0f)) {
            if (ENTITY::IS_ENTITY_DEAD(p)) continue;
            Vector3 q = ENTITY::GET_ENTITY_COORDS(p, TRUE); float x, y;
            if (!worldToScreen(&q, &x, &y)) continue;
            float s = fabsf(x - 0.5f) + fabsf(y - 0.5f);
            if (s < score) { score = s; best = p; }
        }
        if (best.valid()) {
            Vector3 to = ENTITY::GET_ENTITY_COORDS(best, TRUE); to.z += 0.6f;
            Vector3 from = to; from.z += 0.8f;
            fireAt(from, to, gun);
        }
    }
    if (aMelee && now - lastMelee > 600 && PED::IS_PED_IN_MELEE_COMBAT(me) && keyHeld(VK_LBUTTON)) {
        std::vector<Entity> l = nearby(VH_WORLD_PEDS, 2.5f);
        if (!l.empty()) {
            lastMelee = now;
            Vector3 v = ENTITY::GET_ENTITY_FORWARD_VECTOR(me); v.x *= 30; v.y *= 30; v.z = 12;
            ENTITY::SET_ENTITY_VELOCITY(l.front(), v);
        }
    }
}
// Ce qui doit etre entretenu a chaque image, menu ouvert ou non.
void worldTick() {
    Ped me = PLAYER::PLAYER_PED_ID();
    ULONGLONG now = GetTickCount64();
    bool dead = ENTITY::IS_ENTITY_DEAD(me);
    if (dead && !wasDead) { deathPos = myPos(); hasDeath = true; }
    wasDead = dead;
    animTick(); combatTick();
    if (pJump) { bool j = PED::IS_PED_JUMPING(me); if (j && !jumped) {
        Vector3 v = ENTITY::GET_ENTITY_FORWARD_VECTOR(me); v.x *= pJumpPower / 2.0f; v.y *= pJumpPower / 2.0f; v.z = (float)pJumpPower; ENTITY::SET_ENTITY_VELOCITY(me, v); } jumped = j; }
    if (pRun) PED::SET_PED_MOVE_RATE_OVERRIDE(me, 1.5f);
    if (pStamina) PED::_RESTORE_PED_STAMINA(me, 100.0f);
    Vehicle car = current();
    if ((pFly || pSuperFly) && !car.valid() && !freeCam) { flying = true; ENTITY::SET_ENTITY_HAS_GRAVITY(me, FALSE);
        ENTITY::SET_ENTITY_VELOCITY(me, steer(pSuperFly ? 70.0f : (float)pFlySpeed)); }
    else if (flying) { flying = false; ENTITY::SET_ENTITY_HAS_GRAVITY(me, TRUE); }
    if (!car.valid() && !flying) {
        bool fwd = keyHeld('Z') || keyHeld('W');
        if (pSprint && fwd && TASK::IS_PED_SPRINTING(me)) { Vector3 v = ENTITY::GET_ENTITY_FORWARD_VECTOR(me); v.x *= pSprintSpeed; v.y *= pSprintSpeed; v.z = -1; ENTITY::SET_ENTITY_VELOCITY(me, v); }
        if (pSwim && fwd && PED::IS_PED_SWIMMING(me)) { Vector3 v = ENTITY::GET_ENTITY_FORWARD_VECTOR(me); v.x *= 8; v.y *= 8; v.z = 0; ENTITY::SET_ENTITY_VELOCITY(me, v); }
        if (pSoft && PED::IS_PED_FALLING(me) && ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(me, FALSE) < 6.0f) { Vector3 v; v.z = -3; ENTITY::SET_ENTITY_VELOCITY(me, v); }
    }
    if (wNoTraffic) { VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.0f); VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME(0.0f); }
    if (wNoPeds) PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME(0.0f);
    if (freeCam) {
        Vector3 v = steer((float)gCamSpeed); float t = MISC::GET_FRAME_TIME();
        camPos.x += v.x * t; camPos.y += v.y * t; camPos.z += v.z * t;
        CAM::SET_CAM_COORD(freeCam, camPos, FALSE); CAM::SET_CAM_ROT(freeCam, CAM::GET_GAMEPLAY_CAM_ROT(2), 2, TRUE);
    }
    if (gNoShake) CAM::STOP_GAMEPLAY_CAM_SHAKING(TRUE);
    if (gNoCine) _UNNAMED::VI_STOP_CINEMATIC_CAM();
    if (gAimSlow < 100 || aimSlowed) {
        bool a = gAimSlow < 100 && PLAYER::IS_PLAYER_FREE_AIMING(PLAYER::GET_PLAYER_INDEX());
        if (a != aimSlowed) { aimSlowed = a; MISC::SET_TIME_SCALE((a ? gAimSlow : gSpeed) / 100.0f); }
    }
    espTick(); infoTick();
    if (revealStep >= 0) {  // quelques points par image pour couvrir toute la carte
        for (int i = 0; i < 8 && revealStep < 80 * 80; ++i, ++revealStep) {
            Vector3 p; p.x = -10000.0f + 250.0f * (revealStep % 80); p.y = -10000.0f + 250.0f * (revealStep / 80);
            HUD::SET_MINIMAP_FOW_REVEAL_COORDINATE(p, 0);
        }
        if (revealStep >= 80 * 80) { revealStep = -1; say("Carte revelee"); }
    }
    if (wStorm && now - lastStorm > 2500) { lastStorm = now; MISC::FORCE_LIGHTNING_FLASH(); }
    if (now - lastClock > 1000) {
        lastClock = now;
        if (wClockSpeed) CLOCK::ADD_TO_CLOCK_TIME(0, wClockSpeed, 0);
        if (wRealTime) { SYSTEMTIME s; GetLocalTime(&s); CLOCK::SET_CLOCK_TIME(s.wHour, s.wMinute, s.wSecond, FALSE); }
        if (wAutoTp && HUD::IS_WAYPOINT_ACTIVE()) { Vector3 w = MAP::_GET_WAYPOINT_COORDS(); if (dist(w, lastAutoTp) > 2) { lastAutoTp = w; beforeTp = myPos(); hasBeforeTp = true; startTeleport(); } }
    }
    if (now - groupSlow > 500) { groupSlow = now; guardsTick(); }
    if (wPunish) for (const Entity& p : nearby(VH_WORLD_PEDS, 60.0f)) {
        if (!ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(me, p, TRUE, TRUE)) continue;
        ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(me);
        if (wPunish == 1) ENTITY::FREEZE_ENTITY_POSITION(p, TRUE);
        else if (wPunish == 2) FIRE::ADD_EXPLOSION(ENTITY::GET_ENTITY_COORDS(p, TRUE), 2, 1.0f, TRUE, FALSE, 0.5f);
        else if (wPunish == 3) erase(p);
        else ignite(p);
        break;
    }
    if (now - playerSlow < 500) return;
    playerSlow = now;
    if (pGod) { ENTITY::SET_ENTITY_INVINCIBLE(me, TRUE); ENTITY::SET_ENTITY_CAN_BE_DAMAGED(me, FALSE); }
    if (pDemi && !dead) ENTITY::SET_ENTITY_HEALTH(me, ENTITY::GET_ENTITY_MAX_HEALTH(me, FALSE), Entity{}, FALSE, FALSE);
    if (pNoRagdoll) PED::SET_PED_CAN_RAGDOLL(me, FALSE);
    if (pNoBlood) PED::CLEAR_PED_BLOOD_DAMAGE(me);
    if (pPolice) PLAYER::SET_POLICE_IGNORE_PLAYER(me, TRUE);
    if (pInvisible) ENTITY::SET_ENTITY_VISIBLE(me, FALSE);
    if (pWet) PED::SET_PED_WETNESS_HEIGHT(me, 2.0f);
    if (pLockWanted && !neverWanted) { PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me); if (pWanted) PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(me, pWanted); }
    if (aNoRecoil) noRecoil(true);
}
