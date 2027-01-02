// ---- le reste des commandes solo, d'apres la liste publique de Stand (stand.sh/help/command-list) ----
bool qBelt = false, qRespawn = false, qGhostMe = false, qTrail = false, qFarGuards = false;
bool qHand = false, qWater = false, qGlide = false, qDrift = false, qGhost = false, qHideCar = false, qIdle = false, qRam = false;
bool qLeft = false, qRight = false, qAuto = false, qBrake = false, qMute = false, qPilotStop = true;
int qLimit = 0, qPower = 0, qCarGravity = 100, qPilotSpeed = 25, qPilotStyle = 0;
bool qAim = false, qAimWall = true, qAimCars = false; int qAimRange = 80, qAimSmooth = 4, qAimFov = 20, qDamage = 1;
int qWind = -1, qWindDir = 0, qLight = 0, qLightRange = 15, qLightPower = 3, qPaint = 0, qNear = 0, qNearRange = 10; bool qFlee = false;
bool nAlt = false, nHead = false, nCars = false, nObjects = false, nRealTime = false, nWay = false, nHealth = false;
Vector3 carWas, carSpeedNow; Vehicle carWasId; ULONGLONG extraSlow = 0; bool qWasDead = false, qComeBack = false, meGhost = false;
Vehicle hidden, driftCar, limitCar, brakeCar; float driftGrip = 0; bool lightsOn = false;
int pilot = 0; Vector3 pilotTo; Vehicle pilotCar; uint32_t outfitKept = 0;
std::deque<Vector3> trailPoints; std::deque<Entity> painted;

template <class F> F hookProc(const char* n) { return (F)(void*)GetProcAddress(GetModuleHandleW(L"ViceHook.dll"), n); }
void setGravity(int level) {  // SET_GRAVITY_LEVEL est sans effet sur la version 1.0.2.1 : on passe par ViceHook (0.37 ou plus)
    static const float G[] = {9.8f, 6.0f, 3.0f, 1.6f};
    wGravity = level;
    static auto put = hookProc<BOOL (*)(HMODULE, float)>("gravitySet"); static auto off = hookProc<BOOL (*)(HMODULE)>("gravityReset");
    if (!put || !off) { MISC::SET_GRAVITY_LEVEL(level); return; }
    if (level ? !put(self, G[level]) : (off(self), false)) say("Gravite indisponible sur cette version");
}
Vehicle mine() { Vehicle v = current(); if (!v.valid()) say("Montez dans une voiture"); return v; }
uint32_t rgbOf(int i) { static const uint32_t C[] = {0, 0xFF3048, 0xFF9020, 0xFFE040, 0x40FF70, 0x30E0FF, 0x4070FF, 0xB050FF, 0xFF60C0, 0xFFFFFF, 0x101010}; return C[i]; }
const char* COLOURS[] = {"non", "rouge", "orange", "jaune", "vert", "cyan", "bleu", "violet", "rose", "blanc", "noir", "arc-en-ciel"};
uint32_t pickColour(int i, int shift) {
    if (i < 11) return rgbOf(i);
    const float h = fmodf(GetTickCount64() / 4000.0f + shift * 0.13f, 1.0f) * 6; const int s = (int)h; const int f = (int)((h - s) * 255);
    const int R[] = {255, 255 - f, 0, 0, f, 255}, G[] = {f, 255, 255, 255 - f, 0, 0}, B[] = {0, 0, f, 255, 255, 255 - f};
    return R[s % 6] << 16 | G[s % 6] << 8 | B[s % 6];
}

// ---- Statistiques du personnage ----
int stSpeed = 100, stLife = 0, stResist = 0, stPunch = 1, stSwim = 100; bool stStamina = false, stFocus = false;
void statRows(Menu m) {
    m.number("Vitesse a pied", &stSpeed, 5, 100, 150, " %", [] { if (stSpeed == 100) PED::SET_PED_MOVE_RATE_OVERRIDE(PLAYER::PLAYER_PED_ID(), 1.0f); });
    m.number("Vitesse de nage", &stSwim, 25, 100, 400, " %");
    m.number("Vie maximum du personnage (0 = jeu)", &stLife, 100, 0, 5000, "", [] { Ped me = PLAYER::PLAYER_PED_ID();
        const int n = stLife ? stLife : 200; PED::SET_PED_MAX_HEALTH(me, n); ENTITY::SET_ENTITY_MAX_HEALTH(me, n); ENTITY::SET_ENTITY_HEALTH(me, n, Entity{}, FALSE, FALSE); });
    m.number("Resistance aux degats", &stResist, 10, 0, 90, " %");
    m.number("Force des coups", &stPunch, 1, 1, 10, " x");
    m.flip("Endurance toujours pleine", &stStamina);
    m.flip("Concentration toujours pleine", &stFocus);
    m.act("Statistiques d'origine", [] { Ped me = PLAYER::PLAYER_PED_ID(); PED::SET_PED_MOVE_RATE_OVERRIDE(me, 1.0f);
        if (stLife) { PED::VI_RESET_PED_MAX_HEALTH(me); }
        stSpeed = stSwim = 100; stLife = stResist = 0; stPunch = 1; stStamina = stFocus = false; say("Statistiques d'origine"); });
}
void statTick() {
    static int last = 0;
    Ped me = PLAYER::PLAYER_PED_ID(); if (ENTITY::IS_ENTITY_DEAD(me)) { last = 0; return; }
    if (stSpeed != 100) PED::SET_PED_MOVE_RATE_OVERRIDE(me, stSpeed / 100.0f);
    if (stStamina) PED::_RESTORE_PED_STAMINA(me, 100.0f);
    if (stFocus && PLAYER::VI_GET_PLAYER_SPECIAL_ABILITY_AMOUNT(me, 0) < 100.0f) PLAYER::VI_CHARGE_SPECIAL_ABILITY(me, 0, 100.0f, TRUE, FALSE);
    if (stSwim > 100 && PED::IS_PED_SWIMMING(me) && (keyHeld('Z') || keyHeld('W'))) {
        Vector3 v = ENTITY::GET_ENTITY_FORWARD_VECTOR(me); const float k = 2.0f * stSwim / 100; v.x *= k; v.y *= k; v.z = 0; ENTITY::SET_ENTITY_VELOCITY(me, v); }
    int hp = ENTITY::GET_ENTITY_HEALTH(me);
    if (stResist && last > hp) { hp += (last - hp) * stResist / 100; ENTITY::SET_ENTITY_HEALTH(me, hp, Entity{}, FALSE, FALSE); }
    last = hp;
    if (stPunch > 1) for (const Entity& p : nearby(VH_WORLD_PEDS, 3.0f))  // coup au corps a corps : degats multiplies
        if (ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(p, me, TRUE, TRUE)) {
            const int h = ENTITY::GET_ENTITY_HEALTH(p) - 15 * (stPunch - 1);
            ENTITY::SET_ENTITY_HEALTH(p, h < 0 ? 0 : h, me, FALSE, FALSE); ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(p); }
}

