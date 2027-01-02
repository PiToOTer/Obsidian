// ---- options du vehicule, voiture a distance, interaction, editeur de monde, balises, ESP squelette ----
bool vGod = false, vClean = false, vBoost = false, vJump = false, vFly = false, vTyres = false, vFlying = false, vGodSet = false, vTyresSet = false;
int vBoostPower = 45;
Vehicle lastCarSeen, godCar, tyreCar, flyCar; ULONGLONG vSlow = 0, lastHop = 0;
bool tHack = false; int hackAction = 0; Entity hackTarget; std::atomic<bool> hackReady{false};
bool bSaved = false, bWay = false, bCar = false, bDeath = false, eBones = false, eCars = false;

void freeGodCar() {
    if (vGodSet && ENTITY::DOES_ENTITY_EXIST(godCar)) { ENTITY::SET_ENTITY_INVINCIBLE(godCar, FALSE); VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(godCar, TRUE); }
    vGodSet = false;
}
void freeTyres() { if (vTyresSet && ENTITY::DOES_ENTITY_EXIST(tyreCar)) VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(tyreCar, TRUE); vTyresSet = false; }
void carTick() {
    Vehicle v = current(); ULONGLONG now = GetTickCount64();
    if (v.valid() && !(v == lastCarSeen)) { lastCarSeen = v; }
    if (vGodSet && !(v == godCar)) freeGodCar();
    if (vTyresSet && !(v == tyreCar)) freeTyres();
    if (vFlying && (!vFly || !v.valid() || !(v == flyCar))) {
        if (ENTITY::DOES_ENTITY_EXIST(flyCar)) ENTITY::SET_ENTITY_HAS_GRAVITY(flyCar, TRUE);
        vFlying = false;
    }
    if (!v.valid() || freeCam) return;
    if (vFly) {
        vFlying = true; flyCar = v; ENTITY::SET_ENTITY_HAS_GRAVITY(v, FALSE);
        Vector3 r = CAM::GET_GAMEPLAY_CAM_ROT(2); r.y = 0;
        ENTITY::SET_ENTITY_ROTATION(v, r, 2, TRUE); ENTITY::SET_ENTITY_VELOCITY(v, steer(35.0f));
    } else {
        if (vBoost && keyHeld('X')) VEHICLE::SET_VEHICLE_FORWARD_SPEED(v, (float)vBoostPower, FALSE);
        if (vJump && keyHeld('C') && now - lastHop > 900 && VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(v)) {
            lastHop = now; Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(v); float s = ENTITY::GET_ENTITY_SPEED(v);
            f.x *= s; f.y *= s; f.z = 9; ENTITY::SET_ENTITY_VELOCITY(v, f);
        }
    }
    if (now - vSlow < 500) return;
    vSlow = now;
    if (vGod) { godCar = v; vGodSet = true; ENTITY::SET_ENTITY_INVINCIBLE(v, TRUE); VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(v, FALSE); }
    if (vTyres) { tyreCar = v; vTyresSet = true; VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(v, FALSE); }
    if (vClean) VEHICLE::SET_VEHICLE_DIRT_LEVEL(v, 0.0f);
}
// Agit sur la derniere voiture conduite, meme de loin.
void remote(std::function<void(Vehicle)> f) {
    if (!lastCarSeen.valid() || !ENTITY::DOES_ENTITY_EXIST(lastCarSeen)) return say("Conduisez d'abord une voiture");
    f(lastCarSeen);
}
void carMore(Menu m);
void carRows(Menu m) {
    if (page >= 2) return carMore(m);
    if (page == 0) {
        m.flip("Voiture invincible", &vGod, [](bool on) { if (!on) freeGodCar(); });
        m.flip("Pneus increvables", &vTyres, [](bool on) { if (!on) freeTyres(); });
        m.flip("Toujours propre", &vClean);
        m.flip("Turbo (touche X)", &vBoost);
        m.number("Puissance du turbo", &vBoostPower, 5, 20, 120, " m/s");
        m.flip("Saut de voiture (touche C)", &vJump);
        m.flip("Voiture volante", &vFly);
        m.act("Remettre sur ses roues", [] { Vehicle v = current(); if (!v.valid()) return say("Montez dans une voiture"); VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, TRUE, 0, FALSE); });
        m.sub("Voiture a distance", 1); m.sub("Conduite avancee", 2); m.sub("Pilote automatique", 3); m.sub("Signaux, vitres et places", 4);
    } else {
        m.act("L'amener a moi", [] { remote([](Vehicle v) { ENTITY::SET_ENTITY_COORDS_NO_OFFSET(v, ahead(5.0f), FALSE, FALSE, FALSE, 0); VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(v, TRUE, 0, FALSE); say("Voiture amenee"); }); });
        m.act("Monter dedans", [] { remote([](Vehicle v) { PED::SET_PED_INTO_VEHICLE(PLAYER::PLAYER_PED_ID(), v, -1); }); });
        m.act("Verrouiller", [] { remote([](Vehicle v) { VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 2); say("Voiture verrouillee"); }); });
        m.act("Deverrouiller", [] { remote([](Vehicle v) { VEHICLE::SET_VEHICLE_DOORS_LOCKED(v, 1); say("Voiture deverrouillee"); }); });
        m.act("Ouvrir les portieres", [] { remote([](Vehicle v) { for (int i = 0; i < 6; ++i) VEHICLE::SET_VEHICLE_DOOR_OPEN(v, i, FALSE, FALSE); }); });
        m.act("Fermer les portieres", [] { remote([](Vehicle v) { VEHICLE::SET_VEHICLE_DOORS_SHUT(v, FALSE); }); });
        m.act("Demarrer le moteur", [] { remote([](Vehicle v) { VEHICLE::SET_VEHICLE_ENGINE_ON(v, TRUE, TRUE, FALSE); }); });
        m.act("Couper le moteur", [] { remote([](Vehicle v) { VEHICLE::SET_VEHICLE_ENGINE_ON(v, FALSE, TRUE, TRUE); }); });
        m.act("Reparer a distance", [] { remote([](Vehicle v) { VEHICLE::SET_VEHICLE_FIXED(v); say("Voiture reparee et lavee"); }); });
        m.act("La faire exploser", [] { remote([](Vehicle v) { FIRE::ADD_EXPLOSION(ENTITY::GET_ENTITY_COORDS(v, TRUE), 2, 1.0f, TRUE, FALSE, 0.5f); }); });
    }
}

