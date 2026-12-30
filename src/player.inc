// ---- Never wanted et teleportation au marqueur ----
bool neverWanted = false; ULONGLONG wantedSlow = 0;
void setNeverWanted(bool on) {
    neverWanted = on;
    Ped me = PLAYER::PLAYER_PED_ID();
    MISC::VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT(me, on ? TRUE : FALSE);
    PLAYER::SET_POLICE_IGNORE_PLAYER(me, on ? TRUE : FALSE);
    if (on) { PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me); PLAYER::SET_MAX_WANTED_LEVEL(0); PLAYER::_SET_MAX_WANTED_LEVEL_2(0); }
    else { PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(me, FALSE); PLAYER::SET_MAX_WANTED_LEVEL(5); PLAYER::_SET_MAX_WANTED_LEVEL_2(5); }
    say(on ? "Never wanted : OUI" : "Never wanted : non");
}
struct { bool on = false; Entity who; Vector3 dest, from; ULONGLONG start = 0, loaded = 0; } tp;
void startTeleportTo(const Vector3& dest) {
    if (tp.on) return;
    Vehicle v = current();
    tp.who = v.valid() ? (Entity)v : (Entity)PLAYER::PLAYER_PED_ID();
    tp.dest = dest;
    tp.from = ENTITY::GET_ENTITY_COORDS(tp.who, TRUE);
    tp.on = true; tp.start = GetTickCount64(); tp.loaded = 0;
    say("Teleportation...");
}
void startTeleport() {
    if (!HUD::IS_WAYPOINT_ACTIVE()) return say("Placez d'abord un marqueur sur la carte");
    startTeleportTo(MAP::_GET_WAYPOINT_COORDS());
}
// En attente au-dessus du point, le temps que le decor charge, puis pose au sol.
void playerTick() {
    ULONGLONG now = GetTickCount64();
    Ped me = PLAYER::PLAYER_PED_ID();
    if (neverWanted) {
        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(me);
        PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(me, TRUE);
        if (now - wantedSlow > 500) {  // le jeu (et un personnage qui change apres une mort) remet ces reglages
            wantedSlow = now; PLAYER::SET_MAX_WANTED_LEVEL(0); PLAYER::_SET_MAX_WANTED_LEVEL_2(0);
            MISC::VI_SET_WANTED_LEVEL_BLOCKED_BY_SCRIPT(me, TRUE); PLAYER::SET_POLICE_IGNORE_PLAYER(me, TRUE);
        }
    }
    if (!tp.on) return;
    if (!ENTITY::DOES_ENTITY_EXIST(tp.who)) { tp.on = false; return; }
    Vector3 high = tp.dest; high.z = tp.dest.z > 1 ? tp.dest.z + 50 : 150;
    STREAMING::REQUEST_COLLISION_AT_COORD(high);
    ENTITY::FREEZE_ENTITY_POSITION(tp.who, TRUE);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(tp.who, high, FALSE, FALSE, FALSE, 0);
    if (ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(tp.who)) { if (!tp.loaded) tp.loaded = now; }
    else tp.loaded = 0;
    bool late = now - tp.start > 12000;
    if (!late && (!tp.loaded || now - tp.loaded < 700)) return;
    Vector3 top = tp.dest, bottom = tp.dest; top.z = 800; bottom.z = -100;
    VhRayHit hit;
    bool found = raycast(&top, &bottom, VH_RAY_ALL, tp.who, VH_RAY_THROUGH_GLASS, &hit) > 0;
    if (!found && !late) return;
    Vector3 p = tp.from;  // sol introuvable : retour au depart plutot que tomber sous la carte
    if (found) { p = hit.pos; p.z += 1.0f; }
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(tp.who, p, FALSE, FALSE, FALSE, 0);
    ENTITY::FREEZE_ENTITY_POSITION(tp.who, FALSE);
    tp.on = false;
    say(found ? "Arrive" : "Sol introuvable : retour au depart");
}