// ---- Joueur ----
void playerMore(Menu m) {
    if (page == 21) return statRows(m);
    m.flip("Ceinture (ne pas tomber du vehicule)", &qBelt, [](bool on) { PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(PLAYER::PLAYER_PED_ID(), on ? 1 : 0); });
    m.flip("Reapparaitre ou je suis mort", &qRespawn);
    m.flip("Traverser les murs (en volant)", &qGhostMe);
    m.flip("Trainee lumineuse", &qTrail, [](bool) { trailPoints.clear(); });
    m.act("Garder ma tenue", [] { static auto f = hookProc<uint32_t (*)(Ped)>("outfitSave"); outfitKept = f ? f(PLAYER::PLAYER_PED_ID()) : 0; say(outfitKept ? "Tenue gardee jusqu'a la fin de la partie" : "Tenue impossible sur cette version"); });
    m.act("Remettre ma tenue", [] { static auto f = hookProc<BOOL (*)(Ped, uint32_t)>("outfitApply"); say(!outfitKept ? "Aucune tenue gardee" : f && f(PLAYER::PLAYER_PED_ID(), outfitKept) ? "Tenue remise" : "Le jeu refuse"); });
    m.act("Equipe complete de gardes (7)", [] { for (int i = 0; i < 7 && guards.size() < 7; ++i) spawnGuard(); });
    m.flip("Teleporter les gardes trop loin", &qFarGuards);
    m.act("Mourir", [] { Ped me = PLAYER::PLAYER_PED_ID(); if (pGod) return say("Coupez d'abord Invincible"); ENTITY::SET_ENTITY_HEALTH(me, 0, Entity{}, FALSE, FALSE); });
}
// ---- Armes ----
void weaponDamage() { Ped me = PLAYER::PLAYER_PED_ID(); for (const VhAmmo& a : held()) PED::VI_SET_PED_WEAPON_DAMAGE_MODIFIER(me, a.weapon, (float)qDamage); }
void weaponMore(Menu m) {
    m.flip("Visee assistee (en visant)", &qAim);
    m.number("Visee : portee", &qAimRange, 10, 20, 200, " m");
    m.number("Visee : douceur", &qAimSmooth, 1, 1, 15);
    m.number("Visee : zone a l'ecran", &qAimFov, 5, 5, 50, " %");
    m.flip("Visee : ignorer derriere les murs", &qAimWall);
    m.flip("Visee : vehicules aussi", &qAimCars);
    m.number("Degats des armes", &qDamage, 1, 1, 20, " x", weaponDamage);
}
void aimTick() {
    if (!qAim || !PLAYER::IS_PLAYER_FREE_AIMING(PLAYER::GET_PLAYER_INDEX()) || GetTickCount64() < menuUntil) return;
    static const int head = boneTag("SKEL_HEAD");
    float best = qAimFov / 200.0f, bx = 0, by = 0; bool found = false;
    auto look = [&](Entity e, Vector3 p) {
        float x, y; if (!worldToScreen(&p, &x, &y)) return;
        const float d = sqrtf((x - 0.5f) * (x - 0.5f) + (y - 0.5f) * (y - 0.5f));
        if (d >= best || (qAimWall && !seen(p))) return;
        best = d; bx = x; by = y; found = true; (void)e; };
    for (const Entity& p : nearby(VH_WORLD_PEDS, (float)qAimRange)) { if (ENTITY::IS_ENTITY_DEAD(p)) continue;
        Vector3 b = PED::GET_PED_BONE_COORDS(p, head, Vector3{}), c = ENTITY::GET_ENTITY_COORDS(p, TRUE); if (dist(b, c) > 3) { b = c; b.z += 0.6f; } look(p, b); }
    if (qAimCars) for (const Entity& c : nearby(VH_WORLD_VEHICLES, (float)qAimRange)) look(c, ENTITY::GET_ENTITY_COORDS(c, TRUE));
    if (!found) return;
    const int dx = (int)((bx - 0.5f) * 1400 / qAimSmooth), dy = (int)((by - 0.5f) * 800 / qAimSmooth);
    if (dx || dy) mouse_event(MOUSEEVENTF_MOVE, dx, dy, 0, 0);
}

