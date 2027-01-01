// ---- Armes ----
std::atomic<bool> typing{false};
int wgroup = 0; uint32_t armed = 0;
// START_ENTITY_FIRE fait une faute memoire sur cette version du jeu : flamme d'explosion a la place.
void ignite(Entity e) { FIRE::ADD_EXPLOSION(ENTITY::GET_ENTITY_COORDS(e, TRUE), 3, 1.0f, TRUE, FALSE, 0.1f); }
bool fxBoom = false, fxFire = false, fxCars = false, fxOne = false, fxAmmo = false;
int gunMode = 0, boomType = 2, carKind = 0, carSpeed = 70; bool fxNuke = false, fxLaser = false;
bool fxStrike = false, fxSpread = false, fxGrab = false, holding = false;
Entity grabbed; struct Bomb { Vector3 pos; ULONGLONG at; }; std::deque<Bomb> bombs;
std::deque<Entity> shot;
std::deque<Entity> spare;  // voitures preparees d'avance pour le canon, invisibles
int spareKind = -1; std::vector<uint64_t> spareModels;
// Lance-billets : chaque tir lance un sac ; marcher dessus verse 5000 $ en liquide.
bool fxMoney = false; struct Bag { Entity obj; ULONGLONG born; }; std::deque<Bag> bags; ULONGLONG lastBag = 0;
void dropBag(Entity e) {
    if (ENTITY::DOES_ENTITY_EXIST(e)) { ENTITY::SET_ENTITY_AS_MISSION_ENTITY(e, TRUE, TRUE); ENTITY::DELETE_ENTITY((Any)&e); }
}
void collectBags() {
    if (bags.empty()) return;
    Vector3 me = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), TRUE);
    ULONGLONG now = GetTickCount64();
    for (size_t i = 0; i < bags.size(); ++i) {
        if (!ENTITY::DOES_ENTITY_EXIST(bags[i].obj)) { bags.erase(bags.begin() + i--); continue; }
        Vector3 p = ENTITY::GET_ENTITY_COORDS(bags[i].obj, TRUE);
        float dx = p.x - me.x, dy = p.y - me.y, dz = p.z - me.z;
        if (now < bags[i].born + 1000 || dx * dx + dy * dy > 3.0f || dz * dz > 4.0f) continue;
        if (!moneyAdd(VH_MONEY_WALLET, 5000)) { say("Le jeu refuse l'argent (voir ViceHook.log)"); bags[i].born = now + 3000; continue; }
        say("+ 5000 $ en liquide");
        dropBag(bags[i].obj); bags.erase(bags.begin() + i--);
    }
}
void throwBag(Vector3 from, float dx, float dy, float dz) {
    Vector3 p = from; p.x += 4 * dx; p.y += 4 * dy; p.z += 4 * dz;
    Entity bag;
    if (!spawnObject(vm::name64("prop_am_bag_player_duffle_gym_02a"), p, &bag)) return say("Sac impossible (voir ViceHook.log)");
    ENTITY::SET_ENTITY_DYNAMIC(bag, TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(bag, FALSE);
    Vector3 v = p; v.x = dx * 14; v.y = dy * 14; v.z = dz * 14 + 3;
    ENTITY::SET_ENTITY_VELOCITY(bag, v);
    bags.push_back({bag, GetTickCount64()});
    if (bags.size() > 30) { dropBag(bags.front().obj); bags.pop_front(); }
}
 ULONGLONG lastCar = 0, lastAmmo = 0;
const char* WGROUPS[] = {"Pistolets", "Revolvers", "Mitraillettes", "Fusils a pompe", "Fusils d'assaut", "Fusils tactiques",
    "Fusils de precision", "Mitrailleuses", "Lanceurs", "Armes de jet", "Speciales", "Corps a corps", "Outils", "Sport", "Divers"};
std::string weaponName(uint32_t key) {
    for (const WeaponGroup& g : kWeapons) for (int i = 0; i < g.count; ++i) if (g.weapons[i].key == key) return g.weapons[i].name;
    return "Arme inconnue";
}
void give(uint32_t key) {
    if (giveWeapon(PLAYER::PLAYER_PED_ID(), key)) { armed = key; say("Arme recue : " + weaponName(key)); }
    else say("Le jeu refuse cette arme (ou vous l'avez deja)");
}
std::vector<VhAmmo> held() {
    VhAmmo a[64]; int n = pedAmmo(PLAYER::PLAYER_PED_ID(), a, 64);
    return std::vector<VhAmmo>(a, a + (n < 0 ? 0 : n > 64 ? 64 : n));
}
void fill(int total) {
    for (const VhAmmo& a : held()) if (a.weapon == armed) {
        if (pedAmmoSet(PLAYER::PLAYER_PED_ID(), a.weapon, a.magazineSize, total < a.magazineSize ? a.magazineSize : total)) return say("Munitions remplies");
    }
    say("Sortez d'abord l'arme");
}
void nextArmed(int d) {
    std::vector<VhAmmo> h = held();
    if (h.empty()) return say("Sortez une arme");
    int i = 0; for (size_t k = 0; k < h.size(); ++k) if (h[k].weapon == armed) i = (int)k + d;
    armed = h[(i + (int)h.size()) % h.size()].weapon;
}
// Images des armes : celles du jeu lui-meme (table du menu d'exemple ViceHook, nativepictures.h, licence MIT),
// affichees tout de suite. Les rares armes absentes de la table sont fabriquees par ViceHook comme avant.
std::vector<uint32_t> allKeys() {
    std::vector<uint32_t> k;
    for (const WeaponGroup& g : kWeapons) for (int i = 0; i < g.count; ++i) k.push_back(g.weapons[i].key);
    return k;
}
int thumbOf(uint32_t key) {
    static std::map<uint32_t, int> done;
    auto it = done.find(key);
    if (it != done.end()) return it->second;
    for (const vm::native::Binding& b : vm::native::inventory) if (b.row == key) {
        char path[48]; snprintf(path, sizeof path, "game-preview:i/%016llx", (unsigned long long)b.texture);
        int t = createTexture(path);
        if (t == -2) return -2;  // le jeu ouvre ses images : reessayer a l'image suivante
        if (t >= 0) return done[key] = t;
        break;  // refusee : on passe a l'image fabriquee
    }
    char id[12]; snprintf(id, sizeof id, "%08x", key);
    int t = thumbGet("weapon", id, 256);
    if (t != -2) done[key] = t;
    return t;
}
void prewarm() {
    static std::vector<uint32_t> todo = allKeys();
    static size_t at = 0; static int tick = 0;
    if (todo.empty() || ++tick % 4) return;
    at %= todo.size();
    if (thumbOf(todo[at]) != -2) todo.erase(todo.begin() + at); else ++at;
}
void preloadGroup(int g) {
    static int last = -1; static int tick = 0;
    if (g == last && ++tick % 60) return;
    last = g;
    std::vector<int> ids;
    for (int i = 0; i < kWeapons[g].count; ++i) { int t = thumbOf(kWeapons[g].weapons[i].key); if (t >= 0) ids.push_back(t); }
    if (!ids.empty()) preloadTextures(ids.data(), (int)ids.size());
}
// ---- Portal gun : les tirs posent un portail bleu puis un orange, en alternance ----
const uint32_t PISTOL = 0x7F0243FE, PORTALPIC = 0xFFFFFFFF;
int portalTex = -1;  // image fournie par le joueur (PortalGun.png), sinon celle du pistolet du jeu
bool fxPortal = false, portalBlocked = false; int portalNext = 0; ULONGLONG lastPortal = 0;
struct Portal { bool on = false; Vector3 pos, n; ULONGLONG fired = 0, open = 0; Vector3 muzzle; } portals[2];
ULONGLONG flashAt = 0; uint32_t flashColour = 0;
float dot3(const Vector3& a, const Vector3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
void setPortal(bool on) {
    fxPortal = on; portals[0].on = portals[1].on = false; portalNext = 0; portalBlocked = false;
    if (on && giveWeapon(PLAYER::PLAYER_PED_ID(), PISTOL)) armed = PISTOL;
    say(on ? "Portal gun : tirez le bleu, puis l'orange" : "Portal gun retire");
}
void shootPortal(const VhRayHit& hit) {
    ULONGLONG now = GetTickCount64();
    if (now - lastPortal < 500) return;
    if (hit.entity.valid() && ENTITY::DOES_ENTITY_EXIST(hit.entity) &&
        (ENTITY::IS_ENTITY_A_VEHICLE(hit.entity) || ENTITY::IS_ENTITY_A_PED(hit.entity))) return say("Visez un mur ou le sol");
    lastPortal = now;
    Ped me = PLAYER::PLAYER_PED_ID();
    Vector3 muzzle = ENTITY::GET_ENTITY_COORDS(me, TRUE); muzzle.z += 0.4f;
    Vector3 d = hit.pos; d.x -= muzzle.x; d.y -= muzzle.y; d.z -= muzzle.z;
    ULONGLONG travel = 90 + (ULONGLONG)(sqrtf(dot3(d, d)) * 4);  // le tir met un instant a arriver
    portals[portalNext] = {true, hit.pos, hit.normal, now, now + travel, muzzle};
    say(portalNext ? "Portail orange pose" : "Portail bleu pose");
    portalNext ^= 1;
}
// Cache derriere un mur ?
bool seen(const Vector3& target) {
    Vector3 cam = CAM::GET_FINAL_RENDERED_CAM_COORD(), to = target;
    VhRayHit hit;
    if (raycast(&cam, &to, VH_RAY_ALL, PLAYER::PLAYER_PED_ID(), VH_RAY_THROUGH_GLASS, &hit) <= 0) return true;
    Vector3 a = hit.pos; a.x -= cam.x; a.y -= cam.y; a.z -= cam.z;
    Vector3 b = to; b.x -= cam.x; b.y -= cam.y; b.z -= cam.z;
    return sqrtf(dot3(a, a)) > sqrtf(dot3(b, b)) - 0.6f;
}
uint32_t alpha(uint32_t rgb, float a) { return (rgb << 8) | (uint32_t)(a < 0 ? 0 : a > 1 ? 255 : a * 255); }
// Animation : tir lumineux, ouverture elastique, bord ondulant, halo, tourbillon, etincelles et lumiere reelle.
void drawPortal(const Portal& g, uint32_t rgb, uint32_t pale) {
    ULONGLONG now = GetTickCount64();
    if (now < g.open) {  // boule d'energie en vol avec sa trainee
        float k = (float)(now - g.fired) / (float)(g.open - g.fired);
        float px = 0, py = 0; bool had = false;
        for (int i = 0; i < 8; ++i) {
            float f = k - i * 0.045f; if (f < 0) break;
            Vector3 p = g.muzzle; p.x += (g.pos.x - g.muzzle.x) * f; p.y += (g.pos.y - g.muzzle.y) * f; p.z += (g.pos.z - g.muzzle.z) * f;
            float x, y;
            if (!worldToScreen(&p, &x, &y)) { had = false; continue; }
            if (had) drawLine(px, py, x, y, 0.014f * (1 - i / 8.0f), alpha(rgb, 0.9f - i * 0.1f));
            px = x; py = y; had = true;
        }
        return;
    }
    Vector3 centre = g.pos; centre.x += g.n.x * 0.15f; centre.y += g.n.y * 0.15f; centre.z += g.n.z * 0.15f;
    int r = (rgb >> 16) & 255, gg = (rgb >> 8) & 255, bl = rgb & 255;
    float t = (now - g.open) / 1000.0f;
    Vector3 lamp = centre; lamp.x += g.n.x * 0.5f; lamp.y += g.n.y * 0.5f; lamp.z += g.n.z * 0.5f;
    GRAPHICS::DRAW_LIGHT_WITH_RANGE(lamp, r, gg, bl, 6.0f, 2.5f + 0.6f * sinf(t * 7));
    if (!seen(centre)) return;
    Vector3 u = g.n, w = g.n;
    if (fabsf(g.n.z) > 0.9f) { u.x = 1; u.y = 0; u.z = 0; w.x = 0; w.y = 1; w.z = 0; }
    else {
        float l = sqrtf(g.n.x * g.n.x + g.n.y * g.n.y);
        u.x = -g.n.y / l; u.y = g.n.x / l; u.z = 0; w.x = 0; w.y = 0; w.z = 1;
    }
    float k = t < 0.45f ? t / 0.45f : 1, k1 = k - 1, open = 1 + 2.7f * k1 * k1 * k1 + 1.7f * k1 * k1;
    Vector3 cam = CAM::GET_FINAL_RENDERED_CAM_COORD(); cam.x -= centre.x; cam.y -= centre.y; cam.z -= centre.z;
    float thick = 9 / (sqrtf(dot3(cam, cam)) + 1); if (thick > 1.8f) thick = 1.8f; if (thick < 0.3f) thick = 0.3f;
    auto point = [&](float a, float radius, float lift, float* x, float* y) {
        float cu = cosf(a) * 0.8f * radius * open, cw = sinf(a) * 1.2f * radius * open, up = 0.05f + lift;
        Vector3 p = g.pos;
        p.x += g.n.x * up + u.x * cu + w.x * cw; p.y += g.n.y * up + u.y * cu + w.y * cw; p.z += g.n.z * up + u.z * cu + w.z * cw;
        return worldToScreen(&p, x, y) != FALSE;
    };
    const int N = 48;
    float rim[N * 2]; bool ok[N], all = true;
    const float scales[] = {1.0f, 0.72f, 0.42f}; const float dark[] = {0.55f, 0.40f, 0.35f};
    for (int layer = 0; layer < 3; ++layer) {  // fond en profondeur
        float xy[N * 2]; bool full = true;
        for (int i = 0; i < N; ++i) full = point(i * 6.28318f / N, scales[layer] * 0.97f, 0, &xy[2 * i], &xy[2 * i + 1]) && full;
        if (full) drawPoly(xy, N, alpha(layer == 0 ? rgb : layer == 1 ? 0x0A0A14 : pale, dark[layer]));
    }
    for (int i = 0; i < N; ++i) {
        float a = i * 6.28318f / N, wob = 1 + 0.035f * sinf(5 * a + t * 7) + 0.025f * sinf(9 * a - t * 11);
        ok[i] = point(a, wob, 0, &rim[2 * i], &rim[2 * i + 1]); all = all && ok[i];
    }
    auto ring = [&](float width, uint32_t colour) {
        for (int i = 0; i < N; ++i) { int j = (i + 1) % N;
            if (ok[i] && ok[j]) drawLine(rim[2 * i], rim[2 * i + 1], rim[2 * j], rim[2 * j + 1], width * thick, colour); }
    };
    ring(0.030f, alpha(rgb, 0.12f)); ring(0.017f, alpha(rgb, 0.30f)); ring(0.008f, alpha(rgb, 1)); ring(0.0028f, alpha(pale, 1));
    for (int arm = 0; arm < 6; ++arm) {  // tourbillon
        float px = 0, py = 0; bool had = false;
        for (int i = 0; i <= 10; ++i) {
            float f = i / 10.0f, x, y;
            if (!point(arm * 1.0472f + f * 3.0f - t * 3.2f, 0.10f + 0.85f * f, 0.01f, &x, &y)) { had = false; continue; }
            if (had) drawLine(px, py, x, y, 0.0045f * f * thick, alpha(pale, 0.55f * (1 - f * 0.5f)));
            px = x; py = y; had = true;
        }
    }
    for (int i = 0; i < 28; ++i) {  // etincelles qui s'echappent du bord
        float life = fmodf(t * (0.7f + (i % 5) * 0.15f) + i * 0.137f, 1.0f), a = i * 2.39996f + t * 1.6f, x, y, x2, y2;
        if (point(a, 1.0f + life * 0.35f, life * 0.5f, &x, &y) && point(a - 0.09f, 1.0f + life * 0.30f, life * 0.45f, &x2, &y2))
            drawLine(x2, y2, x, y, 0.004f * thick * (1 - life), alpha(pale, 1 - life));
    }
    if (t < 0.5f) {  // onde de choc a l'ouverture
        float x, y, px = 0, py = 0; bool had = false;
        for (int i = 0; i <= 32; ++i) {
            if (!point(i * 6.28318f / 32, 1.0f + t * 2.5f, 0, &x, &y)) { had = false; continue; }
            if (had) drawLine(px, py, x, y, 0.006f * thick, alpha(pale, 1 - t * 2));
            px = x; py = y; had = true;
        }
    }
}
bool inPortal(const Portal& g, const Vector3& at, bool vehicle) {
    Vector3 d = at; d.x -= g.pos.x; d.y -= g.pos.y; d.z -= g.pos.z;
    float depth = dot3(d, g.n);
    Vector3 side = d; side.x -= g.n.x * depth; side.y -= g.n.y * depth; side.z -= g.n.z * depth;
    float radius = vehicle ? 2.5f : 1.3f;
    return depth > -0.5f && depth < (vehicle ? 3.0f : 1.3f) && dot3(side, side) < radius * radius;
}
void portalTick() {
    if (!fxPortal) return;
    ULONGLONG now = GetTickCount64();
    if (portals[0].on) drawPortal(portals[0], 0x1E90FF, 0xB8E6FF);
    if (portals[1].on) drawPortal(portals[1], 0xFF8C00, 0xFFE0A8);
    drawRect(0.4985f, 0.513f, 0.003f, 0.005f, alpha(portalNext ? 0xFF8C00 : 0x1E90FF, 1));  // couleur du prochain tir
    if (now - flashAt < 350) drawRect(0, 0, 1, 1, alpha(flashColour, 0.6f * (1 - (now - flashAt) / 350.0f)));
    if (!portals[0].on || !portals[1].on || now < portals[0].open || now < portals[1].open) return;
    Vehicle mine = current();
    Entity self_ = mine.valid() ? (Entity)mine : (Entity)PLAYER::PLAYER_PED_ID();
    Vector3 at = ENTITY::GET_ENTITY_COORDS(self_, TRUE);
    bool a = inPortal(portals[0], at, mine.valid()), b = inPortal(portals[1], at, mine.valid());
    if (!a && !b) { portalBlocked = false; return; }
    if (portalBlocked) return;  // il faut d'abord sortir du portail d'arrivee
    const Portal& out = portals[a ? 1 : 0];
    float speed = ENTITY::GET_ENTITY_SPEED(self_);
    if (speed < 4) speed = 4;
    float away = mine.valid() ? 3.5f : 1.0f;
    Vector3 q = out.pos; q.x += out.n.x * away; q.y += out.n.y * away; q.z += out.n.z * away;
    if (out.n.z > 0.7f) q.z += 0.5f; else if (out.n.z < -0.7f) q.z -= 1.0f; else q.z += 0.3f;
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(self_, q, FALSE, FALSE, FALSE, 0);
    if (fabsf(out.n.z) < 0.7f) {
        ENTITY::SET_ENTITY_HEADING(self_, atan2f(-out.n.x, out.n.y));
        CAM::VI_RESET_GAMEPLAY_CAM_RELATIVE_HEADING();
    }
    Vector3 v = out.n; v.x *= speed; v.y *= speed; v.z *= speed;
    ENTITY::SET_ENTITY_VELOCITY(self_, v);
    portalBlocked = true;
    flashAt = now; flashColour = a ? 0xFF8C00 : 0x1E90FF;
}
// ---- Mods d'armes : un actif a la fois, declenche a chaque tir ----
int fxMod = 0; bool marked = false; Vector3 mark; ULONGLONG lastMod = 0;
const char* MODS[] = {"Recul fusee", "Echange de place", "Amener la cible a moi", "Retourner la voiture",
    "Demi-tour force", "Turbo sur la cible", "Creve-pneus", "Coupe-moteur (IEM)", "Brise-vitres", "Arrache-portieres",
    "Vol de voiture", "Balles soignantes", "Foudre", "Feu d'artifice", "Pluie de voitures", "Photocopieur de voiture",
    "Mur de feu", "Portail (marquer puis envoyer)"};
const int MODCOUNT = sizeof MODS / sizeof *MODS;
void applyMod(const VhRayHit& hit, Vector3 from, float dx, float dy, float dz) {
    ULONGLONG now = GetTickCount64();
    if (now - lastMod < 300) return;
    lastMod = now;
    Ped me = PLAYER::PLAYER_PED_ID();
    Vehicle mine = current();
    Entity t = hit.entity;
    bool target = t.valid() && ENTITY::DOES_ENTITY_EXIST(t) && memcmp(&t, &me, sizeof t) && !(mine.valid() && !memcmp(&t, &mine, sizeof t));
    bool car = target && ENTITY::IS_ENTITY_A_VEHICLE(t);
    Entity self_ = mine.valid() ? (Entity)mine : (Entity)me;
    Vector3 v = from, p = hit.pos;
    const int kind = fxMod + 1;  // numeros des effets ci-dessous
    switch (kind) {
    case 2: v.x = -dx * 30; v.y = -dy * 30; v.z = -dz * 30 + 8; ENTITY::SET_ENTITY_VELOCITY(self_, v); break;
    case 3: if (target) { Vector3 a = ENTITY::GET_ENTITY_COORDS(self_, TRUE), b = ENTITY::GET_ENTITY_COORDS(t, TRUE);
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(t, a, FALSE, FALSE, FALSE, 0); ENTITY::SET_ENTITY_COORDS_NO_OFFSET(self_, b, FALSE, FALSE, FALSE, 0); } break;
    case 4: if (target) { Vector3 a = ENTITY::GET_ENTITY_COORDS(me, TRUE); a.x += 5 * dx; a.y += 5 * dy; a.z += 0.5f;
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(t, a, FALSE, FALSE, FALSE, 0); } break;
    case 5: if (car) { Vector3 r = ENTITY::GET_ENTITY_ROTATION(t, 2), a = ENTITY::GET_ENTITY_COORDS(t, TRUE); a.z += 1.2f; r.y += 3.14159f;
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(t, a, FALSE, FALSE, FALSE, 0); ENTITY::SET_ENTITY_ROTATION(t, r, 2, TRUE); } break;
    case 6: if (target) ENTITY::SET_ENTITY_HEADING(t, ENTITY::GET_ENTITY_HEADING(t) + 3.14159f); break;
    case 7: if (car) VEHICLE::SET_VEHICLE_FORWARD_SPEED(t, 60.0f, FALSE); break;
    case 8: if (car) for (int i = 0; i < 8; ++i) VEHICLE::SET_VEHICLE_TYRE_BURST(t, i, TRUE, 1000.0f); break;
    case 9: if (car) { VEHICLE::SET_VEHICLE_ENGINE_ON(t, FALSE, TRUE, TRUE); VEHICLE::SET_VEHICLE_UNDRIVEABLE(t, TRUE); } break;
    case 10: if (car) for (int i = 0; i < 8; ++i) VEHICLE::REMOVE_VEHICLE_WINDOW(t, i); break;
    case 11: if (car) for (int i = 0; i < 6; ++i) VEHICLE::SET_VEHICLE_DOOR_BROKEN(t, i, FALSE); break;
    case 12: if (car) PED::SET_PED_INTO_VEHICLE(me, t, -1); break;
    case 13: if (target) { ENTITY::SET_ENTITY_HEALTH(t, ENTITY::GET_ENTITY_MAX_HEALTH(t, FALSE), me, FALSE, FALSE); if (car) VEHICLE::SET_VEHICLE_FIXED(t); } break;
    case 14: MISC::FORCE_LIGHTNING_FLASH(); FIRE::ADD_EXPLOSION(p, 2, 1.0f, TRUE, FALSE, 1.0f); if (target) ignite(t); break;
    case 15: for (int i = 0; i < 8; ++i) { Vector3 q = p; q.z += 6 + 3 * i; q.x += (float)(rand() % 5 - 2); bombs.push_back({q, now + i * 180}); } break;
    case 16: case 17: {
        std::vector<uint64_t> cars; for (const Model& m : MODELS) if (m.cat == carKind) cars.push_back(m.key);
        uint64_t model = kind == 17 ? (car ? modelOf(t) : 0) : (cars.empty() ? 0 : cars[rand() % cars.size()]);
        if (!model) break;
        for (int i = 0; i < (kind == 16 ? 5 : 1); ++i) {
            Vector3 q = p; q.z += kind == 16 ? 15.0f + 4 * i : 3.0f; q.x += kind == 16 ? (float)(rand() % 9 - 4) : 3.0f;
            Entity made; if (spawnVehicle(model, q, (float)(rand() % 628) / 100, &made)) shot.push_back(made);
        }
        while (shot.size() > 12) { Entity old = shot.front(); shot.pop_front(); dropBag(old); }
        break; }
    case 18: for (int i = -4; i <= 4; ++i) { Vector3 q = p; q.x += -dy * 1.8f * i; q.y += dx * 1.8f * i; FIRE::ADD_EXPLOSION(q, 3, 1.0f, TRUE, FALSE, 0.1f); } break;
    case 19: if (!marked) { mark = p; mark.z += 1.5f; marked = true; say("Destination marquee : visez quelqu'un ou une voiture"); }
             else if (target) { ENTITY::SET_ENTITY_COORDS_NO_OFFSET(t, mark, FALSE, FALSE, FALSE, 0); marked = false; say("Envoye !"); } break;
    }
}
// Creer une voiture prend plusieurs images : un script a part en prepare trois d'avance, le tir n'a plus
// qu'a en deplacer une, comme pour les sacs.
void feedCars() {
    for (;;) {
        bool wanted = fxCars || gunMode == 12;
        if (!spare.empty() && (!wanted || spareKind != carKind)) { while (!spare.empty()) { dropBag(spare.front()); spare.pop_front(); } }
        if (wanted && spareKind != carKind) {
            spareModels.clear(); spareKind = carKind;
            std::vector<uint64_t> all; for (const Model& m : MODELS) if (m.cat == carKind) all.push_back(m.key);
            for (int i = 0; i < 4 && !all.empty(); ++i) {  // 4 modeles seulement : moins de chargements
                size_t k = rand() % all.size(); spareModels.push_back(all[k]); all.erase(all.begin() + k);
            }
        }
        if (!wanted) spareKind = -1;
        while (!spare.empty() && !ENTITY::DOES_ENTITY_EXIST(spare.front())) spare.pop_front();
        if (wanted && spare.size() < 3 && !spareModels.empty()) {
            Vector3 p = ENTITY::GET_ENTITY_COORDS(PLAYER::PLAYER_PED_ID(), TRUE); p.z += 60.0f + 6.0f * spare.size();
            Entity car;
            if (spawnVehicle(spareModels[rand() % spareModels.size()], p, 0.0f, &car)) {
                ENTITY::SET_ENTITY_AS_MISSION_ENTITY(car, TRUE, TRUE);
                ENTITY::SET_ENTITY_VISIBLE(car, FALSE);
                ENTITY::SET_ENTITY_COLLISION(car, FALSE, FALSE, TRUE);
                ENTITY::FREEZE_ENTITY_POSITION(car, TRUE);
                spare.push_back(car);
            } else scriptWait(1000);
        }
        scriptWait(0);
    }
}
bool launchCar(const Vector3& at, float heading, const Vector3& speed) {
    while (!spare.empty() && !ENTITY::DOES_ENTITY_EXIST(spare.front())) spare.pop_front();
    if (spare.empty()) return false;  // pas encore prete : ce tir est saute, rien ne se fige
    Entity car = spare.front(); spare.pop_front();
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(car, at, FALSE, FALSE, FALSE, 0);
    ENTITY::SET_ENTITY_HEADING(car, heading);
    ENTITY::SET_ENTITY_VISIBLE(car, TRUE);
    ENTITY::SET_ENTITY_COLLISION(car, TRUE, TRUE, TRUE);
    ENTITY::FREEZE_ENTITY_POSITION(car, FALSE);
    ENTITY::SET_ENTITY_VELOCITY(car, speed);
    shot.push_back(car);
    while (shot.size() > 8) { dropBag(shot.front()); shot.pop_front(); }  // pas plus de 8 voitures tirees
    return true;
}
// Ce que fait chaque tir, menu ouvert ou non.
void weaponTick() {
    Ped me = PLAYER::PLAYER_PED_ID();
    ULONGLONG now = GetTickCount64();
    if (fxAmmo && now - lastAmmo > 400) {
        lastAmmo = now;
        for (const VhAmmo& a : held()) if (a.magazineSize > 0 && (a.rounds < a.magazineSize || a.total < 200))
            pedAmmoSet(me, a.weapon, a.magazineSize, a.total < 999 ? 999 : a.total);
    }
    while (!bombs.empty() && now >= bombs.front().at) {  // frappe aerienne en cours
        FIRE::ADD_EXPLOSION(bombs.front().pos, boomType, 1.0f, TRUE, FALSE, 0.8f); bombs.pop_front();
    }
    collectBags();
    portalTick();
    bool shooting = PED::IS_PED_SHOOTING(me);
    bool aiming = fxGrab && PLAYER::IS_PLAYER_FREE_AIMING(PLAYER::GET_PLAYER_INDEX());
    if (holding && (!aiming || !ENTITY::DOES_ENTITY_EXIST(grabbed))) holding = false;
    if (!fxLaser && !aiming && (!shooting || !(fxBoom || fxFire || fxCars || fxOne || fxNuke || fxStrike || fxSpread || fxMoney || fxPortal || fxMod || gunMode))) return;
    Vector3 from = CAM::GET_FINAL_RENDERED_CAM_COORD(), rot = CAM::GET_GAMEPLAY_CAM_ROT(2);
    float dx = -sinf(rot.z) * cosf(rot.x), dy = cosf(rot.z) * cosf(rot.x), dz = sinf(rot.x);
    Vector3 to = from; to.x += 300 * dx; to.y += 300 * dy; to.z += 300 * dz;
    VhRayHit hit;
    bool touched = raycast(&from, &to, VH_RAY_ALL, me, VH_RAY_THROUGH_GLASS, &hit) > 0;
    float sx, sy;
    if (fxLaser && touched && worldToScreen(&hit.pos, &sx, &sy)) drawRect(sx - 0.002f, sy - 0.0035f, 0.004f, 0.007f, 0xFF1020FF);
    if (aiming) {  // pistolet a gravite : viser attrape, tirer lance
        if (!holding && touched && hit.entity.valid() && ENTITY::DOES_ENTITY_EXIST(hit.entity) && memcmp(&hit.entity, &me, sizeof me) &&
            (ENTITY::IS_ENTITY_A_VEHICLE(hit.entity) || ENTITY::IS_ENTITY_A_PED(hit.entity))) { grabbed = hit.entity; holding = true; }
        if (holding) {
            if (shooting) { Vector3 v = from; v.x = dx * 90; v.y = dy * 90; v.z = dz * 90; ENTITY::SET_ENTITY_VELOCITY(grabbed, v); holding = false; return; }
            Vector3 p = from; p.x += 10 * dx; p.y += 10 * dy; p.z += 10 * dz;
            ENTITY::SET_ENTITY_COORDS_NO_OFFSET(grabbed, p, FALSE, FALSE, FALSE, 0);
            return;
        }
    }
    if (!shooting) return;
    if (fxMoney && now - lastBag > 500) { lastBag = now; throwBag(from, dx, dy, dz); }
    if (fxCars && now - lastCar > 400) {
        Vector3 at = ENTITY::GET_ENTITY_COORDS(me, TRUE);
        at.x += 6 * dx; at.y += 6 * dy; at.z += 1.0f + 6 * dz;
        Vector3 v = at; v.x = dx * carSpeed; v.y = dy * carSpeed; v.z = dz * carSpeed + 4;
        if (launchCar(at, atan2f(-dx, dy), v)) lastCar = now;
    }
    if (!touched) return;
    if (fxPortal) { shootPortal(hit); return; }
    if (fxBoom) FIRE::ADD_EXPLOSION(hit.pos, boomType, 1.0f, TRUE, FALSE, 0.5f);
    if (fxNuke) for (int i = 0; i < 13; ++i) {  // une grosse explosion et deux anneaux
        float a = i * 6.28318f / 6, d = i == 0 ? 0 : i <= 6 ? 4.0f : 8.0f;
        Vector3 p = hit.pos; p.x += cosf(a) * d; p.y += sinf(a) * d;
        FIRE::ADD_EXPLOSION(p, boomType, 1.0f, TRUE, FALSE, 1.0f);
    }
    if (fxFire) FIRE::ADD_EXPLOSION(hit.pos, 3, 1.0f, TRUE, FALSE, 0.1f);
    if (fxStrike && bombs.size() < 24) for (int i = 0; i < 12; ++i) {
        Vector3 p = hit.pos; p.x += (float)(rand() % 17 - 8); p.y += (float)(rand() % 17 - 8);
        bombs.push_back({p, now + 600 + i * 150});
    }
    if (fxSpread) for (int i = 0; i < 5; ++i) {
        Vector3 p = hit.pos; p.x += (float)(rand() % 7 - 3); p.y += (float)(rand() % 7 - 3);
        FIRE::ADD_EXPLOSION(p, boomType, 0.5f, TRUE, FALSE, 0.3f);
    }
    if (gunMode == 12 && now - lastCar > 600) {  // fait apparaitre un vehicule a l'impact
        Vector3 p = hit.pos; p.z += 1.0f; Vector3 still = p; still.x = still.y = still.z = 0;
        if (launchCar(p, atan2f(-dx, dy), still)) lastCar = now;
        return;
    }
    if (fxMod) applyMod(hit, from, dx, dy, dz);
    Entity t = hit.entity;
    Vehicle mine = current();
    if (!t.valid() || !ENTITY::DOES_ENTITY_EXIST(t) || !memcmp(&t, &me, sizeof t) || (mine.valid() && !memcmp(&t, &mine, sizeof t))) {
        if (gunMode == 4) { Vector3 p = hit.pos; p.z += 1.0f; ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me, p, FALSE, FALSE, FALSE, 0); }
        return;
    }
    if (fxOne && ENTITY::IS_ENTITY_A_PED(t)) ENTITY::SET_ENTITY_HEALTH(t, 0, me, FALSE, FALSE);
    if (gunMode == 1) { ENTITY::SET_ENTITY_AS_MISSION_ENTITY(t, TRUE, TRUE); ENTITY::DELETE_ENTITY((Any)&t); }
    else if (gunMode == 2) {
        float k = ENTITY::IS_ENTITY_A_VEHICLE(t) ? 240.0f : 60.0f;
        Vector3 f = from; f.x = dx * k; f.y = dy * k; f.z = k / 4 + dz * k;
        ENTITY::APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS(t, 1, f, FALSE, FALSE, TRUE, FALSE);
    } else if (gunMode == 3) ENTITY::FREEZE_ENTITY_POSITION(t, TRUE);
    else if (gunMode == 5) { Vector3 up = from; up.x = 0; up.y = 0; up.z = 30; ENTITY::SET_ENTITY_VELOCITY(t, up); }
    else if (gunMode == 6) ignite(t);
    else if (gunMode == 7 && ENTITY::IS_ENTITY_A_VEHICLE(t)) VEHICLE::SET_VEHICLE_FIXED(t);
    else if (gunMode == 8) { Vector3 v = from; v.x = -dx * 30; v.y = -dy * 30; v.z = 6; ENTITY::SET_ENTITY_VELOCITY(t, v); }
    else if (gunMode == 9) { Vector3 v = from; v.x = 0; v.y = 0; v.z = 3; ENTITY::SET_ENTITY_HAS_GRAVITY(t, FALSE); ENTITY::SET_ENTITY_VELOCITY(t, v); }
    else if (gunMode == 10 && ENTITY::IS_ENTITY_A_VEHICLE(t)) { uint32_t p, c; float d; vehiclePaintNearest(t, 1, ((uint32_t)rand() * 977u) & 0xFFFFFF, &p, &c, &d); }
    else if (gunMode == 11) ENTITY::SET_ENTITY_ALPHA(t, 0, FALSE);
    else if (gunMode == 4) { Vector3 p = hit.pos; p.z += 2.0f; ENTITY::SET_ENTITY_COORDS_NO_OFFSET(me, p, FALSE, FALSE, FALSE, 0); }
}
// Petit cadre a cote du menu avec l'image de l'arme.
void weaponPicture(uint32_t key, float x, float y, float w, float aspect) {
    int tex = key == PORTALPIC ? (portalTex >= 0 ? portalTex : thumbOf(PISTOL)) : thumbOf(key);
    float h = w * aspect;
    drawRect(x - 0.002f, y - 0.004f, w + 0.004f, h + 0.008f, 0xC8102EFF);
    drawRect(x, y, w, h, 0x0D0B10F0);
    if (tex >= 0) {  // garde les proportions de l'image dans le cadre
        int iw = 0, ih = 0; float dw = w, dh = h;
        if (getImageInfo(tex, &iw, &ih, nullptr, nullptr) && iw > 0 && ih > 0) {
            dh = dw * aspect * ih / iw;
            if (dh > h) { dw *= h / dh; dh = h; }
        }
        drawImage(tex, x + (w - dw) / 2, y + (h - dh) / 2, dw, dh, 1.0f);
    }
    else drawText(lang::tr(tex == -2 ? "Chargement..." : "Pas d'image").c_str(), x + w / 2, y + h / 2 - 0.01f, 0.018f, 0xFFFFFFFF, 1);
    drawText(lang::tr(key == PORTALPIC ? "Portal gun" : weaponName(key)).c_str(), x + w / 2, y + h + 0.008f, 0.018f, 0xFFFFFFFF, 1);
}

// Garder mes armes d'une partie a l'autre.
void saveLoadout(const std::wstring& path) {
    std::vector<VhAmmo> h = held();
    if (h.empty()) return say("Sortez vos armes d'abord");
    FILE* f = _wfopen(path.c_str(), L"w");
    if (!f) return say("Ecriture impossible");
    for (const VhAmmo& a : h) fprintf(f, "%x\n", a.weapon);
    fclose(f);
    say("Armes enregistrees : " + std::to_string(h.size()));
}
void loadLoadout(const std::wstring& path) {
    FILE* f = _wfopen(path.c_str(), L"r");
    if (!f) return say("Aucun arsenal enregistre");
    unsigned key; std::vector<uint32_t> keys; while (fscanf(f, "%x", &key) == 1) keys.push_back(key);
    fclose(f);
    for (uint32_t k : keys) giveWeapon(PLAYER::PLAYER_PED_ID(), k);
    say("Armes rendues");
}