// ---- Interaction : vise, choisit, agit ----
struct HackAct { const char* name; int who; void (*run)(Entity); };  // who : 1 passant, 2 voiture, 4 objet
const HackAct HACKS[] = {
    {"Monter dedans", 2, [](Entity e) { PED::SET_PED_INTO_VEHICLE(PLAYER::PLAYER_PED_ID(), e, -1); }},
    {"Reparer", 2, [](Entity e) { VEHICLE::SET_VEHICLE_FIXED(e); }},
    {"Deverrouiller", 2, [](Entity e) { VEHICLE::SET_VEHICLE_DOORS_LOCKED(e, 1); }},
    {"Couper le moteur", 2, [](Entity e) { VEHICLE::SET_VEHICLE_ENGINE_ON(e, FALSE, TRUE, TRUE); }},
    {"Pousser a fond", 2, [](Entity e) { VEHICLE::SET_VEHICLE_FORWARD_SPEED(e, 60.0f, FALSE); }},
    {"Crever les pneus", 2, [](Entity e) { for (int i = 0; i < 8; ++i) VEHICLE::SET_VEHICLE_TYRE_BURST(e, i, TRUE, 1000.0f); }},
    {"Soigner", 1, [](Entity e) { ENTITY::SET_ENTITY_HEALTH(e, ENTITY::GET_ENTITY_MAX_HEALTH(e, FALSE), Entity{}, FALSE, FALSE); }},
    {"Recruter comme garde", 1, [](Entity e) { addGuard(e); }},
    {"Mains en l'air", 1, [](Entity e) { TASK::TASK_HANDS_UP(e, 8000, PLAYER::PLAYER_PED_ID(), -1, 0); }},
    {"Amener a moi", 7, [](Entity e) { ENTITY::SET_ENTITY_COORDS_NO_OFFSET(e, ahead(4.0f), FALSE, FALSE, FALSE, 0); }},
    {"Geler", 7, [](Entity e) { ENTITY::FREEZE_ENTITY_POSITION(e, TRUE); }},
    {"Degeler", 7, [](Entity e) { ENTITY::FREEZE_ENTITY_POSITION(e, FALSE); }},
    {"Lancer en l'air", 7, [](Entity e) { Vector3 v; v.z = 25; ENTITY::SET_ENTITY_VELOCITY(e, v); }},
    {"Exploser", 7, [](Entity e) { FIRE::ADD_EXPLOSION(ENTITY::GET_ENTITY_COORDS(e, TRUE), 2, 1.0f, TRUE, FALSE, 0.5f); }},
    {"Supprimer", 7, [](Entity e) { erase(e); }},
};
int kindOf(Entity e) { return ENTITY::IS_ENTITY_A_PED(e) ? 1 : ENTITY::IS_ENTITY_A_VEHICLE(e) ? 2 : ENTITY::IS_ENTITY_AN_OBJECT(e) ? 4 : 0; }
Entity aimedEntity(float range) {
    Vector3 from = CAM::GET_FINAL_RENDERED_CAM_COORD(), to = from; float dx, dy, dz; Vector3 r; camWay(dx, dy, dz, r);
    to.x += range * dx; to.y += range * dy; to.z += range * dz;
    VhRayHit hit; Ped me = PLAYER::PLAYER_PED_ID();
    if (raycast(&from, &to, VH_RAY_ALL, me, VH_RAY_THROUGH_GLASS, &hit) <= 0 || !hit.entity.valid() || !ENTITY::DOES_ENTITY_EXIST(hit.entity)) return Entity{};
    Vehicle mine = current();
    return hit.entity == me || (mine.valid() && hit.entity == mine) || !kindOf(hit.entity) ? Entity{} : hit.entity;
}
std::vector<const HackAct*> hacksFor(Entity e) {
    std::vector<const HackAct*> l; const int k = kindOf(e);
    for (const HackAct& h : HACKS) if (h.who & k) l.push_back(&h);
    return l;
}
void hackKey(DWORD k) {
    if (!hackTarget.valid() || !ENTITY::DOES_ENTITY_EXIST(hackTarget)) return;
    auto l = hacksFor(hackTarget); const int n = (int)l.size(); if (!n) return;
    hackAction = ((hackAction % n) + n) % n;
    if (k == VK_PRIOR) hackAction = (hackAction + n - 1) % n;
    if (k == VK_NEXT) hackAction = (hackAction + 1) % n;
    if (k == VK_END) { const char* what = l[hackAction]->name; l[hackAction]->run(hackTarget); say(what); }
}
void hackTick(bool menuOpen, uint32_t accent) {
    if (!tHack || menuOpen) { hackReady = false; hackTarget = Entity{}; return; }
    Entity e = aimedEntity(80.0f);
    if (!(e == hackTarget) && kindOf(e) != (hackTarget.valid() ? kindOf(hackTarget) : 0)) hackAction = 0;
    hackTarget = e; hackReady = e.valid();
    if (!e.valid()) return;
    auto l = hacksFor(e); const int n = (int)l.size(); if (!n) return;
    hackAction = ((hackAction % n) + n) % n;
    Vector3 p = ENTITY::GET_ENTITY_COORDS(e, TRUE); float x, y;
    if (!worldToScreen(&p, &x, &y)) return;
    const float w = 0.16f; x += 0.03f; if (x + w > 0.99f) x = 0.99f - w; if (y < 0.12f) y = 0.12f; if (y > 0.78f) y = 0.78f;
    char d[40]; snprintf(d, sizeof d, "%d m", (int)dist(p, myPos()));
    const char* kinds[] = {"", "Passant", "Vehicule", "", "Objet"};
    drawRect(x, y - 0.034f, w, 0.030f, 0x0B0B10F0); drawRect(x, y - 0.034f, 0.002f, 0.030f, accent);
    drawText(lang::tr(kinds[kindOf(e)]).c_str(), x + 0.008f, y - 0.029f, 0.019f, 0xFFFFFFFF, 0); drawText(d, x + w - 0.006f, y - 0.029f, 0.019f, 0xA8A8B8FF, 2);
    for (int i = -1; i <= 1; ++i) {
        const float yy = y + 0.028f * (i + 1);
        drawRect(x, yy, w, 0.027f, i ? 0x14141CD8 : 0x26263AF4); if (!i) drawRect(x, yy, 0.002f, 0.027f, accent);
        if (n > 1 || !i) drawText(lang::tr(l[(hackAction + i + n) % n]->name).c_str(), x + 0.010f, yy + 0.005f, 0.018f, i ? 0x9A9AAAFF : 0xFFFFFFFF, 0);
    }
    drawText(lang::tr("Page haut / bas : choisir   Fin : agir").c_str(), x, y + 0.088f, 0.015f, 0xA8A8B8FF, 0);
}