// ---- Vehicule ----
const char* STYLES[] = {"prudent", "normal", "presse", "sans regles"};
const uint32_t STYLEBITS[] = {786603, 786603, 1074528293, 786468};
void stopPilot(const char* why) { if (!pilot) return; pilot = 0; if (current().valid()) TASK::CLEAR_PED_TASKS(PLAYER::PLAYER_PED_ID(), TRUE, FALSE); say(why); }
void startPilot(int kind) {
    Vehicle v = mine(); if (!v.valid()) return;
    if (kind == 1) { if (!HUD::IS_WAYPOINT_ACTIVE()) return say("Placez d'abord un marqueur sur la carte"); pilotTo = MAP::_GET_WAYPOINT_COORDS(); }
    Ped me = PLAYER::PLAYER_PED_ID(); const float speed = (float)qPilotSpeed;
    if (kind == 1) TASK::TASK_VEHICLE_DRIVE_TO_COORD(me, v, pilotTo, speed, 1, modelOf(v), (int)STYLEBITS[qPilotStyle], 8.0f, 20.0f);
    else TASK::TASK_VEHICLE_DRIVE_WANDER(me, v, speed, STYLEBITS[qPilotStyle], FALSE);
    pilot = kind; pilotCar = v; say(kind == 1 ? "En route vers le marqueur" : "Balade en cours");
}
void undoDrift() { if (driftGrip > 0 && ENTITY::DOES_ENTITY_EXIST(driftCar)) vehicleHandlingSet(driftCar, VH_HANDLING_GRIP, driftGrip); driftGrip = 0; }
void showCar() { if (hidden.valid() && ENTITY::DOES_ENTITY_EXIST(hidden)) ENTITY::SET_ENTITY_VISIBLE(hidden, TRUE); hidden = Entity{}; }
void noLimit() { if (limitCar.valid() && ENTITY::DOES_ENTITY_EXIST(limitCar)) ENTITY::SET_ENTITY_MAX_SPEED(limitCar, 500.0f); limitCar = Entity{}; }
void noSignals() { Vehicle v = current(); if (v.valid()) { VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(v, TRUE, FALSE); VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(v, FALSE, FALSE); } lightsOn = false; }
void carMore(Menu m) {
    if (page == 2) {
        m.flip("Super frein a main (Espace)", &qHand);
        m.flip("Rouler sur l'eau", &qWater);
        m.flip("Planer en l'air", &qGlide);
        m.flip("Mode drift (Maj)", &qDrift, [](bool on) { if (!on) undoDrift(); });
        m.flip("Traverser les autres vehicules", &qGhost);
        m.flip("Percuter plus fort", &qRam);
        m.number("Limiteur de vitesse (0 = aucun)", &qLimit, 10, 0, 400, " km/h", [] { if (!qLimit) noLimit(); });
        m.number("Puissance moteur en plus", &qPower, 10, 0, 300, " %");
        m.number("Gravite du vehicule", &qCarGravity, 25, 0, 400, " %");
        m.flip("Voiture invisible", &qHideCar, [](bool on) { if (!on) showCar(); });
        m.flip("Laisser le moteur allume en sortant", &qIdle, [](bool on) { Vehicle v = current(); if (v.valid()) VEHICLE::SET_VEHICLE_KEEP_ENGINE_ON_WHEN_ABANDONED(v, on ? TRUE : FALSE); });
        m.act("Arret net", [] { Vehicle v = mine(); if (v.valid()) ENTITY::SET_ENTITY_VELOCITY(v, Vector3{}); });
        m.act("Propulsion vers le haut", [] { Vehicle v = mine(); if (v.valid()) { Vector3 u = carSpeedNow; u.z = 25; ENTITY::SET_ENTITY_VELOCITY(v, u); } });
    } else if (page == 3) {
        m.act("Aller au marqueur tout seul", [] { startPilot(1); });
        m.act("Se balader tout seul", [] { startPilot(2); });
        m.act("Arreter le pilote automatique", [] { if (!pilot) return say("Pilote deja arrete"); stopPilot("Pilote arrete"); });
        m.number("Vitesse du pilote", &qPilotSpeed, 5, 5, 80, " m/s", [] { if (pilot) TASK::SET_DRIVE_TASK_CRUISE_SPEED(PLAYER::PLAYER_PED_ID(), (float)qPilotSpeed); });
        m.choose(std::string("Style de conduite : < ") + STYLES[qPilotStyle] + " >", [](int d) { qPilotStyle = (qPilotStyle + d + 4) % 4; if (pilot) TASK::SET_DRIVE_TASK_DRIVING_STYLE(PLAYER::PLAYER_PED_ID(), STYLEBITS[qPilotStyle]); });
        m.flip("Reprendre la main en appuyant sur une touche", &qPilotStop);
    } else {
        m.flip("Clignotant gauche", &qLeft, [](bool on) { if (!on) noSignals(); }); m.flip("Clignotant droit", &qRight, [](bool on) { if (!on) noSignals(); });
        m.flip("Clignotants automatiques", &qAuto, [](bool on) { if (!on) noSignals(); });
        m.flip("Feux stop a l'arret", &qBrake, [](bool on) { Vehicle v = current(); if (!on && v.valid()) VEHICLE::SET_VEHICLE_BRAKE_LIGHTS(v, FALSE); });
        m.flip("Sirene muette", &qMute, [](bool on) { Vehicle v = current(); if (v.valid()) VEHICLE::SET_VEHICLE_HAS_MUTED_SIRENS(v, on ? TRUE : FALSE); });
        m.act("Ouvrir les vitres", [] { Vehicle v = mine(); if (v.valid()) for (int i = 0; i < 4; ++i) VEHICLE::ROLL_DOWN_WINDOW(v, i); });
        m.act("Fermer les vitres", [] { Vehicle v = mine(); if (v.valid()) for (int i = 0; i < 4; ++i) VEHICLE::ROLL_UP_WINDOW(v, i); });
        m.act("Changer de place", [] { Vehicle v = mine(); if (!v.valid()) return; static int seat = -1;
            for (int i = 0; i < 6; ++i) { if (++seat > 4) seat = -1; if (VEHICLE::IS_VEHICLE_SEAT_FREE(v, seat)) { PED::SET_PED_INTO_VEHICLE(PLAYER::PLAYER_PED_ID(), v, seat); return; } } say("Aucune place libre"); });
        m.act("Monter dans le vehicule le plus proche", [] { std::vector<Entity> l = nearby(VH_WORLD_VEHICLES, 30.0f); if (l.empty()) return say("Aucun vehicule proche"); Vector3 at = myPos(); Entity best = l[0];
            for (Entity e : l) if (dist(ENTITY::GET_ENTITY_COORDS(e, TRUE), at) < dist(ENTITY::GET_ENTITY_COORDS(best, TRUE), at)) best = e; PED::SET_PED_INTO_VEHICLE(PLAYER::PLAYER_PED_ID(), best, -1); });
        m.act("Supprimer ma voiture", [] { Vehicle v = mine(); if (v.valid()) erase(v); });
        m.act("Detruire ma voiture", [] { Vehicle v = mine(); if (v.valid()) FIRE::ADD_EXPLOSION(ENTITY::GET_ENTITY_COORDS(v, TRUE), 2, 1.0f, TRUE, FALSE, 0.5f); });
    }
}
void carExtraTick(float dt) {
    Vehicle v = current(); Ped me = PLAYER::PLAYER_PED_ID();
    if (driftGrip > 0 && (!qDrift || !(v == driftCar) || !keyHeld(VK_SHIFT))) undoDrift();
    if (hidden.valid() && !(v == hidden)) showCar();
    if (limitCar.valid() && !(v == limitCar)) noLimit();
    if (!v.valid() || freeCam) { carWasId = Entity{}; if (pilot && !v.valid()) { pilot = 0; say("Pilote arrete"); } return; }
    Vector3 at = ENTITY::GET_ENTITY_COORDS(v, TRUE);
    if (v == carWasId && dt > 0.001f) { Vector3 s; s.x = (at.x - carWas.x) / dt; s.y = (at.y - carWas.y) / dt; s.z = (at.z - carWas.z) / dt; if (fabsf(s.x) + fabsf(s.y) + fabsf(s.z) < 400) carSpeedNow = s; } else carSpeedNow = Vector3{};
    carWas = at; carWasId = v;
    const float speed = ENTITY::GET_ENTITY_SPEED(v);
    if (pilot) {
        bool touched = false; for (int k : std::initializer_list<int>{'Z', 'W', 'S', 'Q', 'A', 'D', VK_SPACE}) touched |= keyHeld(k);
        if (pilot == 1) { Vector3 d = pilotTo; d.z = at.z; if (dist(d, at) < 15) stopPilot("Arrive"); }
        if (pilot && qPilotStop && touched && GetTickCount64() > menuUntil && !typing) stopPilot("Pilote arrete");
    }
    if (qHand && keyHeld(VK_SPACE) && speed > 0.5f) ENTITY::SET_ENTITY_VELOCITY(v, Vector3{});
    if (qDrift && keyHeld(VK_SHIFT) && driftGrip <= 0) { float g = 0; if (vehicleHandlingGet(v, VH_HANDLING_GRIP, &g) && g > 0) { driftGrip = g; driftCar = v; vehicleHandlingSet(v, VH_HANDLING_GRIP, g * 0.45f); } }
    if (qPower) VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(v, 1.0f + qPower / 100.0f);
    if (qLimit) { limitCar = v; ENTITY::SET_ENTITY_MAX_SPEED(v, qLimit / 3.6f); }
    if (qGhost) for (const Entity& o : nearby(VH_WORLD_VEHICLES, 25.0f)) ENTITY::SET_ENTITY_NO_COLLISION_ENTITY(v, o, TRUE);
    if (qRam && speed > 8) for (const Entity& o : nearby(VH_WORLD_VEHICLES, 7.0f)) if (ENTITY::HAS_ENTITY_BEEN_DAMAGED_BY_ENTITY(o, v, TRUE, TRUE)) {
        ENTITY::CLEAR_ENTITY_LAST_DAMAGE_ENTITY(o); Vector3 f = ENTITY::GET_ENTITY_FORWARD_VECTOR(v); f.x *= speed * 1.5f; f.y *= speed * 1.5f; f.z = 6; ENTITY::SET_ENTITY_VELOCITY(o, f); }
    Vector3 s = carSpeedNow; bool change = false;
    if (qWater && !vFly) { alignas(16) float h[4] = {}; if (WATER::GET_WATER_HEIGHT_NO_WAVES(at, (Any)h) && at.z < h[0] + 0.9f && at.z > h[0] - 4) { s.z = (h[0] + 0.9f - at.z) * 5; change = true; } }
    const bool air = !VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(v) && ENTITY::GET_ENTITY_HEIGHT_ABOVE_GROUND(v, FALSE) > 2.0f;
    if (qGlide && air && s.z < -2.5f) { s.z = -2.5f; change = true; }
    if (qCarGravity != 100 && air && !change) { s.z -= 9.8f * (qCarGravity / 100.0f - 1) * dt; change = true; }
    if (change && !vFly) ENTITY::SET_ENTITY_VELOCITY(v, s);
    if (qHideCar) { hidden = v; ENTITY::SET_ENTITY_VISIBLE(v, FALSE); }
    bool l = qLeft, r = qRight; if (qAuto) { l |= keyHeld('Q') || keyHeld('A'); r |= keyHeld('D'); }
    if (l || r || lightsOn) { VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(v, TRUE, l ? TRUE : FALSE); VEHICLE::SET_VEHICLE_INDICATOR_LIGHTS(v, FALSE, r ? TRUE : FALSE); lightsOn = l || r; }
    if (qBrake && speed < 0.5f) VEHICLE::SET_VEHICLE_BRAKE_LIGHTS(v, TRUE);
    if (qBelt) PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(me, 1);
}

