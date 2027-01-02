// ---- Bac a sable : effets sur tout ce qui entoure le joueur ----
bool sTornado = false, sHole = false, sMeteor = false, sRain = false, sQuake = false, sZombie = false, sTele = false, sPunch = false, sChaos = false;
Vector3 sTornadoAt, sHoleAt; bool sTornadoSet = false, sHoleSet = false;
struct Meteor { Vector3 pos, step; float ground; ULONGLONG puff; };
std::vector<Meteor> meteors; std::deque<Entity> rained; std::vector<uint64_t> rainModels; std::vector<Ped> zombies;
Entity held3d; bool holding3d = false;
Vector3 vec(float x, float y, float z) { Vector3 v = myPos(); v.x = x; v.y = y; v.z = z; return v; }
float rnd(float lo, float hi) { return lo + (hi - lo) * (rand() % 10000) / 10000.0f; }
std::vector<Entity> around(float radius) {
    std::vector<Entity> all = nearby(VH_WORLD_VEHICLES, radius);
    for (int kind : {VH_WORLD_PEDS, VH_WORLD_OBJECTS}) { std::vector<Entity> l = nearby(kind, radius); all.insert(all.end(), l.begin(), l.end()); }
    return all;
}
// Tire une chose vers un point ; spin la fait tourner autour, lift la souleve.
void pull(Entity e, const Vector3& c, float force, float spin, float lift) {
    Vector3 p = ENTITY::GET_ENTITY_COORDS(e, TRUE);
    float x = c.x - p.x, y = c.y - p.y, z = c.z - p.z, d = sqrtf(x * x + y * y + z * z) + 0.1f, h = sqrtf(x * x + y * y) + 0.1f;
    ENTITY::SET_ENTITY_VELOCITY(e, vec(x / d * force - y / h * spin, y / d * force + x / h * spin, z / d * force + lift));
}
void sandboxStop() {
    sTornado = sHole = sMeteor = sRain = sQuake = sZombie = sTele = sPunch = sChaos = false;
    for (Entity e : rained) erase(e);
    rained.clear(); meteors.clear(); holding3d = false;
}
void sandboxTick() {
    static ULONGLONG meteorAt = 0, rainAt = 0, quakeAt = 0, zombieAt = 0, chaosAt = 0; static bool keyGrab = false, keyThrow = false;
    const ULONGLONG now = GetTickCount64();
    float dx, dy, dz; Vector3 rot; camWay(dx, dy, dz, rot);
    if (sChaos && now - chaosAt > 12000) {  // un effet au hasard toutes les 12 secondes
        chaosAt = now; bool* fx[] = {&sTornado, &sHole, &sMeteor, &sRain, &sQuake};
        for (bool* f : fx) *f = false;
        *fx[rand() % 5] = true;
    }
    if (sTornado) {
        if (!sTornadoSet) { sTornadoAt = ahead(25.0f); sTornadoSet = true; }
        sTornadoAt.x += dx * MISC::GET_FRAME_TIME() * 2; sTornadoAt.y += dy * MISC::GET_FRAME_TIME() * 2;  // elle derive
        for (Entity e : around(70.0f)) if (dist(ENTITY::GET_ENTITY_COORDS(e, TRUE), sTornadoAt) < 35.0f) pull(e, sTornadoAt, 7.0f, 18.0f, 6.0f);
        static ULONGLONG puff = 0;
        if (now - puff > 160) {  // la colonne, visible par sa vapeur qui tourne
            puff = now; const float a = now / 130.0f;
            for (int i = 0; i < 4; ++i) { Vector3 p = sTornadoAt; p.x += cosf(a + i * 1.6f) * (1 + i); p.y += sinf(a + i * 1.6f) * (1 + i); p.z += i * 4;
                FIRE::ADD_EXPLOSION(p, 11, 0.0f, FALSE, FALSE, 0.0f); }
        }
    } else sTornadoSet = false;
    if (sHole) {
        if (!sHoleSet) { sHoleAt = ahead(20.0f); sHoleAt.z += 7.0f; sHoleSet = true; }
        for (Entity e : around(60.0f)) pull(e, sHoleAt, 22.0f, 5.0f, 0.5f);
    } else sHoleSet = false;
    if (sMeteor && now - meteorAt > 350) {
        meteorAt = now; Vector3 at = myPos(); const float a = rnd(0, 6.28f), r = rnd(9.0f, 45.0f);
        Vector3 p = vec(at.x + cosf(a) * r - 12, at.y + sinf(a) * r, at.z + 40);
        meteors.push_back({p, vec(12, 0, -40), at.z - 0.8f, 0});
    }
    for (size_t i = 0; i < meteors.size(); ++i) {
        Meteor& m = meteors[i]; const float t = MISC::GET_FRAME_TIME();
        m.pos.x += m.step.x * t; m.pos.y += m.step.y * t; m.pos.z += m.step.z * t;
        if (m.pos.z <= m.ground) { m.pos.z = m.ground; FIRE::ADD_EXPLOSION(m.pos, 2, 1.0f, TRUE, FALSE, 0.6f); meteors.erase(meteors.begin() + i--); }
        else if (now - m.puff > 110) { m.puff = now; FIRE::ADD_EXPLOSION(m.pos, 3, 0.2f, FALSE, FALSE, 0.0f); }
    }
    if (sRain && now - rainAt > 600) {
        rainAt = now;
        if (rainModels.empty()) for (int i = 0; i < 4; ++i) rainModels.push_back(MODELS[rand() % (sizeof MODELS / sizeof *MODELS)].key);
        Vector3 at = myPos(); Entity car;
        if (spawnVehicle(rainModels[rand() % rainModels.size()], vec(at.x + rnd(-25, 25), at.y + rnd(-25, 25), at.z + 35), rnd(0, 6.28f), &car)) {
            ENTITY::SET_ENTITY_VELOCITY(car, vec(0, 0, -15)); rained.push_back(car); }
        while (rained.size() > 14) { erase(rained.front()); rained.pop_front(); }
    }
    if (sQuake && now - quakeAt > 280) {
        quakeAt = now;
        for (Entity e : around(45.0f)) ENTITY::SET_ENTITY_VELOCITY(e, vec(rnd(-3, 3), rnd(-3, 3), rnd(0.5f, 3.5f)));
    }
    if (sZombie && now - zombieAt > 1500) {
        zombieAt = now; Ped me = PLAYER::PLAYER_PED_ID();
        for (size_t i = 0; i < zombies.size(); ++i) if (!ENTITY::DOES_ENTITY_EXIST(zombies[i]) || ENTITY::IS_ENTITY_DEAD(zombies[i])) zombies.erase(zombies.begin() + i--);
        for (const Entity& p : nearby(VH_WORLD_PEDS, 45.0f)) {
            bool seen = false; for (const Ped& z : zombies) seen |= z == p;
            if (seen || ENTITY::IS_ENTITY_DEAD(p)) continue;
            PED::SET_PED_KEEP_TASK(p, TRUE); TASK::TASK_COMBAT_PED(p, me, 0, 16, 0, 0); zombies.push_back(p);
        }
    }
    if (!sZombie) zombies.clear();
    const bool grab = sTele && gameInFront() && (keyHeld('T') || padGrab), fling = sTele && gameInFront() && (keyHeld('Y') || padFling);
    if (sTele && grab && !keyGrab) {
        if (holding3d) holding3d = false;
        else {  // la chose la plus proche de la ligne de vue
            float best = 0.9f; Vector3 me = myPos();
            for (Entity e : around(35.0f)) {
                Vector3 p = ENTITY::GET_ENTITY_COORDS(e, TRUE); float x = p.x - me.x, y = p.y - me.y, z = p.z - me.z, d = sqrtf(x * x + y * y + z * z) + 0.1f;
                const float c = (x * dx + y * dy + z * dz) / d; if (c > best) { best = c; held3d = e; holding3d = true; }
            }
            if (!holding3d) say("Rien a saisir devant vous");
        }
    }
    if (holding3d && (!sTele || !ENTITY::DOES_ENTITY_EXIST(held3d))) holding3d = false;
    if (holding3d) {
        Vector3 me = myPos(), goal = vec(me.x + dx * 8, me.y + dy * 8, me.z + dz * 8 + 1.5f), p = ENTITY::GET_ENTITY_COORDS(held3d, TRUE);
        ENTITY::SET_ENTITY_VELOCITY(held3d, vec((goal.x - p.x) * 8, (goal.y - p.y) * 8, (goal.z - p.z) * 8));
        if (fling && !keyThrow) { ENTITY::SET_ENTITY_VELOCITY(held3d, vec(dx * 65, dy * 65, dz * 65 + 8)); holding3d = false; }
    }
    keyGrab = grab; keyThrow = fling;
    if (sPunch) {
        Ped me = PLAYER::PLAYER_PED_ID();
        for (int kind : {VH_WORLD_PEDS, VH_WORLD_VEHICLES}) for (Entity e : nearby(kind, 5.0f))
            if (ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(e, me, TRUE, TRUE)) {
                ENTITY::SET_ENTITY_VELOCITY(e, vec(dx * 45, dy * 45, 18)); ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(e); }
    }
}
void sandboxRows(Menu m) {
    m.flip("Tornade", &sTornado);
    m.flip("Trou noir", &sHole);
    m.flip("Pluie de meteores", &sMeteor);
    m.flip("Pluie de voitures", &sRain, [](bool on) { if (on) rainModels.clear(); else { for (Entity e : rained) erase(e); rained.clear(); } });
    m.flip("Tremblement de terre", &sQuake);
    m.flip("Zombies (les passants vous attaquent)", &sZombie);
    m.flip("Telekinesie (T : saisir, Y : lancer)", &sTele);
    m.flip("Super coup de poing", &sPunch);
    m.flip("Mode chaos", &sChaos, [](bool on) { if (!on) sTornado = sHole = sMeteor = sRain = sQuake = false; });
    m.act("Tout arreter", [] { sandboxStop(); say("Bac a sable arrete"); });
}