// ---- Editeur de monde : objets poses, deplaces, enregistres ----
struct Placed { Entity e; uint64_t key; Vector3 pos, rot; bool solid; };
std::vector<Placed> scene; int pick = 0, moveStep = 50, turnStep = 15;
std::wstring sceneFile() { return file() + L".scene"; }
Placed* picked() {
    for (size_t i = 0; i < scene.size(); ++i) if (!ENTITY::DOES_ENTITY_EXIST(scene[i].e)) scene.erase(scene.begin() + i--);
    if (scene.empty()) return nullptr;
    pick = ((pick % (int)scene.size()) + (int)scene.size()) % (int)scene.size();
    return &scene[pick];
}
void putPlaced(Placed& p) {
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(p.e, p.pos, FALSE, FALSE, FALSE, 0);
    ENTITY::SET_ENTITY_ROTATION(p.e, p.rot, 2, TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(p.e, p.solid ? TRUE : FALSE);
}
bool place(uint64_t key, const Vector3& at, const Vector3& rot, bool solid) {
    if (scene.size() >= 150) { say("Scene complete (150 objets)"); return false; }
    Object o; if (!spawnObject(key, at, &o)) { say("Objet refuse (voir ViceHook.log)"); return false; }
    ENTITY::SET_ENTITY_AS_MISSION_ENTITY(o, TRUE, TRUE);
    scene.push_back({o, key, at, rot, solid}); pick = (int)scene.size() - 1; putPlaced(scene.back());
    return true;
}
void shift(int axis, float metres) { if (Placed* p = picked()) { (axis == 0 ? p->pos.x : axis == 1 ? p->pos.y : p->pos.z) += metres; putPlaced(*p); } }
void turn(int axis, float degrees) { if (Placed* p = picked()) { (axis == 0 ? p->rot.x : axis == 1 ? p->rot.y : p->rot.z) += degrees * 0.0174533f; putPlaced(*p); } }
void saveScene() {
    picked(); if (scene.empty()) return say("Aucun objet a enregistrer");
    FILE* f = _wfopen(sceneFile().c_str(), L"w"); if (!f) return say("Ecriture impossible");
    for (const Placed& p : scene) fprintf(f, "%llx %f %f %f %f %f %f %d\n", (unsigned long long)p.key, p.pos.x, p.pos.y, p.pos.z, p.rot.x, p.rot.y, p.rot.z, (int)p.solid);
    fclose(f); say("Scene enregistree : " + std::to_string(scene.size()));
}
std::deque<Placed> sceneTodo;
void clearScene() { for (Placed& p : scene) erase(p.e); scene.clear(); sceneTodo.clear(); pick = 0; }
void loadScene() {
    FILE* f = _wfopen(sceneFile().c_str(), L"r"); if (!f) return say("Aucune scene enregistree");
    clearScene(); Placed p{}; unsigned long long k; int solid;
    while (sceneTodo.size() < 150 && fscanf(f, "%llx %f %f %f %f %f %f %d", &k, &p.pos.x, &p.pos.y, &p.pos.z, &p.rot.x, &p.rot.y, &p.rot.z, &solid) == 8) { p.key = k; p.solid = solid != 0; sceneTodo.push_back(p); }
    fclose(f); say("Chargement de la scene...");
}
void sceneTick() {  // un objet par image : le jeu ne se fige pas
    if (sceneTodo.empty()) return;
    Placed p = sceneTodo.front(); sceneTodo.pop_front();
    place(p.key, p.pos, p.rot, p.solid);
    if (sceneTodo.empty()) say("Scene chargee : " + std::to_string(scene.size()));
}

int toolCat = 0, toolGroup = 0;
void toolRows(Menu m) {
    if (page == 0) {
        m.flip("Interaction (viser pour agir)", &tHack);
        m.sub("Editeur de monde", 1); m.sub("Balises 3D", 2); m.sub("ESP avance", 3);
    } else if (page == 1) {
        m.sub("Poser un objet", 4);
        Placed* p = picked(); char t[80];
        snprintf(t, sizeof t, "Objet choisi : < %d / %d >", p ? pick + 1 : 0, (int)scene.size());
        m.choose(t, [](int d) { pick += d; picked(); });
        m.number("Pas de deplacement", &moveStep, 10, 10, 500, " cm");
        m.number("Pas de rotation", &turnStep, 5, 5, 90, " deg");
        const char* axes[] = {"Deplacer : est / ouest", "Deplacer : nord / sud", "Deplacer : haut / bas"};
        for (int i = 0; i < 3; ++i) m.choose(std::string(axes[i]) + " : < >", [i](int d) { shift(i, d * moveStep / 100.0f); });
        const char* turns[] = {"Incliner : avant / arriere", "Incliner : gauche / droite", "Tourner"};
        for (int i = 0; i < 3; ++i) m.choose(std::string(turns[i]) + " : < >", [i](int d) { turn(i, (float)(d * turnStep)); });
        m.act(std::string("Objet fixe") + (p && p->solid ? " : OUI" : " : non"), [] { if (Placed* p = picked()) { p->solid = !p->solid; if (!p->solid) ENTITY::SET_ENTITY_DYNAMIC(p->e, TRUE); putPlaced(*p); } });
        m.act("Dupliquer", [] { if (Placed* p = picked()) { Placed c = *p; c.pos.x += 1; place(c.key, c.pos, c.rot, c.solid); } });
        m.act("L'amener devant moi", [] { if (Placed* p = picked()) { p->pos = ahead(3.0f); putPlaced(*p); } });
        m.act("Supprimer cet objet", [] { if (Placed* p = picked()) { erase(p->e); scene.erase(scene.begin() + pick); } });
        m.act("Enregistrer la scene", saveScene); m.act("Charger la scene", loadScene); m.act("Vider la scene", [] { clearScene(); say("Scene videe"); });
    } else if (page == 2) {
        m.flip("Balises sur mes positions", &bSaved); m.flip("Balise sur le marqueur", &bWay);
        m.flip("Balise sur ma voiture", &bCar); m.flip("Balise sur ma derniere mort", &bDeath);
    } else if (page == 3) {
        m.flip("Squelette des passants", &eBones); m.flip("Boites autour des vehicules", &eCars);
        m.number("Portee", &wRange, 20, 20, 300, " m");
    } else if (page == 4) {
        for (int c = 0; c < (int)(sizeof kProps / sizeof *kProps); ++c) m.sub(kProps[c].title, 5, [c] { toolCat = c; });
    } else if (page == 5) {
        for (int g = 0; g < kProps[toolCat].count; ++g) m.sub(kProps[toolCat].groups[g].title, 6, [g] { toolGroup = g; });
    } else if (page == 6) {
        const SpawnGroup& g = kProps[toolCat].groups[toolGroup];
        for (int i = 0; i < g.count; ++i) { uint64_t k = g.models[i].key; m.act(g.models[i].name, [k] { if (place(k, ahead(3.0f), Vector3{}, true)) say("Objet pose"); }); }
    }
}

// ---- Dessins dans le monde ----
void beacon(const Vector3& at, const std::string& name, uint32_t colour) {
    Vector3 top = at; top.z += 1.5f; float x, y, x2, y2;
    if (!worldToScreen(&top, &x, &y)) return;
    Vector3 foot = at; if (worldToScreen(&foot, &x2, &y2)) drawLine(x, y, x2, y2, 0.0015f, colour);
    char t[24]; const float d = dist(at, myPos()); if (d < 1000) snprintf(t, sizeof t, "%d m", (int)d); else snprintf(t, sizeof t, "%.1f km", d / 1000);
    const float w = 0.012f + getTextWidth(name.c_str(), 0.018f);
    drawRect(x - w / 2, y - 0.046f, w, 0.044f, 0x0B0B10D8); drawRect(x - w / 2, y - 0.0035f, w, 0.0025f, colour);
    drawText(name.c_str(), x, y - 0.043f, 0.018f, 0xFFFFFFFF, 1); drawText(t, x, y - 0.023f, 0.015f, 0xB8B8C8FF, 1);
}
int boneTag(const char* s) { uint32_t h = 0; for (; *s; ++s) { h = (h << 4) + (unsigned char)*s; uint32_t g = h & 0xF0000000u; if (g) h ^= g >> 24; h &= ~g; } return (int)(h % 0xFE8F) + 0x170; }
void skeleton(Ped p, uint32_t colour) {
    static const char* NAMES[] = {"SKEL_HEAD", "SKEL_NECK_1", "SKEL_PELVIS", "SKEL_L_UPPERARM", "SKEL_L_FOREARM", "SKEL_L_HAND", "SKEL_R_UPPERARM", "SKEL_R_FOREARM", "SKEL_R_HAND",
                                  "SKEL_L_THIGH", "SKEL_L_CALF", "SKEL_L_FOOT", "SKEL_R_THIGH", "SKEL_R_CALF", "SKEL_R_FOOT"};
    static const int LINKS[][2] = {{0, 1}, {1, 2}, {1, 3}, {3, 4}, {4, 5}, {1, 6}, {6, 7}, {7, 8}, {2, 9}, {9, 10}, {10, 11}, {2, 12}, {12, 13}, {13, 14}};
    static int tags[15] = {}; if (!tags[0]) for (int i = 0; i < 15; ++i) tags[i] = boneTag(NAMES[i]);
    float x[15], y[15]; bool ok[15]; const Vector3 root = ENTITY::GET_ENTITY_COORDS(p, TRUE);
    for (int i = 0; i < 15; ++i) { Vector3 b = PED::GET_PED_BONE_COORDS(p, tags[i], Vector3{}); ok[i] = dist(b, root) < 3 && worldToScreen(&b, &x[i], &y[i]); }
    for (auto& l : LINKS) if (ok[l[0]] && ok[l[1]]) drawLine(x[l[0]], y[l[0]], x[l[1]], y[l[1]], 0.0022f, colour);
}
void arTick(uint32_t accent) {
    if (bSaved) for (int i = 0; i < 5; ++i) if (used[i]) beacon(slot_[i], lang::tr("position") + " " + std::to_string(i + 1), accent);
    if (bWay && HUD::IS_WAYPOINT_ACTIVE()) { Vector3 w = MAP::_GET_WAYPOINT_COORDS(); if (w.z == 0) w.z = myPos().z; beacon(w, lang::tr("Marqueur"), 0xF5C542FF); }
    if (bCar && lastCarSeen.valid() && !current().valid() && ENTITY::DOES_ENTITY_EXIST(lastCarSeen)) beacon(ENTITY::GET_ENTITY_COORDS(lastCarSeen, TRUE), lang::tr("Ma voiture"), 0x4ADE80FF);
    if (bDeath && hasDeath) beacon(deathPos, lang::tr("Derniere mort"), 0xF87171FF);
    if (eBones) { int n = 0; for (const Entity& p : nearby(VH_WORLD_PEDS, (float)wRange)) { if (++n > 24) break; skeleton(p, accent); } }
    if (eCars) for (const Entity& c : nearby(VH_WORLD_VEHICLES, (float)wRange)) {
        Vector3 a = ENTITY::GET_ENTITY_COORDS(c, TRUE), b = a; a.z -= 0.8f; b.z += 1.0f; float ax, ay, bx, by;
        if (!worldToScreen(&a, &ax, &ay) || !worldToScreen(&b, &bx, &by)) continue;
        const float w = fabsf(ay - by) * 0.55f; box(bx - w, by, bx + w, ay, accent);
    }
}