// ---- Monde ----
void punish(Entity p, int how) {
    if (how == 1) ENTITY::FREEZE_ENTITY_POSITION(p, TRUE);
    else if (how == 2) FIRE::ADD_EXPLOSION(ENTITY::GET_ENTITY_COORDS(p, TRUE), 2, 1.0f, TRUE, FALSE, 0.5f);
    else if (how == 3) erase(p);
    else if (how == 4) ignite(p);
    else { Vector3 a = ENTITY::GET_ENTITY_COORDS(p, TRUE), me = myPos(); a.x = (a.x - me.x) * 4; a.y = (a.y - me.y) * 4; a.z = 12; ENTITY::SET_ENTITY_VELOCITY(p, a); }
}
const char* NEARBY[] = {"rien", "geler", "exploser", "supprimer", "enflammer", "repousser"};
void wind() { MISC::SET_WIND_SPEED(qWind < 0 ? -1.0f : (float)qWind); MISC::SET_WIND_DIRECTION(qWind < 0 ? -1.0f : qWindDir * 0.0174533f); }
int clearKind(int kind, float range) { int n = 0; for (Entity e : nearby(kind, range)) { bool keep = false; for (const Placed& p : scene) keep |= p.e == e; if (keep) continue; erase(e); ++n; } return n; }
void worldMore(Menu m) {
    if (page == 20) {
        m.number("Vent (-1 = jeu)", &qWind, 1, -1, 12, "", wind); m.number("Direction du vent", &qWindDir, 15, 0, 345, " deg", wind);
        m.choose(std::string("Lumiere autour de moi : < ") + COLOURS[qLight] + " >", [](int d) { qLight = (qLight + d + 12) % 12; });
        m.number("Lumiere : portee", &qLightRange, 5, 5, 60, " m"); m.number("Lumiere : intensite", &qLightPower, 1, 1, 20);
        m.choose(std::string("Couleur de la circulation : < ") + COLOURS[qPaint] + " >", [](int d) { qPaint = (qPaint + d + 12) % 12; painted.clear(); });
    } else if (page == 21) {
        m.choose(std::string("Si on m'approche : < ") + NEARBY[qNear] + " >", [](int d) { qNear = (qNear + d + 6) % 6; });
        m.number("Distance d'approche", &qNearRange, 2, 2, 50, " m");
        m.flip("Tout le monde s'enfuit", &qFlee);
        m.act("Supprimer les objets proches", [] { say("Objets supprimes : " + std::to_string(clearKind(VH_WORLD_OBJECTS, 30.0f))); });
        m.act("Supprimer les corps", [] { PED::VI_CLEAR_AREA_OF_DEAD_PEDS(myPos(), 60.0f, FALSE, FALSE, FALSE); say("Corps supprimes"); });
    } else {
        m.act("Marqueur sur ma voiture", [] { remote([](Vehicle v) { Vector3 p = ENTITY::GET_ENTITY_COORDS(v, TRUE); TASK::SET_NEW_WAYPOINT(p.x, p.y, p.z, 0); say("Marqueur pose"); }); });
        m.act("Marqueur sur ma derniere mort", [] { if (!hasDeath) return say("Pas de mort enregistree"); TASK::SET_NEW_WAYPOINT(deathPos.x, deathPos.y, deathPos.z, 0); say("Marqueur pose"); });
        m.act("Retirer le marqueur", [] { HUD::SET_WAYPOINT_OFF(); });
        m.act("Enregistrer le marqueur en position 1", [] { if (!HUD::IS_WAYPOINT_ACTIVE()) return say("Placez d'abord un marqueur sur la carte"); slot_[0] = MAP::_GET_WAYPOINT_COORDS(); used[0] = true; positions(true); say("Position enregistree"); });
        m.act("Tres haut dans le ciel", [] { Vector3 p = myPos(); p.z += 1000; moveMe(p); if (!current().valid()) PED::VI_GIVE_PARACHUTE_TO_PED(PLAYER::PLAYER_PED_ID(), TRUE, 0); });
    }
}

// ---- Jeu ----
struct Snake { bool on = false; std::deque<std::pair<int, int>> body; int dx = 1, dy = 0, ndx = 1, ndy = 0, fx = 0, fy = 0, score = 0, best = 0; bool over = false; ULONGLONG at = 0; } snake;
const int SW = 24, SH = 16;
void snakeFood() { for (;;) { snake.fx = rand() % SW; snake.fy = rand() % SH; bool hit = false; for (auto& b : snake.body) hit |= b.first == snake.fx && b.second == snake.fy; if (!hit) return; } }
void snakeStart() { snake.on = true; snake.over = false; snake.score = 0; snake.dx = snake.ndx = 1; snake.dy = snake.ndy = 0; snake.body = {{8, 8}, {7, 8}, {6, 8}}; snake.at = GetTickCount64(); snakeFood(); }
void snakeKey(DWORD k) {
    auto go = [](int x, int y) { if (x != -snake.dx || y != -snake.dy) { snake.ndx = x; snake.ndy = y; } };
    if (k == VK_UP || k == VK_NUMPAD8 || k == 'Z' || k == 'W') go(0, -1); else if (k == VK_DOWN || k == VK_NUMPAD2 || k == 'S') go(0, 1);
    else if (k == VK_LEFT || k == VK_NUMPAD4 || k == 'Q' || k == 'A') go(-1, 0); else if (k == VK_RIGHT || k == VK_NUMPAD6 || k == 'D') go(1, 0);
    else if (k == VK_RETURN && snake.over) snakeStart(); else if (k == VK_ESCAPE || k == VK_BACK || (int)k == VK_NUMPAD0) snake.on = false;
}
void snakeStep() {
    const ULONGLONG wait = snake.score > 30 ? 70 : 130 - snake.score * 2;
    if (snake.over || GetTickCount64() - snake.at < wait) return;
    snake.at = GetTickCount64(); snake.dx = snake.ndx; snake.dy = snake.ndy;
    const int x = snake.body.front().first + snake.dx, y = snake.body.front().second + snake.dy;
    const bool eat = x == snake.fx && y == snake.fy; if (!eat) snake.body.pop_back();
    bool dead = x < 0 || y < 0 || x >= SW || y >= SH; for (auto& b : snake.body) dead |= b.first == x && b.second == y;
    if (dead) { snake.over = true; if (snake.score > snake.best) snake.best = snake.score; return; }
    snake.body.push_front({x, y}); if (eat) { ++snake.score; snakeFood(); }
}
void snakeDraw(uint32_t colour, float aspect) {
    snakeStep(); const float ch = 0.032f, cw = ch / aspect, x0 = 0.5f - SW * cw / 2, y0 = 0.22f;
    drawRect(x0 - 0.006f, y0 - 0.05f, SW * cw + 0.012f, SH * ch + 0.10f, 0x0B0B10F4); drawRect(x0, y0, SW * cw, SH * ch, 0x1A1A26FF);
    drawText((lang::tr("Score") + " " + std::to_string(snake.score) + "   " + lang::tr("Record") + " " + std::to_string(snake.best)).c_str(), x0, y0 - 0.038f, 0.022f, 0xFFFFFFFF, 0);
    drawRect(x0 + snake.fx * cw + cw * 0.15f, y0 + snake.fy * ch + ch * 0.15f, cw * 0.7f, ch * 0.7f, 0xF5C542FF);
    for (auto& b : snake.body) drawRect(x0 + b.first * cw + cw * 0.05f, y0 + b.second * ch + ch * 0.05f, cw * 0.9f, ch * 0.9f, colour);
    drawText(lang::tr(snake.over ? "Perdu ! Entree : rejouer   Retour : quitter" : "Fleches : diriger   Retour : quitter").c_str(), 0.5f, y0 + SH * ch + 0.013f, 0.020f, 0xC0C0D0FF, 1);
}
void screenshot() {
    static auto f = hookProc<int (*)(const char*, BOOL)>("captureScreen"); if (!f) return say("Il faut une version plus recente de ViceHook");
    const std::wstring p = file(); std::wstring dir = p.substr(0, p.find_last_of(L"\\/") + 1) + L"Obsidian_photos"; CreateDirectoryW(dir.c_str(), nullptr);
    SYSTEMTIME t; GetLocalTime(&t); wchar_t n[80]; _snwprintf(n, 80, L"\\%04d-%02d-%02d_%02d-%02d-%02d.png", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    char u[1400] = ""; WideCharToMultiByte(CP_UTF8, 0, (dir + n).c_str(), -1, u, sizeof u, nullptr, nullptr); say(f(u, FALSE) ? "Photo enregistree dans Obsidian_photos" : "Photo impossible");
}
void gameMore(Menu m) {
    if (page == 20) {
        m.flip("Info : altitude", &nAlt); m.flip("Info : direction", &nHead); m.flip("Info : sante", &nHealth); m.flip("Info : vehicules proches", &nCars); m.flip("Info : objets proches", &nObjects);
        m.flip("Info : heure reelle", &nRealTime); m.flip("Info : distance du marqueur", &nWay);
    } else {
        m.act("Prendre une photo", screenshot);
        m.act("Radio : morceau suivant", [] { AUDIO::SKIP_RADIO_FORWARD(); });
        m.act("Jouer a Snake", snakeStart);
    }
}
void infoMore() {
    float y = 0.97f; char t[96]; auto line = [&](const char* s) { drawText(s, 0.985f, y - 0.024f, 0.019f, 0xFFFFFFFF, 2); y -= 0.025f; };
    Vector3 p = myPos();
    if (nAlt) { snprintf(t, sizeof t, "%s %d m", lang::tr("Altitude").c_str(), (int)p.z); line(t); }
    if (nHead) { float h = fmodf(ENTITY::GET_ENTITY_HEADING(PLAYER::PLAYER_PED_ID()) * 57.2958f + 720, 360); static const char* D[] = {"N", "NO", "O", "SO", "S", "SE", "E", "NE"}; snprintf(t, sizeof t, "%s %d", lang::current() == lang::FR ? D[(int)((h + 22.5f) / 45) % 8] : (const char*[]){"N", "NW", "W", "SW", "S", "SE", "E", "NE"}[(int)((h + 22.5f) / 45) % 8], (int)h); line(t); }
    if (nHealth) { Ped me = PLAYER::PLAYER_PED_ID(); snprintf(t, sizeof t, "%s %d / %d", lang::tr("Sante").c_str(), (int)ENTITY::GET_ENTITY_HEALTH(me), (int)ENTITY::GET_ENTITY_MAX_HEALTH(me, FALSE)); line(t); }
    if (nCars) { snprintf(t, sizeof t, "%s : %d", lang::tr("Vehicules").c_str(), (int)nearby(VH_WORLD_VEHICLES, 100).size()); line(t); }
    if (nObjects) { snprintf(t, sizeof t, "%s : %d", lang::tr("Objets").c_str(), (int)nearby(VH_WORLD_OBJECTS, 100).size()); line(t); }
    if (nRealTime) { SYSTEMTIME s; GetLocalTime(&s); snprintf(t, sizeof t, "%02d:%02d:%02d", s.wHour, s.wMinute, s.wSecond); line(t); }
    if (nWay && HUD::IS_WAYPOINT_ACTIVE()) { Vector3 w = MAP::_GET_WAYPOINT_COORDS(); w.z = p.z; snprintf(t, sizeof t, "%s %.1f km", lang::tr("Marqueur").c_str(), dist(w, p) / 1000); line(t); }
}
void extraTick(uint32_t colour) {
    const float dt = MISC::GET_FRAME_TIME(); const ULONGLONG now = GetTickCount64(); Ped me = PLAYER::PLAYER_PED_ID();
    carExtraTick(dt); aimTick(); infoMore();
    const bool dead = ENTITY::IS_ENTITY_DEAD(me);
    if (qWasDead && !dead && qRespawn && hasDeath) { qComeBack = true; extraSlow = now; }
    qWasDead = dead;
    if (qComeBack && now - extraSlow > 3000) { qComeBack = false; jumpTo(deathPos); }
    const bool ghost = qGhostMe && flying; if (ghost || meGhost) { ENTITY::SET_ENTITY_COLLISION(me, ghost ? FALSE : TRUE, TRUE, FALSE); meGhost = ghost; }
    if (qTrail) {
        Vector3 p = myPos(); p.z -= 0.6f; if (trailPoints.empty() || dist(trailPoints.back(), p) > 0.5f) { if (!trailPoints.empty() && dist(trailPoints.back(), p) > 30) trailPoints.clear(); trailPoints.push_back(p); } if (trailPoints.size() > 50) trailPoints.pop_front();
        float px = 0, py = 0; bool had = false; int i = 0;
        for (const Vector3& q : trailPoints) { float x, y; const bool ok = worldToScreen(&q, &x, &y); if (ok && had) drawLine(px, py, x, y, 0.004f, (colour & 0xFFFFFF00) | (uint32_t)(20 + 4 * i)); had = ok; px = x; py = y; ++i; }
    }
    if (qLight) { const uint32_t c = pickColour(qLight, 0); Vector3 p = myPos(); p.z += 1.5f; GRAPHICS::DRAW_LIGHT_WITH_RANGE(p, c >> 16 & 255, c >> 8 & 255, c & 255, (float)qLightRange, (float)qLightPower); }
    if (qFlee) PLAYER::SET_ALL_RANDOM_PEDS_FLEE_THIS_FRAME(me);
    static ULONGLONG slow = 0; if (now - slow < 400) return; slow = now;
    if (qNear) for (const Entity& p : nearby(VH_WORLD_PEDS, (float)qNearRange)) if (!ENTITY::IS_ENTITY_DEAD(p)) punish(p, qNear);
    if (qFarGuards) for (Ped g : guards) if (dist(ENTITY::GET_ENTITY_COORDS(g, TRUE), myPos()) > 60) ENTITY::SET_ENTITY_COORDS_NO_OFFSET(g, ahead(-3.0f), FALSE, FALSE, FALSE, 0);
    if (qPaint) { int n = 0; for (const Entity& c : nearby(VH_WORLD_VEHICLES, 80.0f)) {
        bool done = false; for (const Entity& e : painted) done |= e == c; if (done) continue;
        uint32_t a, b; float d; vehiclePaintNearest(c, 1, pickColour(qPaint, (int)painted.size()), &a, &b, &d); painted.push_back(c); if (painted.size() > 200) painted.pop_front(); if (++n > 2) break; } }
}

// Les noms de commandes de Stand marchent aussi dans la boite de commandes.
std::string aliasOf(const std::string& name) {
    static const std::map<std::string, const char*> A = {
        {"Invincible", "godmode"}, {"Demi-invincible (soin continu)", "demigodmode"}, {"Me soigner", "refillhealth"}, {"Sante maximum (0 = jeu)", "maxhealth"}, {"Regeneration", "regenrate healthrate"}, {"Endurance infinie", "infstamina"},
        {"Ne jamais tomber (ragdoll)", "grace"}, {"Atterrissage doux", "gracefullanding"}, {"Super saut", "superjump"}, {"Super course (en sprintant)", "superrun"}, {"Course rapide", "walkspeed"}, {"Nage rapide", "swimspeed"}, {"Voler (ZQSD, Espace, Ctrl)", "levitate"}, {"Vitesse de vol", "levitatespeed"}, {"Super vol (tres rapide)", "superflight"}, {"Mode ivre", "drunkmode"},
        {"Invisible", "invisibility"}, {"Pas de sang", "noblood"}, {"Toujours mouille", "lockwetness wetness"}, {"Niveau de recherche", "wanted"}, {"Verrouiller ce niveau", "lockwantedlevel"}, {"Ceinture (ne pas tomber du vehicule)", "seatbelt"}, {"Reapparaitre ou je suis mort", "respawnrecall"}, {"Mourir", "ewo suicide"}, {"Traverser les murs (en volant)", "nocollision"}, {"Trainee lumineuse", "trail"}, {"Garder ma tenue", "saveoutfit"}, {"Remettre ma tenue", "outfit"}, {"Arreter l'animation", "cancelanim"},
        {"Equipe complete de gardes (7)", "spawnbodyguards"}, {"Renvoyer mes gardes", "delbodyguards"}, {"Gardes invincibles", "bodyguardimmortality"}, {"Les faire venir a moi", "tpbodyguards"}, {"Teleporter les gardes trop loin", "bodyguardsteleportwhenfar"},
        {"Tout prendre (armes a feu)", "allguns"}, {"Munitions au max", "fillammo"}, {"Vider les munitions", "removeammo"}, {"Chargeur sans fond", "bottomless noreload"}, {"Sans recul ni dispersion (toutes)", "norecoil nospread"}, {"Tir rapide (viser + tirer)", "rapidfire"}, {"Balles a tete chercheuse", "magicbullets"}, {"Tir automatique sur la cible visee", "triggerbot"}, {"Super coups au corps a corps", "supermelee"}, {"Visee assistee (en visant)", "aimbot"}, {"Visee : portee", "aimbotrange"}, {"Visee : douceur", "aimbotsmoothing"}, {"Visee : ignorer derriere les murs", "aimbotloscheck"}, {"Visee : vehicules aussi", "aimbotvehicles"}, {"Degats des armes", "damagemultiplier"}, {"Pistolet a gravite (viser / tirer)", "gravitygun"}, {"Balles explosives", "explosivehits"}, {"Type d'explosion", "exptype"}, {"Canon a voitures", "vehiclegun"}, {"Viseur laser", "lasersights"}, {"Vol de voiture", "drivegun"}, {"Balles soignantes", "revivegun"},
        {"Voiture invincible", "vehgodmode"}, {"Reparer et laver", "fixvehicle"}, {"Toujours propre", "mint"}, {"Voiture invisible", "vehinvisibility"}, {"Remettre sur ses roues", "flipvehicle"}, {"Turbo (touche X)", "superdrive vehrocket"}, {"Puissance du turbo", "superdrivespeed"}, {"Saut de voiture (touche C)", "vehjump"}, {"Voiture volante", "vehfly"}, {"Super frein a main (Espace)", "superhandbrake"}, {"Rouler sur l'eau", "driveonwater"}, {"Planer en l'air", "vehglide"}, {"Mode drift (Maj)", "driftmode"}, {"Traverser les autres vehicules", "ghostvehicles"}, {"Percuter plus fort", "increasedrammingforce"}, {"Limiteur de vitesse (0 = aucun)", "speedlimit"}, {"Puissance moteur en plus", "enginepowermult"}, {"Gravite du vehicule", "gravitymultiplier"}, {"Propulsion vers le haut", "verticalboost"}, {"Laisser le moteur allume en sortant", "leaveengineon"}, {"Arret net", "exitstop"},
        {"Aller au marqueur tout seul", "autodrive goto"}, {"Arreter le pilote automatique", "stopautodrive"}, {"Vitesse du pilote", "autodrivespeed"}, {"Style de conduite", "autodrivestyle"}, {"Reprendre la main en appuyant sur une touche", "autodriveautocancel"}, {"Clignotants automatiques", "autosignal"}, {"Clignotant gauche", "signal"}, {"Clignotant droit", "signal"}, {"Feux stop a l'arret", "brakelights"}, {"Sirene muette", "mutesirens"}, {"Changer de place", "setseat"}, {"Monter dans le vehicule le plus proche", "instaseat"}, {"Supprimer ma voiture", "deletevehicle"}, {"Detruire ma voiture", "destroyvehicle"}, {"L'amener a moi", "calllastvehicle"}, {"Monter dedans", "enterlastvehicle"}, {"Demarrer le moteur", "toggleengine"}, {"Compteur de vitesse", "arspeedometer"},
        {"A mon marqueur", "tpwp"}, {"Aller automatiquement au marqueur", "autotpwp"}, {"Annuler la derniere teleportation", "undoteleport"}, {"Copier ma position", "copypos"}, {"Coller : aller a la position copiee", "pastepos"}, {"Tres haut dans le ciel", "tphigh"}, {"Nettoyer la zone", "cleararea"}, {"Supprimer les vehicules proches", "clearvehicles"}, {"Supprimer les passants proches", "clearpeds"}, {"Supprimer les objets proches", "clearobjects"}, {"Couleur de la circulation", "colourtraffic trafficcolour"}, {"Sans circulation", "notraffic"}, {"Sans pietons", "nopedestrians"}, {"Sans trains", "trains"}, {"Si on m'attaque", "hostilitypunishments"}, {"Si on m'approche", "proximitypunishments"}, {"Distance d'approche", "punishableproximity"},
        {"Squelette des passants", "npcboneesp"}, {"Boites autour des passants", "boxesp"}, {"Lignes vers les passants", "lineesp"}, {"Portee", "esprange"}, {"Heure", "time"}, {"Figer l'heure", "locktime"}, {"Heure reelle du PC", "systime"}, {"Horloge acceleree", "clockspeed"}, {"Meteo", "weather"}, {"Niveau de l'eau", "waterheight"}, {"Force des vagues (-1 = jeu)", "waterstrength"}, {"Interaction (viser pour agir)", "dedsecmode"}, {"Lumiere autour de moi", "aestheticcolour"}, {"Lumiere : portee", "aestheticrange"}, {"Lumiere : intensite", "aestheticintensity"}, {"Couper les lumieres lointaines", "blackout"}, {"Balise sur le marqueur", "arwaypoint"},
        {"Camera libre", "freecam"}, {"Vitesse de la camera libre", "freecamspeed"}, {"Me teleporter a la camera", "freecamtp"}, {"Sans secousses de camera", "nocamshake"}, {"Pas de cascades au ralenti", "nostuntjumps"}, {"Sans camera cinematique", "nocinematiccamera"}, {"Sans camera d'inactivite", "noidlecam"}, {"Vision nocturne", "nightvision"}, {"Vision thermique", "thermalvision"}, {"Vitesse du temps", "timescale"}, {"Ralenti en visant", "aimtimescale"}, {"Reveler toute la carte", "revealmap"}, {"Afficher l'heure", "infoclock"}, {"Afficher la vitesse", "infospeed"}, {"Afficher les images/seconde", "infotps fps"}, {"Afficher ma position", "infoposition"}, {"Afficher le nombre de passants", "infopeds"}, {"Info : altitude", "infoaltitude"}, {"Info : vehicules proches", "infovehicles"}, {"Info : objets proches", "infoobjects"}, {"Info : heure reelle", "infotime"}, {"Prendre une photo", "screenshot"}, {"Jouer a Snake", "snake"}, {"Radio : morceau suivant", "ipod"}};
    auto i = A.find(name); return i == A.end() ? "" : std::string(i->second) + " ";
}
