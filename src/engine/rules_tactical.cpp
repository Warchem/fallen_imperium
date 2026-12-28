// The tactical action: activation, movement, space cannon offense, space
// combat, invasion and production.
#include <algorithm>
#include <memory>
#include <cstring>
#include <set>

#include "engine/map.h"
#include "engine/rules.h"

namespace ti {

namespace {
constexpr int kGroundMaskT = (1 << int(UnitType::Infantry)) | (1 << int(UnitType::Mech));

std::string unitList(const Force& f, const Game* g = nullptr, int p = -1) {
    std::string s;
    for (int t = 0; t < kUnitTypes; ++t) {
        if (!f.n[t]) continue;
        if (!s.empty()) s += ", ";
        // (0.52.0: the Ghemina's flagships by name - "The Lady", "The Lord")
        if (g && isFlagship(UnitType(t)) && p >= 0 && p < g->numPlayers && g->players[size_t(p)].unit[int(UnitType::Flagship2)] >= 0)
            s += unitLabel(*g, p, UnitType(t));
        else
            s += std::to_string(f.n[t]) + " " + unitTypeName(UnitType(t), f.n[t] > 1);
    }
    return s;
}

bool anyShipCanReach(const Game& g, int p, int sys) {
    for (size_t s = 0; s < g.systems.size(); ++s) {
        if (int(s) == sys || (g.systems[s].hasToken(p) && !g.fx.dominusOrb && !(heroActive(g, p, "nomad") && flagshipIn(g, p, int(s))) &&
                              !freeholdAt(g, p, int(s))))  // (0.82.2 Freehold Starport)
            continue;
        const Force& f = g.systems[s].space[p];
        for (int t : kShipIdx)
            if (f.n[t] && shipReach(g, p, int(s), sys, UnitType(t), moveBonusMax(g, p)).ok) return true;
        // (fixes 49, the tester: "When activating a system where you dont have enough movement and afterwards adding movement to 1
        // ship so it moves 3, the timing for actually moving ships seems to have gone by") Captain Mendosa / Captain's Genome: one
        // ship moves as fast as the fastest ship on the board - checkMovePlan allowed it, but this check said nothing could reach
        if (g.fixes >= 49 && g.fx.mendosa && p == g.activePlayer) {
            const int top = maxShipMove(g);
            for (int t : kShipIdx) {
                if (!f.n[t] || UnitType(t) == UnitType::Fighter) continue;
                const int mv = moveValue(g, p, int(s), UnitType(t));
                if ((mv > 0 || zeroMoveShip(g, p, UnitType(t))) && mv < top && shipReach(g, p, int(s), sys, UnitType(t), top - mv + moveBonusMax(g, p)).ok) return true;
            }
        }
        // Floating factories move like ships
        if (f.count(UnitType::SpaceDock) && movesAsShip(g, p, UnitType::SpaceDock) &&
            (shipReach(g, p, int(s), sys, UnitType::SpaceDock, moveBonusMax(g, p)).ok ||
             (g.fixes >= 67 && mendosaReach(g, p, int(s), sys, UnitType::SpaceDock).ok)))
            return true;
    }
    // (fixes 54, R1) the ships here fly out and back for units on the way - only with a planet here to land on that isn't ours; fixes
    // 55 (owner 2026-11-30, RULES-CHECK 0.91.2 Q1: "Game should always ask") also to move ground forces between our own planets here
    return g.fixes >= 54 && roundTripPickup(g, p, sys, g.fixes < 55);
}

bool enemyUnitsIn(const Game& g, int p, int sys) {
    const SystemState& s = g.systems[sys];
    for (int q = 0; q < g.numPlayers; ++q) {
        if (q == p) continue;
        if (!s.space[q].empty()) return true;
        for (int16_t pl : s.planets)
            if (!g.planets[pl].units[q].empty()) return true;
    }
    return false;
}
}  // namespace

void Rules::tacticalAction(int p) {
    Player& pl = G.players[p];
    activated_ = false;
    std::vector<Option> opts;
    const bool zeu = zeu_;  // Z'eu Omega: no command token, not a home system
    zeu_ = false;
    const bool wtac = warfareTac_;  // Thunder's Edge Warfare: no command token, any system (even with our token)
    warfareTac_ = false;
    for (size_t s = 0; s < G.systems.size(); ++s)
        if ((canActivate(G, p, int(s)) || (wtac && G.systems[s].hasToken(p) && !G.systems[s].isHyperlane())) && !(zeu && G.systems[s].home >= 0))
            opts.push_back({int(s), sysName(int(s)), ""});
    if (opts.empty()) return;
    if (!zeu && !wtac) opts.push_back({-2, "Back", "Choose a different action."});
    // (0.91.11, GitHub #7: "Warfare sometimes does not remove the command token" - a Thunder's Edge game: its Warfare is a tactical
    // action, not the original card's "take a token back") the question says which card this is
    int sys = pick(p, Tag::Activate, wtac ? "Warfare (Thunder's Edge card): activate which system?" : "Activate which system?", opts,
                   zeu    ? "Z'eu: no command token is placed."
                   : wtac ? "No command token is placed, even where yours already is - and none is taken back (this game uses Thunder's "
                            "Edge's Warfare)."
                          : "Costs 1 tactic token.",
                   true);
    if (sys == -2) return;

    // Warn before a pointless activation (nothing can move in, produce or land).
    if (!anyShipCanReach(G, p, sys) && !hasProductionIn(G, p, sys) && G.systems[sys].space[p].groundForces() == 0) {
        // (0.89.96, the tester) the words only: when the player's own Captain Mendosa (Twilight's Fall: Captain's Genome) could still
        // get a ship there after the activation, say so
        bool mendosa = false;
        if (G.fixes >= 49 && canUseAgent(p, "saar")) {
            const int top = maxShipMove(G);
            for (size_t s = 0; s < G.systems.size() && !mendosa; ++s) {
                if (int(s) == sys || G.systems[s].hasToken(p)) continue;
                for (int t : kShipIdx) {
                    if (!G.systems[s].space[p].n[t] || UnitType(t) == UnitType::Fighter) continue;
                    const int mv = moveValue(G, p, int(s), UnitType(t));
                    if ((mv > 0 || zeroMoveShip(G, p, UnitType(t))) && mv < top && shipReach(G, p, int(s), sys, UnitType(t), top - mv + moveBonusMax(G, p)).ok) mendosa = true;
                }
            }
        }
        // (0.90.03, owner 2026-11-30 "I can't move that unit ... on another planet in that tile") the words only: ground forces on a
        // planet here move only on a ship that moves in (LRR 95.1) - with none that can, they stay
        bool onPlanets = false;
        for (int16_t x : G.systems[sys].planets)
            if (G.planets[size_t(x)].units[size_t(p)].groundForces() > 0) onPlanets = true;
        int c = pick(p, Tag::ActivateConfirm, "None of your ships can reach " + sysName(sys) + ", and you can't produce there",
                     {{0, "Back", "Choose another system or action."},
                      {1, "Activate it anyway", zeu || wtac ? "No command token is placed; the system still counts as activated."
                                                             : "Spends a tactic token. The system stays activated until the status phase."}},
                     mendosa ? "Only with Captain Mendosa: after the activation, 1 ship can move as fast as the fastest ship on the board."
                     : onPlanets && G.fixes >= 54  // (fixes 54, R1: the ships here may fly out and back - here none can, or nothing to land on)
                         ? "Activating it would do nothing this turn: your ground forces on its planets can only go to another planet here "
                           "aboard a ship that moves in (rule 95.1) or one that flies out of here and back (rule 58.4e)."
                     : onPlanets
                         ? "Activating it would do nothing this turn: your ground forces on its planets can only go to another planet here "
                           "aboard a ship that moves in (rule 95.1) - your ships already here don't move."
                         : "Activating it would do nothing this turn.");
        if (c == 0) return;
    }

    // Players are reminded of what an activation costs them in deals (bots plan around it).
    if (pl.human) {
        std::string warn;
        for (const Promise& pr : G.promises)
            if (pr.state == kPromiseActive && pr.by == p && pr.kind == PromiseKind::AvoidSystem && pr.target == sys)
                warn += "You promised " + pn(pr.to) + " to stay out of " + sysName(sys) + ". ";
        for (int16_t n : pl.notesInPlay)
            if (noteType(n) == kNoteSupportThrone && hasUnits(G, noteOwner(n), sys))
                warn += pn(noteOwner(n)) + "'s Support for the Throne goes back (you lose 1 victory point). ";
            else if (G.fixes >= 31 && noteType(n) == kNoteAlliance && hasUnits(G, noteOwner(n), sys))  // (fixes 31: the card)
                warn += pn(noteOwner(n)) + "'s Alliance goes back (you lose their commander's ability). ";
        if (!warn.empty()) {
            int c = pick(p, Tag::ActivateConfirm, "Activate " + sysName(sys) + "?",
                         {{0, "Back", "Choose another system or action."}, {1, "Activate it anyway", warn}}, warn);
            if (c == 0) return;
        }
    }

    if (!artemirisToll(p, sys)) return;  // Keleres flagship: 2 influence
    // (0.82.0) the Keleres monument: the token from the card instead of the tactic pool
    if (!zeu && !wtac && !(monumentsOn() && !G.systems[sys].hasToken(p) && monCommandToken(p, sys, true))) pl.tactic = int8_t(pl.tactic - 1);
    ilNa_ = !wtac && G.systems[sys].hasToken(p);  // Il Na Viroset (Mahact commander): a system with your token
    if (!zeu && !wtac) G.systems[sys].tokens |= uint16_t(1u << p);
    G.activeSystem = int16_t(sys);
    if (!zeu && !wtac) zeuTE(p, sys);  // (fixes 27: Thunder's Edge's Z'eu - the token back, the system still activated)
    activated_ = true;
    lastActiveSystem_ = sys;
    awakened_.clear();
    G.fx = TacticalEffects();
    if (monumentsOn() && tfOn()) tfmTacticalStart(p, sys);  // (0.89.88) Caracas, The Starlit Redoubt
    // Betray a Friend: whose promissory notes were held at the start of this tactical action
    notesHeld_ = 0;
    // (fixes 31, the secret objectives' pass) "whose promissory note you had in your play area" - the notes face up there, not
    // those in hand (LRR 69.5 tells the two apart)
    if (G.fixes < 31)
        for (int16_t n : pl.notes)
            if (noteOwner(n) != p) notesHeld_ = uint8_t(notesHeld_ | (1u << noteOwner(n)));
    for (int16_t n : pl.notesInPlay) notesHeld_ = uint8_t(notesHeld_ | (1u << noteOwner(n)));
    {
        Event e;
        e.kind = EventKind::Activate;
        e.player = int8_t(p);
        e.system = int16_t(sys);
        e.hostile = enemyUnitsIn(G, p, sys);
        e.card = kActionTactical;
        e.text = pn(p) + " activates " + sysName(sys) + (e.hostile ? " - enemy forces are there!" : ".");
        E.emit(e);
    }
    supportForTheThroneCheck(p, sys);
    promiseActivate(p, sys);
    persActivate(p, sys);
    // (fixes 26, the Mahact review - owner 2026-11-12) Il Na Viroset: "If you do, return both command tokens to your
    // reinforcements and end your turn" - at once (the newer ruling: no "when / after you activate" or other abilities of
    // that turn once the second token is placed; end-of-turn abilities still happen). It used to come after the whole
    // tactical action (movement, combat, production)
    if (ilNa_ && G.fixes >= 26) {
        G.systems[size_t(sys)].tokens = uint16_t(G.systems[size_t(sys)].tokens & ~(1u << p));
        say(p, pn(p) + "'s command tokens in " + sysName(sys) + " return; the turn ends (Il Na Viroset).", sys);
        ilNa_ = false;
        turnEnded_ = true;
        if (G.modules & kModThundersEdge) malevolency(p);  // (the end of the action, as Minister of Peace)
        troAgent(p, sys);
        endTactical();
        return;
    }
    // (0.45.0, fixes 14 - the tester: Awaken looks at the sleepers there when the system is activated - not one a
    // Scanlink exploration puts there a moment later)
    activationSleepers_.clear();
    for (int16_t x : G.systems[size_t(sys)].planets)
        if (G.planets[size_t(x)].sleeper) activationSleepers_.push_back(x);
    // (fixes 34, owner 2026-11-19: "after placing a PDS, I am prompted with the choice of placing my flagship. The flagship
    // can't be placed right after I placed my PDS") Ouranos looks at the PDS there when the system is activated - not the
    // ones Awaken turns sleepers into a moment later (LRR 1.14: "after" = right after the activation it describes)
    activationPDS_.clear();
    for (int16_t x : G.systems[size_t(sys)].planets)
        if (G.planets[size_t(x)].units[p].count(UnitType::PDS)) activationPDS_.push_back(x);
    scanlink(p, sys);
    // (fixes 26, the Empyrean review - owner 2026-11-12) Void Tether: "WHEN you activate a system" - before the "after you
    // activate" cards and abilities (it came with the other breakthroughs, after them)
    if (G.fixes >= 26 && breakthroughIs(G, p, "empyrean")) voidTether(p, sys);
    // (fixes 26, the Argent review - owner 2026-11-13) Wing Transfer: "When you activate a system" - the same
    if (G.fixes >= 26) wingTransfer(p, sys);
    {
        WinCtx w;
        w.w = Win::AfterActivate;
        w.active = p;
        w.sys = sys;
        window(w);
    }
    eyeOfVogul(p, sys);      // Uncharted Space relic (0.33.0)
    if (brOn()) brActivated(p, sys);  // (0.84.0) Razalka Gris (Belkosea agent)
    if (brOn()) brCaledWindow(sys);  // (0.88.0, fixes 45) Caled (Belkosea superweapon) after the activation
    if (brOn()) pharActivated(p, sys);  // (0.85.0) Reality-Field Impactor (Pharad'n)
    if (brOn()) qhetActivated(p, sys);  // (0.87.0) Zhroth Khuvad (Qhet agent)
    if (brOn()) uydaiActivated(p, sys);  // (0.88.0) Navigation Relays, Londor II (Uydai)
    btActivated(p, sys);     // Imperator (Winnu breakthrough)
    if (monumentsOn()) monActivated(p, sys);  // (0.82.0) Revenance Circuit (Creuss): "After a player activates this system"
    if (G.modules & kModDiscordant) dsActivated(p, sys);  // Discordant Stars: Brood Pod, Minuteman, Titus Flavius, ...
    if (G.modules & kModThundersEdge) {  // Thunder's Edge factions (0.35.0)
        survivalInstinct(p, sys);  // Ral Nel
        eanautic(p, sys);          // Deepwrought mech
        incursion(p, sys);         // Crimson Rebellion: flip the breach
        nanoLink(p, sys);          // Nano-Link Permit
        myruVos(p, sys);           // Firmament agent: no space cannon against the moving ships
    } else if (tfOn() && G.fixes >= 46) {
        myruVos(p, sys);  // (0.89.88) Twilight's Fall's Mirror Genome (Myru Vos's words) without the Thunder's Edge module
    }
    tempestaWindow(p, sys);  // Thunder's Edge: Ionian Fuel Refinery (0.34.0)
    if (G.fixes >= 9) eresSiphons(p, sys);  // (0.44.5: before Minister of Peace)
    if (G.fixes >= 10) neuroglaive(p, sys);  // (0.44.6: so is Neuroglaive)
    if (G.fixes >= 12) magenActivation(sys);  // (0.44.8: so is the Codex Magen Defense Grid - before Minister of Peace)
    // Minister of Peace: its owner may end the active player's turn.
    int peace = lawOwner(G, "minister_peace");
    if (peace >= 0 && peace != p && !G.players[peace].eliminated && peaceQuiet_[peace] != G.round) {
        bool others = false;
        for (int q = 0; q < G.numPlayers; ++q)
            if (q != p && hasUnits(G, q, sys)) others = true;
        bool use = false;
        if (others) {
            const std::string q = "Discard Minister of Peace to end " + pn(p) + "'s turn?", ctx = pn(p) + " activated " + sysName(sys) + ".";
            if (G.players[peace].human) {  // 0.28.0 (owner): the Law's Order choice too
                const int c = pick(peace, Tag::LawAbility, q,
                                   {{1, "Yes", ""}, {0, "No", ""}, {3, "No, and don't ask again this round", "You'll be asked again next round."}},
                                   ctx);
                if (c == 3) peaceQuiet_[peace] = int16_t(G.round);
                use = c == 1;
            } else {
                use = yesNo(peace, Tag::LawAbility, q, ctx);
            }
        }
        if (use) {
            for (size_t i = 0; i < G.laws.size(); ++i)
                if (!std::strcmp(kAgendas[G.laws[i].agenda].key, "minister_peace")) {
                    discardLaw(int(i), "used");
                    break;
                }
            say(p, pn(p) + "'s turn ends (Minister of Peace).", sys);
            turnEnded_ = true;
            if (G.fixes >= 25 && (G.modules & kModThundersEdge)) malevolency(p);  // (owner's faction debug pass: the action still ends)
            if (G.fixes >= 25) troAgent(p, sys);                                  // (the same: T'ro)
            endTactical();
            return;
        }
    }
    // (0.81.0) Absol's Agendas: Articles of War (a token for this tactical action), Minister of Peace (ends the turn)
    if (absolActivated(p, sys)) {
        turnEnded_ = true;
        if (G.modules & kModThundersEdge) malevolency(p);
        troAgent(p, sys);
        endTactical();
        return;
    }
    if (G.fixes < 12) magenActivation(sys);
    // E-Res Siphons, Nullification Field, Spatial Conduit Cylinder
    if (afterActivation(p, sys)) {
        if (G.fixes >= 25 && (G.modules & kModThundersEdge)) malevolency(p);  // (the same, fixes 25)
        if (G.fixes >= 25) troAgent(p, sys);
        endTactical();
        return;
    }
    if (ceasefire(p, sys)) G.fx.noMoveIn = true;

    const int avPlanet = avernusPlanet();  // Stellar Genesis (Muaat breakthrough): a war sun may take Avernus along
    const int avSys = avPlanet >= 0 ? G.planets[size_t(avPlanet)].system : -1;
    const int avWs = avSys >= 0 ? G.systems[size_t(avSys)].space[size_t(p)].count(UnitType::WarSun) : 0;
    int unitsBefore = 0;  // (Call of the Void: did units move in?)
    for (int t = 0; t < kUnitTypes; ++t) unitsBefore += G.systems[size_t(sys)].space[size_t(p)].n[t];
    const int shipsBefore = G.systems[size_t(sys)].space[size_t(p)].ships();  // (Sh'val: did ships move in?)
    avernusThrough_ = false;
    movement(p, sys);
    if (G.events) {
        int unitsAfter = 0;
        for (int t = 0; t < kUnitTypes; ++t) unitsAfter += G.systems[size_t(sys)].space[size_t(p)].n[t];
        voidMoved(p, sys, unitsAfter > unitsBefore);
    }
    if (avSys >= 0) avernusCarry(p, sys, avSys, avWs);
    if (G.modules & kModThundersEdge) sundered(p, sys);  // the Crimson Rebellion's home destroys intruders
    // Sh'val, Harbinger: straight to the landing ("after you move ships into the active system" - fixes 25, Sardakk
    // review 2026-11-11: only when ships of theirs moved in)
    const bool shval = (G.fixes < 25 || G.systems[size_t(sys)].space[size_t(p)].ships() > shipsBefore) && shvalCheck(p, sys);
    if (!shval) {
        spaceCannonOffense(p, sys);
        std::vector<int> shipOwners = playersWithShips(G, sys);
        // (0.82.1) The Pelagion (Deepwrought, Monuments+): "Other players' ships in this system do not trigger space combat."
        pelagionNoCombat_ = hasShips(G, p, sys) && pelagionBlocks(p, sys) && (otherShipsIn(G, p, sys) || neutralShipsIn(G, sys));
        if (pelagionNoCombat_) {
            const int card = monumentIndex("deepwrought");
            for (int q = 0; q < G.numPlayers; ++q)
                if (q != p && monCardHas(G, q, "deepwrought") && monumentSystem(G, q) == sys) {
                    monEvent(q, card, "No space combat in " + sysName(sys) + ": " + monName(card) + " keeps the peace.", sys);
                    break;
                }
        }
        if (hasShips(G, p, sys) && !pelagionNoCombat_) {
            for (int q : shipOwners)
                if (q != p && hasShips(G, p, sys) && hasShips(G, q, sys)) spaceCombat(p, q, sys);
            if (hasShips(G, p, sys) && neutralShipsIn(G, sys)) spaceCombat(p, kNeutral, sys);  // Thunder's Edge
        }
        checkFloatingFactories(sys);
        stationControl(sys);  // Thunder's Edge: the only ships in the system take its space stations
    }
    invasion(p, sys);
    coalescence(p, sys);  // Titans: awakened Hel-Titans fight on their planets
    shval_ = false;
    pelagionNoCombat_ = false;
    if (monumentsOn()) monCheckpoint();  // (0.82.1) a Pelagion taken in the invasion: its space combats now
    if (fleetDeferSys_ >= 0) {  // 0.58.5: the combat and the invasion are over - now the fleet pool
        fleetDeferSys_ = -1;
        fleetDirty_ = true;
        fleetStateCheck();
    }
    checkFloatingFactories(sys);
    if (hasProductionIn(G, p, sys)) production(p, sys, productionCapacity(G, p, sys), false);
    for (int q = 0; q < G.numPlayers; ++q) removeExcessCapacity(q, sys);
    stationControl(sys);
    wingTransferEnd(p, sys);  // Wing Transfer (Argent breakthrough)
    miniaturizationEnd(p);    // Ral Nel: structures carried in space go onto planets
    if (monumentsOn()) monTacticalEnd(p, sys);  // (0.82.1) Sor Tek Linkhub (Ral Nel's monument): move a structure in a space area
    afterTactical(p, sys);
    if (G.modules & kModThundersEdge) malevolency(p);  // the Obsidian's note moves on
    endOfTacticalFactions(p, sys);  // T'ro
    endTactical();
    checkEliminations();
}

void Rules::endTactical() {
    absolAfterTactical(G.activePlayer, G.activeSystem);  // (0.81.0) Minister of Exploration (Absol); Articles of War's token ends
    if (fleetDeferSys_ >= 0) {  // (0.58.5: a turn that ended early - the check before the next question takes over)
        fleetDeferSys_ = -1;
        fleetDirty_ = true;
    }
    if (G.modules & kModDiscordant) dsEndTactical(G.activePlayer, G.activeSystem);  // Memory of Dusk, George Nobin
    if (brOn()) brEndTactical(G.activePlayer, G.activeSystem);                      // (0.83.0) Kapoko Vui's ships back to space
    if (brOn()) qhetEndTactical();  // (0.87.0) Zhroth Khuvad: the technology goes back
    if (coexistOn()) coexistCleanup();  // coexisting units left alone take the planet
    bool adj = G.fx.lostStarChart || G.fx.starA >= 0 || G.fx.tfEntangle;
    G.fx = TacticalEffects();
    if (adj) computeAdjacency(G);
    G.activeSystem = -1;
}

// (fixes 27, the Saar review - owner 2026-11-13) at the end of every turn: any floating factory that other players' ships reached
// in a way without its own check (Domna, Eye of Vogul, swaps...) - "If this unit is blockaded, it is destroyed"
void Rules::floatingSweep() {
    for (size_t s = 0; s < G.systems.size(); ++s) {
        bool any = false;
        for (int q = 0; q < G.numPlayers && !any; ++q) any = G.systems[s].space[size_t(q)].count(UnitType::SpaceDock) > 0;
        if (any) checkFloatingFactories(int(s));
    }
}

void Rules::checkFloatingFactories(int sys) {
    // LRR 79.4a: a Saar floating factory is destroyed when blockaded.
    for (int q = 0; q < G.numPlayers; ++q) {
        Force& f = G.systems[sys].space[q];
        if (!f.count(UnitType::SpaceDock) || hasShips(G, q, sys) || !otherShipsIn(G, q, sys)) continue;
        destroyUnits(q, UnitType::SpaceDock, f.count(UnitType::SpaceDock), sys, -1, -1, "blockaded");
    }
}

// ------------------------------------------------------------------ movement
void Rules::movement(int p, int sys) {
    // (fixes 28, the Kollecc review - owner 2026-11-16 10:27 "Allow shroud of lith to be offered if it's allowed by the card text") the
    // movement step happens even when nothing moves: "After movement, if the active system contains 1 or more of your non-fighter ships"
    auto nothingMoved = [&] {
        if ((G.modules & kModDiscordant) && G.fixes >= 28) ds4AfterMovement(p, sys);  // Shroud of Lith
        if (monumentsOn()) monAfterMovement(p, sys);  // (0.82.4) Shades' Den (Kollecc monument)
    };
    if (G.fx.noMoveIn) {
        say(p, pn(p) + " can't move units into " + sysName(sys) + " (Ceasefire).", sys);
        nothingMoved();
        return;
    }
    // Dominus Orb: purge it to move units out of systems with your command tokens.
    if (holdsRelic(p, "dominusorb")) {
        bool useful = false;
        for (size_t s = 0; s < G.systems.size() && !useful; ++s) {
            if (int(s) == sys || !G.systems[s].hasToken(p)) continue;
            for (int t : kShipIdx)
                if (G.systems[s].space[p].n[t] && shipReach(G, p, int(s), sys, UnitType(t), moveBonusMax(G, p)).ok) useful = true;
        }
        if (useful) {
            curRelic_ = findRelic("dominusorb");
            bool use = yesNo(p, Tag::RelicChoice, "Purge the Dominus Orb?",
                             "This movement, your units can also move out of systems that hold your command tokens.");
            curRelic_ = -1;
            if (use) {
                G.fx.dominusOrb = true;
                loseRelic(p, findRelic("dominusorb"), true);
            }
        }
    }
    if (!anyShipCanReach(G, p, sys)) {
        say(p, "No ships of " + pn(p) + " can reach " + sysName(sys) + " - no movement.", sys);
        nothingMoved();
        return;
    }

    Decision d;
    d.player = p;
    d.kind = DecisionKind::Move;
    d.tag = Tag::Movement;
    d.prompt = "Move ships into " + sysName(sys);
    d.context = "Ships can't leave systems that hold your command tokens. They can pick up units on the way.";
    if (G.fixes >= 54 && roundTripPickup(G, p, sys))  // (fixes 54, R1 - LRR 58.4e)
        d.context += " Ships already here can fly out and back to pick up units: set their route with Waypoints.";
    d.system = sys;
    const Game* gp = &G;
    // (0.43.0, fixes 2: a person may leave units without capacity behind - the move screen warns first)
    const bool strand = G.fixes >= 2 && G.players[p].human;
    d.validate = [gp, p, sys, strand](const Answer& a) { return checkMovePlan(*gp, p, sys, a.data, strand); };
    Answer a = E.ask(std::move(d));
    // (0.91.39, fixes 63, GitHub #28) the automatic routes as the plan check took them: a rift-free way with the +move, or - when
    // the +move falls short for the other ships - the old way (through the rift). Held for the move only (released below)
    std::unique_ptr<RiftOldWayScope> oldRoutes;
    if (movePlanOldRoutes(G, p, sys, a.data, strand)) oldRoutes.reset(new RiftOldWayScope());
    // Waypoints (0.56.0, owner): the routes the player chose - the units part is moved as before
    const std::map<int, std::vector<int>> routes = moveRoutes(a.data);
    if (!routes.empty()) a.data = moveUnitsOnly(a.data);
    if (a.data.empty()) {
        say(p, pn(p) + " moves nothing into " + sysName(sys) + ".", sys);
        nothingMoved();
        return;
    }

    // (0.46.1: the fleet pool is checked when the move ends - not by the check before each question)
    struct Hold {
        int& n;
        explicit Hold(int& x) : n(x) { ++n; }
        ~Hold() { --n; }
    };
    auto hold = std::make_unique<Hold>(fleetHold_);
    Force moved;
    Force movedIn;  // (fixes 54, R1) without the ships that flew out of here and back - the feed's words
    bool trip = false;
    std::vector<int16_t> origins;
    int nightbloomFrom = -1;  // (0.89.1) Nightbloom (Il Sai Lakoe's flagship): where it started
    if (tfOn() && tfKingIs(G, p, "greentf"))
        for (size_t s0 = 0; s0 < G.systems.size(); ++s0)
            if (int(s0) != sys && G.systems[s0].space[size_t(p)].count(UnitType::Flagship)) nightbloomFrom = int(s0);
    // Ships that must roll for gravity rifts: (unit type, count, dice per ship).
    struct RiftShip {
        int type, count, rolls;
    };
    std::vector<RiftShip> riftShips;
    bool stormUsed = false;
    int wormholeCarriers = 0;  // ships with capacity that came through a wormhole (Sai Seravus)
    std::vector<std::pair<int, int>> weird;  // Weird Wormholes (galactic event): ships (type, count) that used a wormhole
    const int topMove = G.fx.mendosa ? maxShipMove(G) : 0;
    // Hil Colish (fixes 24, the card: "may move before or after your other ships"): when some ships get here only
    // through its delta wormhole in the active system, it moves first (its gravity rift roll too - lost there, its
    // wormhole goes with it and the ships that needed it stay where they are)
    const int colishO = colishOrigin(G, p);
    size_t colishIdx = a.data.size();
    bool colishFirst = false;
    if (colishO >= 0 && colishO != sys) {
        for (size_t i = 0; i + 3 < a.data.size(); i += 4)
            if (a.data[i] == colishO && a.data[i + 1] < 0 && a.data[i + 2] == int(UnitType::Flagship) && a.data[i + 3] > 0) colishIdx = i;
        if (colishIdx < a.data.size())
            for (size_t i = 0; i + 3 < a.data.size() && !colishFirst; i += 4) {
                if (i == colishIdx || a.data[i + 1] >= 0 || !movesAsShip(G, p, UnitType(a.data[i + 2]))) continue;
                const auto rt = routes.find(a.data[i]);
                const Reach rr = rt == routes.end() ? shipReach(G, p, a.data[i], sys, UnitType(a.data[i + 2]), moveBonusMax(G, p))
                                                    : shipReachVia(G, p, a.data[i], rt->second, sys, UnitType(a.data[i + 2]), moveBonusMax(G, p));
                if (rr.ok && rr.colish && UnitType(a.data[i + 2]) != UnitType::Fighter) colishFirst = true;
            }
    }
    std::vector<size_t> order;
    if (colishFirst) order.push_back(colishIdx);
    for (size_t i = 0; i + 3 < a.data.size(); i += 4)
        if (!(colishFirst && i == colishIdx)) order.push_back(i);
    std::set<int> stayFrom;  // origins whose ships can't go after all (Hil Colish lost on the way)
    std::vector<Event::Flight> flights;  // (0.91.7) the map's flying fleets: one leg per system left (display only)
    std::set<int> routed;
    auto flightOf = [&](int from) -> Event::Flight& {
        for (Event::Flight& f : flights)
            if (f.from == from) return f;
        flights.push_back(Event::Flight{});
        flights.back().from = int16_t(from);
        flights.back().to = int16_t(sys);
        return flights.back();
    };
    for (size_t oi = 0; oi < order.size(); ++oi) {
        const size_t i = order[oi];
        int from = a.data[i], loc = a.data[i + 1], t = a.data[i + 2], k = a.data[i + 3];
        if (stayFrom.count(from)) continue;
        UnitType ut = UnitType(t);
        Reach r;
        if (movesAsShip(G, p, ut) && loc < 0) {
            const auto rt = routes.find(from);
            const std::vector<int> none;
            const std::vector<int>& via = rt == routes.end() ? none : rt->second;  // (empty: the automatic route)
            // (fixes 26, the Muaat review - owner 2026-11-12) Stellar Genesis: "out of or THROUGH Avernus's system" - the
            // chosen route goes through it, or (an automatic route) one through it was open to that war sun
            if (ut == UnitType::WarSun && G.fixes >= 26 && breakthroughIs(G, p, "muaat") && avernusPlanet() >= 0) {
                const int avs = G.planets[size_t(avernusPlanet())].system;
                if (avs >= 0 && avs != from && avs != sys &&
                    (std::find(via.begin(), via.end(), avs) != via.end() ||
                     (via.empty() && shipReachVia(G, p, from, std::vector<int>{avs}, sys, ut, moveBonusMax(G, p)).ok)))
                    avernusThrough_ = true;
            }
            r = shipReachVia(G, p, from, via, sys, ut, moveBonusMax(G, p));
            if (!r.ok && topMove > 0 && ut != UnitType::Fighter)  // Captain Mendosa
                r = shipReachVia(G, p, from, via, sys, ut, std::max(0, topMove - moveValue(G, p, from, ut)) + moveBonusMax(G, p));
            if (r.ok && r.viaWormhole && unitDef(G, p, ut).capacity > 0) wormholeCarriers += k;
            if (r.ok && r.viaWormhole && eventOn(G, kEvWormholes)) weird.push_back({t, k});  // Weird Wormholes
            if (r.ok && r.viaWormhole) absolViaWormhole_ = true;  // (0.81.0) Wormhole Reconstruction (Absol)
        }
        const int eyeShips = G.fixes >= 66 && loc < 0 && from != sys ? vogulShips(G, p, from, ut) : 0;  // (before they leave)
        if (from != sys) {  // (0.91.7) the leg's way: the route chosen in Waypoint Mode, else the one the move rules took
            Event::Flight& fl = flightOf(from);
            fl.units.add(ut, k);
            if (r.ok && ut != UnitType::Fighter && !routed.count(from)) {
                routed.insert(from);
                const auto rt = routes.find(from);
                if (rt != routes.end())
                    for (int st : rt->second) fl.via.push_back(int16_t(st));
                else if (!r.vogul && !r.colish)
                    fl.via = flightStops(G, p, from, sys, ut, r.viaRift);
            }
        }
        Force& src = loc >= 0 ? G.planets[loc].units[p] : G.systems[from].space[p];
        int undamaged = src.n[t] - src.dmg[t];
        int movedDamaged = std::max(0, k - undamaged);
        const int movedGalv = std::min<int>(k, src.galv[t]);  // (Last Bastion: galvanized units move first)
        src.galv[t] = uint8_t(src.galv[t] - movedGalv);
        src.remove(ut, k, false);
        Force& dst = G.systems[sys].space[p];
        dst.add(ut, k);
        dst.dmg[t] = uint8_t(dst.dmg[t] + movedDamaged);
        dst.galv[t] = uint8_t(dst.galv[t] + movedGalv);
        moved.add(ut, k);
        if (from == sys && loc < 0) trip = true;
        else movedIn.add(ut, k);
        if (std::find(origins.begin(), origins.end(), from) == origins.end()) origins.push_back(int16_t(from));
        // Transported units don't roll (LRR 41.2a); carried fighters have r.ok == false.
        const bool colishNow = colishFirst && i == colishIdx;
        // (fixes 66, GitHub #43) the ships the Eye of Vogul brings don't cross a rift; the others of that kind may have to
        int rolling = k;
        if (r.ok && G.fixes >= 66 && loc < 0 && (r.vogul || r.viaRift) && eyeShips > 0) {
            const int eye = std::min(k, eyeShips);
            rolling = k - eye;
            if (rolling > 0 && r.vogul) r = shipReachNoVogul(G, p, from, sys, ut, moveBonusMax(G, p));
            if (rolling == 0) r.viaRift = false;
        }
        if (r.ok && r.viaRift && !colishNow) riftShips.push_back({t, rolling, r.riftRolls});
        if (r.ok && r.viaStorm) stormUsed = true;
        if (colishNow) {
            say(p, pn(p) + "'s Hil Colish moves first: its delta wormhole opens in " + sysName(sys) + ".", sys);
            if (r.ok && r.viaRift && !G.fx.crucible) {  // its own roll, now
                RollResult res;
                bool lost = false;
                for (int roll = 0; roll < r.riftRolls && !lost; ++roll) {
                    const int v = E.rng().d10();
                    res.dice.push_back(int8_t(v));
                    res.need.push_back(4);
                    if (v <= 3) lost = true;
                }
                reportRoll(p, sys, "Gravity rift (Hil Colish, 1-3 is lost)", res, true);
                if (lost) {
                    const bool was = removing_;
                    removing_ = true;
                    destroyUnits(p, UnitType::Flagship, 1, sys, -1, -1, "gravity rift");
                    removing_ = was;
                }
            }
            computeAdjacency(G);  // (its delta wormhole is in the active system now - or gone with it)
            // the other ships that can't get here now stay where they are, with what they would have carried
            for (size_t oj = oi + 1; oj < order.size(); ++oj) {
                const size_t j = order[oj];
                if (a.data[j + 1] >= 0 || !movesAsShip(G, p, UnitType(a.data[j + 2])) || UnitType(a.data[j + 2]) == UnitType::Fighter) continue;
                const auto rt = routes.find(a.data[j]);
                const Reach now = rt == routes.end() ? shipReach(G, p, a.data[j], sys, UnitType(a.data[j + 2]), moveBonusMax(G, p))
                                                     : shipReachVia(G, p, a.data[j], rt->second, sys, UnitType(a.data[j + 2]), moveBonusMax(G, p));
                if (!now.ok && !stayFrom.count(a.data[j])) {
                    stayFrom.insert(a.data[j]);
                    say(p, "Without Hil Colish's wormhole, the ships in " + sysName(a.data[j]) + " can't reach " + sysName(sys) + " - they stay.", sys);
                }
            }
        }
    }
    {
        Event e;
        e.kind = EventKind::Move;
        e.player = int8_t(p);
        e.system = int16_t(sys);
        e.from = origins;
        e.from.erase(std::remove(e.from.begin(), e.from.end(), int16_t(sys)), e.from.end());  // (fixes 54: ships out and back - no arrow)
        e.flights = flights;
        e.text = pn(p) + " moves " + unitList(moved, &G, p) + " into " + sysName(sys) + ".";
        if (trip)  // (fixes 54, R1 - only games where ships flew out of the active system and back)
            e.text = movedIn.empty() ? pn(p) + "'s ships in " + sysName(sys) + " fly out and back."
                                     : pn(p) + " moves " + unitList(movedIn, &G, p) + " into " + sysName(sys) + ".";
        E.emit(e);
    }
    for (const auto& rt : routes) {  // (only games where someone used Waypoint Mode have these lines)
        std::string via;
        for (int st : rt.second) via += (via.empty() ? "" : ", ") + sysName(st);
        if (rt.first == sys)  // (fixes 54, R1 - LRR 58.4e)
            say(p, "The ships in " + sysName(sys) + " flew out through " + via + " and back.", sys);
        else
            say(p, "The ships from " + sysName(rt.first) + " took the route through " + via + ".", sys);
    }
    oldRoutes.reset();  // (fixes 63)
    persMoveNear(p, sys);
    if (G.fx.crucible) riftShips.clear();  // Crucible: no gravity rift rolls this movement
    // (fixes 28, the Myko-Mentori review) with the Myko-Mentori in the game a gravity rift roll is "a die" for their Omen dice
    // (Divination, Lactarius Indigo - before the roll) and for Gift of Insight (after it): all of a ship's rolls are rolled at once
    // (it is lost if any of them is 1-3), so a die can be chosen before and rolled again after
    const bool omens = G.fixes >= 28 && (G.modules & kModDiscordant) && playerOfFaction(G, "mykomentori") >= 0;
    for (const RiftShip& rs : riftShips) {
        RollResult res;
        int lost = 0;
        if (omens) {
            for (int i = 0; i < rs.count * rs.rolls; ++i) {
                res.dice.push_back(int8_t(E.rng().d10()));
                res.need.push_back(4);
                res.unit.push_back(int8_t(rs.type));
            }
            dsOmen(p, RollKind::Rift, res, "gravity rift");
            recount(res);
            dsAfterRoll(p, RollKind::Rift, res);
            for (int i = 0; i < rs.count; ++i) {
                bool gone = false;
                for (int roll = 0; roll < rs.rolls; ++roll) gone = gone || res.dice[size_t(i * rs.rolls + roll)] <= 3;
                lost += gone ? 1 : 0;
            }
        }
        for (int i = 0; i < rs.count && !omens; ++i) {
            for (int roll = 0; roll < rs.rolls; ++roll) {
                int v = E.rng().d10();
                res.dice.push_back(int8_t(v));
                res.need.push_back(4);
                if (v <= 3) {
                    ++lost;
                    break;
                }
            }
        }
        reportRoll(p, sys, std::string("Gravity rift (") + unitTypeName(UnitType(rs.type), true) + ", 1-3 is lost)", res, true);
        // (fixes 24, owner's faction debug pass: LRR 41.2 - a ship lost to a gravity rift is REMOVED from the board, not
        // destroyed: nothing that answers to a destroyed unit fires - Subatomic Splicer, Van Hauge, Devour / The Terror
        // Between, Age of Fighters, Crash Landing, the Bastion's galvanized units...)
        if (lost) {
            const bool was = removing_;
            if (G.fixes >= 24) removing_ = true;
            destroyUnits(p, UnitType(rs.type), lost, sys, -1, -1, "gravity rift");
            removing_ = was;
        }
    }
    if (!weird.empty()) weirdWormholes(p, sys, weird);
    // 0.58.5 (fixes 22 only): ships beyond the fleet pool that moved in stayed for a combat here and the invasion after
    // it. 0.58.51 (fixes 23, owner: "resume checks on the fleet pool even before combat ... (LRR 37.3)"): the extra
    // always go right after the move (removeExcessCapacity just below) - the move itself stays allowed.
    if (G.fixes == 22 && combatAhead(G, p, sys)) fleetDeferSys_ = sys;
    hold.reset();
    removeExcessCapacity(p, sys);
    // 0.43.0: what a person left behind without capacity (they were warned) - 0.45.0 (fixes 14): anyone's, at once
    if (G.fixes >= 2 && (G.players[p].human || G.fixes >= 14))
        for (int16_t o : origins)
            if (o != sys) removeExcessCapacity(p, o);
    turnSystemsMoved_++;
    // Ion Storm: flips at the end of the move if any ship's route used its
    // wormhole - into, out of, or through the storm system (owner, RULES-CHECK 0.5.0 #2).
    if (stormUsed) ionStormUsed(G.ionStorm);
    checkNexus(sys);
    // Maximus (Dih-Mohn flagship, 0.43.0 D64): its production comes right after the move, before anything else
    if ((G.modules & kModDiscordant) && !moved.empty() && G.fixes >= 2) ds3AfterMovement(p, sys, moved.count(UnitType::Flagship) > 0);
    // (fixes 59, GitHub #9: "Experimental Battlestation ... should happen after ships are actually committed") the moment "after
    // the active player moves ships into the active system" - only when ships did (ground forces lifted inside it don't count),
    // and the question says who moved what
    bool shipsMovedIn = false;
    for (int t : kShipIdx) shipsMovedIn = shipsMovedIn || moved.n[t] > 0;
    if (hasShips(G, p, sys) && (G.fixes < 59 || shipsMovedIn)) {
        WinCtx w;
        w.w = Win::AfterMove;
        w.active = p;
        w.sys = sys;
        if (G.fixes >= 59)
            w.note = pn(p) + " has moved " + unitList(moved, &G, p) + " into " + sysName(sys) + " - the movement is done.";
        window(w);
    }
    if (absolViaWormhole_) absolMovedThrough(p);  // (0.81.0) Wormhole Reconstruction (Absol): a commodity for its token holders
    absolViaWormhole_ = false;
    afterMoveFactions(p, sys);  // Stymie, Foresight
    if (nightbloomFrom >= 0 && moved.count(UnitType::Flagship) > 0 && G.systems[size_t(nightbloomFrom)].space[size_t(p)].count(UnitType::Flagship) == 0)
        tfNightbloom(p, nightbloomFrom, sys);
    afterMove3(p, sys, wormholeCarriers, moved.count(UnitType::WarSun) > 0);  // Sai Seravus, Ba'al, Acamar, Xuange, Voidwatch
    if ((G.modules & kModDiscordant) && !moved.empty()) dsAfterMovement(p, sys, moved.count(UnitType::Destroyer) > 0, &moved);  // Cataclysm, Daedalon
    if ((G.modules & kModDiscordant) && !moved.empty() && G.fixes < 2) ds3AfterMovement(p, sys, moved.count(UnitType::Flagship) > 0);  // Maximus
    if ((G.modules & kModDiscordant) && !moved.empty()) ds4AfterMovement(p, sys);  // Shroud of Lith (fixes 28: any player's movement)
    if ((G.modules & kModDiscordant) && !moved.empty()) ds5AfterMovement(p, sys);  // the Lady moves, Sal Sparrow
    if ((G.modules & kModDiscordant) && !moved.empty()) ds7AfterMovement(p, sys, moved.count(UnitType::Infantry));  // the Ghoti home moves, Assault Machina
    if (monumentsOn()) monAfterMovement(p, sys);  // (0.82.4) Shades' Den (Kollecc monument)
    if (brOn()) brAfterMovement(p, sys);         // (0.83.0) Modular Designs (Atokera)
    if (brOn()) brCaledWindow(sys);              // (0.88.0, fixes 45) Caled after movement, before space cannon and combat
    capturedBlockade();  // LRR 17.2c
}

// ------------------------------------------------------------------ space cannon offense
// Graviton Laser System (0.44.5): asked before a space cannon shot at the target's ships (the AI sees the target and
// the system)
bool Rules::askGraviton(int q, int target, int sys) {
    if (q < 0 || q >= G.numPlayers || !techReady(q, "gls")) return false;
    const int prevFor = curFor_, prevValue = curValue_;
    if (G.fixes >= 9) {
        curFor_ = target;
        curValue_ = sys;
    }
    const bool yes = yesNo(q, Tag::UseTech, "Exhaust Graviton Laser System?",
                           "Hits from this shot must be assigned to non-fighter ships if possible.");
    curFor_ = prevFor;
    curValue_ = prevValue;
    if (yes) exhaustTech(q, "gls");
    return yes;
}

// space cannon hits on ships; with Graviton Laser System the non-fighter ships take what they can first, the rest
// still goes to the fighters ("if able" - 0.44.5)
void Rules::cannonHits(int target, int sys, int hits, int mask, bool gls, const std::string& why, int q) {
    const int noFighters = mask & ~(1 << int(UnitType::Fighter));
    if (gls && G.systems[size_t(sys)].space[size_t(target)].nonFighterShips() > 0) {
        const int first = std::min(hits, maxAbsorbableHits(G, target, sys, -1, noFighters));
        if (first > 0) assignHits(target, sys, -1, first, noFighters, why, q);
        hits -= first;
    }
    if (hits > 0) assignHits(target, sys, -1, hits, mask, why, q);
}

// Antimass Deflectors: -1 on other players' space cannon rolls against the owner's units (0.44.5: every source)
int Rules::antimass(int q, int target) const {
    return target >= 0 && target < G.numPlayers && target != q && owns(target, "amd") ? 1 : 0;
}

// q's space cannon in the space cannon offense step of p's tactical action in sys (empty: q can't fire). Shared by the
// step itself and Myru Vos's "would it matter" check (fixes 25).
CannonGuns Rules::cannonGuns(int q, int p, int sys) const {
    CannonGuns out;
    const SystemState& s = G.systems[sys];
    if (scarAt(G, sys) && !ignoresScars(G, q)) return out;  // (0.44.4: the Nivyn ignore it)
    {
        // q's space cannon units: in the system, or deep-space cannon next door
        Force& guns = out.guns;
        RollMods& galvDice = out.galv;  // Galvanize (Thunder's Edge): galvanized units roll 1 more die for unit abilities
        // (fixes 28, the Mirveda review) Assault Machina: "You may use the SPACE CANNON of 1 of your units against units that are
        // adjacent to that unit's system" - one unit from next door (the best gun), not all of them
        int machinaType = -1;
        auto collect = [&](const Force& f, bool adjacentOnly) {
            for (int t = 0; t < kUnitTypes; ++t) {
                if (!f.n[t]) continue;
                const UnitDef& u = unitDef(G, q, UnitType(t));
                if (u.cannon <= 0) continue;
                // Assault Machina (Mirveda commander, Discordant Stars): their space cannon reaches the next systems too
                const bool machina = (G.modules & kModDiscordant) && q < G.numPlayers && commanderUsable(G, q, "mirveda");
                if (adjacentOnly && !u.deepCannon && machina && G.fixes >= 28) {
                    const UnitDef* best = machinaType >= 0 ? &unitDef(G, q, UnitType(machinaType)) : nullptr;
                    if (!best || u.cannon < best->cannon || (u.cannon == best->cannon && u.cannonDice > best->cannonDice)) machinaType = t;
                    continue;
                }
                if (adjacentOnly && !u.deepCannon && !machina) continue;
                guns.add(UnitType(t), f.n[t]);
                galvDice.extraDice[t] += std::min(f.galv[t], f.n[t]);
            }
        };
        // structures carried in a space area (Ral Nel, Miniaturization) do nothing - but each Linkship there may fire
        // one of their space cannons (Linkship II: all of them the same one)
        auto collectSpace = [&](const Force& f, bool adjacentOnly) {
            Force ships = f;
            ships.n[int(UnitType::SpaceDock)] = 0;
            if (q >= G.numPlayers || !unitDef(G, q, UnitType::PDS).spaceOnly) ships.n[int(UnitType::PDS)] = 0;  // (Gauss Cannons fire from space)
            collect(ships, adjacentOnly);
            const int pds = f.n[int(UnitType::PDS)], dd = f.n[int(UnitType::Destroyer)];
            if (!pds || !dd || q >= G.numPlayers || !fac(q, "ralnel")) return;
            const UnitDef& u = unitDef(G, q, UnitType::PDS);
            if (u.cannon <= 0 || (adjacentOnly && !u.deepCannon)) return;
            guns.add(UnitType::PDS, owns(q, "linkship2") ? dd : std::min(dd, pds));
        };
        if (!quietusAt(G, q, sys)) {  // (the Quietus: no unit abilities)
            collectSpace(s.space[q], false);
            for (int16_t pl : s.planets) collect(G.planets[pl].units[q], false);
        }
        std::vector<int16_t> near(s.adj.begin(), s.adj.end());
        // (0.89.0) Trine (Twilight's Fall): their units up to 2 systems away fire (all their space cannon, not only deep space cannon)
        if (q < G.numPlayers && ((tfTrine_ >> q) & 1)) {
            std::vector<int16_t> far;
            for (int16_t a : s.adj)
                for (int16_t b : G.systems[size_t(a)].adj)
                    if (b != sys && std::find(s.adj.begin(), s.adj.end(), b) == s.adj.end() && std::find(far.begin(), far.end(), b) == far.end())
                        far.push_back(b);
            for (int16_t a : std::vector<int16_t>(s.adj.begin(), s.adj.end()))
                far.push_back(a);
            for (int16_t a : far) {
                if ((scarAt(G, a) && !ignoresScars(G, q)) || quietusAt(G, q, a)) continue;
                collectSpace(G.systems[size_t(a)].space[size_t(q)], false);
                for (int16_t pl : G.systems[size_t(a)].planets) collect(G.planets[size_t(pl)].units[size_t(q)], false);
            }
            near.clear();
        }
        if (G.fixes >= 24 && qeWormholes(G, sys) && q < G.numPlayers && facAb(G, q, "ghost", tfa::QuantumEntanglement))  // Quantum Entanglement
            for (size_t a = 0; a < G.systems.size(); ++a)
                if (qeLinked(G, q, sys, int(a)) && std::find(near.begin(), near.end(), int16_t(a)) == near.end()) near.push_back(int16_t(a));
        if (brOn() && G.fx.londor == q && q == G.activePlayer && sys == G.activeSystem)  // (0.88.0) Londor II: every system with their units
            for (size_t a = 0; a < G.systems.size(); ++a)
                if (int(a) != sys && hasUnits(G, q, int(a)) && std::find(near.begin(), near.end(), int16_t(a)) == near.end()) near.push_back(int16_t(a));
        if (G.fixes >= 24 && G.fx.taivra && sys == G.activeSystem)  // Emissary Taivra: every system with a wormhole is adjacent
            for (size_t a = 0; a < G.systems.size(); ++a)
                if (int(a) != sys && wormholesOf(G, int(a)) && std::find(near.begin(), near.end(), int16_t(a)) == near.end()) near.push_back(int16_t(a));
        for (int16_t a : near) {
            if ((scarAt(G, a) && !ignoresScars(G, q)) || quietusAt(G, q, a)) continue;  // (nor from inside one)
            // (fixes 26, the Empyrean review - owner 2026-11-12) Void Tether: other players don't treat a tethered border's
            // systems as adjacent - no deep space cannon across it unless the Empyrean allow it
            if (G.fixes >= 26 && q < G.numPlayers && tethered(G, q, sys, a)) continue;
            collectSpace(G.systems[a].space[q], true);
            for (int16_t pl : G.systems[a].planets) collect(G.planets[pl].units[q], true);
        }
        if (machinaType >= 0) guns.add(UnitType(machinaType), 1);  // (fixes 28: Assault Machina's one unit)
        // (0.83.0) Kohi / Modular Designs (Atokera): Space Cannon their units in this system gained
        if (brOn() && q < G.numPlayers && !quietusAt(G, q, sys)) {
            out.br = brExtraDice(q, sys, -1, RollKind::Cannon);
            for (int16_t pl : s.planets)
                for (const auto& x : brExtraDice(q, sys, pl, RollKind::Cannon)) out.br.push_back(x);
        }
        out.ul = ulCannonDice(q, sys);  // Ul the Progenitor on Elysium
        const bool dsOn = (G.modules & kModDiscordant) != 0;
        if (dsOn) dsCannonLimit(q, p, guns);                       // Starfall Gunnery: one unit when it's not their action
        out.starfall = dsOn ? dsCannonDice(q, p, sys) : 0;  // Starfall Gunnery: their ships' Space Cannon 8
        // Dhonraz Installations (Gledge breakthrough): their stations here have Space Cannon 5
        if (dsOn && q < G.numPlayers && breakthroughIs(G, q, "gledge"))
            for (int16_t pl : s.planets)
                if (G.planets[size_t(pl)].owner == q && stationFor(G, q, pl)) ++out.dhonraz;
    }
    return out;
}

void Rules::spaceCannonOffense(int p, int sys) {
    const SystemState& s = G.systems[sys];
    if (scarAt(G, sys) && G.fixes < 8) return;  // Thunder's Edge: no space cannon against ships inside an entropic scar
    if (tfOn()) tfCannonStep(p, sys);  // (0.89.0) Trine
    struct TrineReset {
        uint8_t& t;
        ~TrineReset() { t = 0; }
    } trineReset{tfTrine_};
    for (int q : clockwiseFrom(G, p)) {
        if (G.fixes >= 26 && q < G.numPlayers) tetherCannonAllow(q, p, sys);  // (the Empyrean review) "... unless you allow it"
        CannonGuns cg = cannonGuns(q, p, sys);
        if (cg.empty()) continue;
        Force& guns = cg.guns;
        RollMods& galvDice = cg.galv;
        const int ul = cg.ul, starfall = cg.starfall, dhonraz = cg.dhonraz;
        const bool dsOn = (G.modules & kModDiscordant) != 0;
        // targets (LRR 77.5): others must shoot the active player; the active player picks a target.
        // Quetzecoatl (Argent flagship): no space cannon against the Argent ships in its system
        int target = -1;
        if (q == p) {
            std::vector<Option> opts;
            for (int r : playersWithShips(G, sys))
                if (r != p && !(flagshipAbility(G, r, "argent") && flagshipIn(G, r, sys)))
                    opts.push_back({r, pn(r), std::to_string(G.systems[sys].space[r].ships()) + " ships"});
            if (opts.empty()) continue;
            target = opts.size() == 1 ? opts[0].id
                                      : pick(p, Tag::CannonTarget, "Fire space cannon at whose ships?", opts);
        } else if (hasShips(G, p, sys) && !(flagshipAbility(G, p, "argent") && flagshipIn(G, p, sys))) {
            target = p;
        }
        if (target < 0) continue;
        if (target == p && q != p && G.fx.solarFlare) continue;  // Solar Flare
        if (!yesNo(q, Tag::SpaceCannonFire, "Fire space cannon at " + pn(target) + "'s ships in " + sysName(sys) + "?",
                   "Space cannon offense."))
            continue;
        bool gls = askGraviton(q, target, sys);
        if (!gls && tfOn()) gls = tfConverge(q, target, sys, false);  // (0.89.0) Converge: as Graviton Laser System
        // (0.89.0) Justicer Rail: "Hits produced by this unit must be assigned to non-fighter ships if able."
        if (!gls && tfOn() && q < G.numPlayers && tfHasUp(G, q, tfu::JusticerRail) && guns.n[int(UnitType::PDS)] > 0) gls = true;
        if (dsOn) wraegRoll29(q, target, sys, guns, RollKind::Cannon, &galvDice);  // (fixes 29: Suldhan Wraeg, Nivyn agent)
        int mod = owns(target, "amd") ? -1 : 0;
        mod += classifiedWeapons(q, sys, guns.total());  // Uncharted Space (0.33.0)
        mod += assail(q, target);                         // Assail (Thunder's Edge)
        if (dsOn) mod += dsAbilityMod(q);                 // Issac of Sinci, Omniscience Field
        RollResult r = rollUnits(q, guns, RollKind::Cannon, mod, abilityDice(q, sys), 0, &galvDice);
        if (ul) addDice(r, ul, 5 - mod);
        if (starfall) addDice(r, starfall, 8 - mod);
        if (dhonraz) addDice(r, dhonraz, 5 - mod);
        for (const auto& x : cg.br) addDice(r, x.first, x.second - mod);  // (0.83.0) Kohi, Modular Designs
        reportRoll(q, sys, "Space cannon at " + pn(target), r);
        afterUnitRoll(q, target, sys, r, "space cannon");
        // Halberd (Kolume flagship): their space cannon hits here can't be cancelled; the Rook's hits only on fighters
        // Aurora Research Base (Veldyr breakthrough, 0.43.0): their ability hits in a nebula can't be cancelled either
        const bool halberd = (dsOn && q < G.numPlayers && flagshipAbility(G, q, "kolume") && flagshipIn(G, q, sys)) ||
                             (dsOn && q < G.numPlayers && dsbtOn(q, "veldyr") && (anomaliesFor(G, q, sys) & kNebula));
        // (fixes 31, the secret objectives' pass) Turn Their Fleets to Dust as printed (games without the Codex): "Use SPACE CANNON
        // to destroy the last of a player's ships in a system" - fighters are ships; counted right after the space cannon's hits,
        // before ships over capacity go (Living Rules FAQ: a carrier destroyed and its fighters removed doesn't fulfil it)
        const bool ttfdPrinted = G.fixes >= 31 && !codexOn(G);
        const int shipsBefore = G.systems[sys].space[target].ships();
        auto ttfdPrintedCheck = [&]() {
            if (ttfdPrinted && shipsBefore > 0 && G.systems[sys].space[target].ships() == 0) actionSecret(q, "ttfd");
        };
        int rookHits = 0;
        if (dsOn && q < G.numPlayers && fac(q, "kolume") && mechAbilities(G))
            for (size_t i = 0; i < r.dice.size() && i < r.unit.size(); ++i)
                if (r.unit[i] == int(UnitType::Mech) && r.dice[i] >= r.need[i]) ++rookHits;
        if (rookHits > 0) {
            rookHits = std::min(rookHits, r.hits);
            r.hits -= rookHits;
            const int ff = std::min(rookHits, G.systems[sys].space[target].count(UnitType::Fighter));
            if (ff > 0) destroyUnits(target, UnitType::Fighter, ff, sys, -1, q, "the Rook's space cannon");
        }
        // (0.82.2) Perdition Array (Veldyr monument): the hits their units in its system rolled can't be canceled
        const int locked = monumentsOn() ? perditionHits(q, sys, r) : 0;
        if (locked > 0) monEvent(q, monumentIndex("veldyr"), std::to_string(locked) + (locked == 1 ? " hit" : " hits") + " can't be canceled (" +
                                                                    monName(monumentIndex("veldyr")) + ").", sys);
        if (r.hits > locked && !classified_ && !halberd) {
            WinCtx w;
            w.w = Win::BeforeCannonHits;
            w.a = target;
            w.b = q;
            w.sys = sys;
            w.value = r.hits - locked;
            if (cardHas(window(w), "mjets")) {
                const int c = std::min(r.hits - locked, eventOn(G, kEvWild) ? r.hits : 1);  // Wild, Wild Galaxy: every hit
                r.hits -= c;
                say(target, pn(target) + " cancels " + std::to_string(c) + " hit" + (c > 1 ? "s" : "") + ".", sys);
            }
        }
        if (r.hits <= 0) {
            ttfdPrintedCheck();  // (the Rook's hits alone)
            continue;
        }
        int nonFightersBefore = G.systems[sys].space[target].nonFighterShips();
        int mask = 0;
        for (int t : kShipIdx) mask |= 1 << t;
        if (gls && nonFightersBefore > 0) mask &= ~(1 << int(UnitType::Fighter));
        // Eclipse (Vaylerian mech, Discordant Stars): during their tactical action one of their ships here is out of reach
        if ((G.modules & kModDiscordant) && target == p && fac(p, "vaylerian") && mechAbilities(G)) {
            bool mech = G.systems[sys].space[p].count(UnitType::Mech) > 0;
            for (int16_t x : G.systems[sys].planets) mech = mech || G.planets[x].units[p].count(UnitType::Mech) > 0;
            if (mech) {
                const Force& f = G.systems[sys].space[p];
                int best = 0;  // the hits the safe ship could have taken
                for (int t : kShipIdx)
                    if (f.n[t] && ((mask >> t) & 1)) best = std::max(best, 1 + (unitSustains(G, p, UnitType(t)) && f.dmg[t] < f.n[t] ? 1 : 0));
                const int room = std::max(0, maxAbsorbableHits(G, p, sys, -1, G.fixes >= 9 ? (mask | 1 << int(UnitType::Fighter)) : mask) - best);
                if (r.hits > room) {
                    say(p, pn(p) + "'s Eclipse shields a ship: " + std::to_string(r.hits - room) + " space cannon hit" + (r.hits - room > 1 ? "s are" : " is") + " lost.", sys);
                    r.hits = room;
                }
                if (r.hits <= 0) continue;
            }
        }
        if (G.fixes >= 9) cannonHits(target, sys, r.hits, mask | 1 << int(UnitType::Fighter), gls, "space cannon", q);
        else assignHits(target, sys, -1, r.hits, mask, "space cannon", q);
        // (the Codex's Turn Their Fleets to Dust: "Destroy the last of a player's non-fighter ships in the active system during the
        // space cannon offense step")
        if (ttfdPrinted) ttfdPrintedCheck();
        else if (nonFightersBefore > 0 && G.systems[sys].space[target].nonFighterShips() == 0) actionSecret(q, "ttfd");
    }
    // Thunder's Edge (0.34.0): neutral PDS in the system always fire at the active player's ships
    {
        Force guns;
        for (int16_t pl : s.planets)
            for (int t = 0; t < kUnitTypes; ++t)
                if (G.planets[pl].units[kNeutral].n[t] && unitDef(G, kNeutral, UnitType(t)).cannon > 0)
                    guns.add(UnitType(t), G.planets[pl].units[kNeutral].n[t]);
        for (int t = 0; t < kUnitTypes; ++t)
            if (s.space[kNeutral].n[t] && unitDef(G, kNeutral, UnitType(t)).cannon > 0) guns.add(UnitType(t), s.space[kNeutral].n[t]);
        if (!guns.empty() && hasShips(G, p, sys) && !(flagshipAbility(G, p, "argent") && flagshipIn(G, p, sys)) && !G.fx.solarFlare) {
            RollResult r = rollUnits(kNeutral, guns, RollKind::Cannon, owns(p, "amd") ? -1 : 0, 0);
            reportRoll(kNeutral, sys, "Space cannon at " + pn(p), r);
            afterUnitRoll(kNeutral, p, sys, r, "space cannon");
            if (r.hits > 0) {
                WinCtx w;
                w.w = Win::BeforeCannonHits;
                w.a = p;
                w.b = kNeutral;
                w.sys = sys;
                w.value = r.hits;
                if (cardHas(window(w), "mjets")) {
                    const int c = eventOn(G, kEvWild) ? r.hits : 1;  // Wild, Wild Galaxy: every hit
                    r.hits -= c;
                    say(p, pn(p) + " cancels " + std::to_string(c) + " hit" + (c > 1 ? "s" : "") + ".", sys);
                }
            }
            int mask = 0;
            for (int t : kShipIdx) mask |= 1 << t;
            if (r.hits > 0) assignHits(p, sys, -1, r.hits, mask, "space cannon", kNeutral);
        }
    }
    for (int q = 0; q < G.numPlayers; ++q) removeExcessCapacity(q, sys);
}

// ------------------------------------------------------------------ invasion
void Rules::bombardment(int p, int sys) {
    SystemState& s = G.systems[sys];
    impactorCommit_.clear();
    hyperPending_ = false;
    if ((scarAt(G, sys) && !ignoresScars(G, p)) || quietusAt(G, p, sys)) return;  // Thunder's Edge: no bombardment inside an entropic scar (the Quietus)
    int typeMask = 0;
    bool warSun = commanderUsable(G, p, "l1z1x");  // 2RAM: planetary shields don't stop the bombardment
    for (int t = 0; t < kUnitTypes; ++t) {
        if (!s.space[p].n[t]) continue;
        const UnitDef& u = unitDef(G, p, UnitType(t));
        if (u.bombard > 0 || dsBombardDiceOf(G, p, sys, UnitType(t)) > 0) typeMask |= 1 << t;  // (the Lady, Raid Leaders)
        else if (blitz_ && isShip(UnitType(t)) && UnitType(t) != UnitType::Fighter) typeMask |= 1 << t;  // Blitz
        else if (brOn() && (kohiDef(G, p, UnitType(t), sys).bombard > 0 || modularAt(G, p, UnitType(t), sys, -1, 3)))
            typeMask |= 1 << t;  // (0.83.0) Kohi / Modular Designs (Atokera)
        if (u.ignoresShield) warSun = true;
    }
    // Annihilator (L1Z1X mech): mechs on planets here bombard as if they were ships
    bool annihilators = false;
    if (bombardAvailable(G, p, sys, UnitType::Mech) > s.space[p].count(UnitType::Mech)) {
        typeMask |= 1 << int(UnitType::Mech);
        annihilators = true;
        // (fixes 26, the L1Z1X review) said only when there is something to bombard (it was printed 1253 of 1275 times
        // with no bombardment after it)
        if (G.fixes < 26) say(p, pn(p) + "'s mechs on planets here join the bombardment (Annihilator).", sys);
    }
    if (!typeMask) return;
    // Planets with other players' ground forces and no planetary shield (LRR 15.1f, 65.3).
    const bool conventions = conventionsOfWar(G);
    std::vector<int> targets;
    for (int16_t pl : s.planets) {
        if (conventions && hasTraitOf(G, pl, Trait::Cultural)) continue;  // Conventions of War
        if (arcaneShield(G, pl)) continue;  // Arcane Shield Emitter (Uncharted Space, 0.43.0): it can't be bombarded
        for (int q = 0; q < kSides; ++q) {  // (kNeutral: Thunder's Edge's neutral units)
            if (q >= G.numPlayers && q != kNeutral) continue;
            if (q == p || groundForcesOn(G, q, pl) == 0) continue;
            bool shield = false;
            for (int t = 0; t < kUnitTypes; ++t)
                if (G.planets[pl].units[q].n[t] && unitDef(G, q, UnitType(t)).shield) {
                    if (UnitType(t) == UnitType::PDS && disabled_) continue;  // Disable
                    shield = true;
                }
            if ((G.fx.echoShield >> q) & 1) shield = true;  // Echo Shielding (Uncharted Space)
            if (brPlanetShield(G, q, pl)) shield = true;    // (0.83.0) Synthesis / Kohi (Atokera, Blue Reverie)
            // Orbital Defense Grid (Discordant Stars): 0.44.8 (fixes 12) - a Planetary Shield like any other, so Arc
            // Secundus, Combinatorial Bypass, scars still take it away
            if (G.fixes >= 12 && G.fx.dsShieldPlanet == pl) shield = true;
            if (shieldsDown(G, q, sys)) shield = false;  // Arc Secundus
            if (G.fx.bypass == p && q != p) shield = false;  // Combinatorial Bypass (Discordant Stars)
            if (G.fixes < 12 && G.fx.dsShieldPlanet == pl) shield = true;    // Orbital Defense Grid (Discordant Stars)
            // Justicar (Kortali mech, Discordant Stars): its Planetary Shield can't be taken away
            // (fixes 28, the Kortali review) "This unit cannot lose its PLANETARY SHIELD" - not under Articles of War either ("cannot" is
            // absolute, LRR 1.6)
            const bool justicar = q < G.numPlayers && (G.modules & kModDiscordant) && fac(q, "kortali") && (mechAbilities(G) || G.fixes >= 28) &&
                                  G.planets[pl].units[q].count(UnitType::Mech) > 0;
            if (justicar) continue;
            if (shield && !warSun && (G.modules & kModDiscordant) && q < G.numPlayers && wraegShield29(q, p, sys, pl)) shield = false;  // (fixes 29)
            if (shield && !warSun) continue;
            targets.push_back(pl);
            break;
        }
        // (fixes 28, the Khrask review) Meteor Slings / Stone Speakers: a planet another player controls with no ground forces on it
        // (only structures, or nothing) - its owner's Planetary Shield still stops it (LRR 15.1f)
        const int own = G.planets[pl].owner;
        if (dsSlingsAt(p) && own >= 0 && own < G.numPlayers && own != p && !isDMZ(G, pl) &&
            std::find(targets.begin(), targets.end(), int(pl)) == targets.end()) {
            bool anyGf = neutralGroundOn(G, pl) > 0, shield = false;
            for (int q = 0; q < G.numPlayers; ++q)
                if (q != p && groundForcesOn(G, q, pl) > 0) anyGf = true;
            for (int t = 0; t < kUnitTypes; ++t)
                if (G.planets[pl].units[own].n[t] && unitDef(G, own, UnitType(t)).shield && !(UnitType(t) == UnitType::PDS && disabled_)) shield = true;
            if ((G.fx.echoShield >> own) & 1) shield = true;
            if (G.fx.dsShieldPlanet == pl) shield = true;
            if (brPlanetShield(G, own, pl)) shield = true;  // (0.83.0) Synthesis / Kohi
            if (shieldsDown(G, own, sys) || G.fx.bypass == p) shield = false;
            if (!anyGf && (!shield || warSun)) targets.push_back(pl);
        }
    }
    if (targets.empty()) {
        if (tfOn()) tfDragonFreed(p, sys, -1);  // (0.89.1) The Dragon, Freed: the planets next door, even with nothing to bombard here
        return;
    }
    if (annihilators && G.fixes >= 26) say(p, pn(p) + "'s mechs on planets here join the bombardment (Annihilator).", sys);
    Decision d;
    d.player = p;
    d.kind = DecisionKind::Land;
    d.tag = Tag::BombardPlan;
    d.prompt = "Bombard planets in " + sysName(sys) + "?";
    d.context = "Choose which planet each of your bombarding units fires at. Leave all at 0 to skip.";
    d.system = sys;
    d.hitMask = typeMask;
    d.planets = targets;
    LandSpec spec;
    spec.typeMask = typeMask;
    spec.targets = targets;
    spec.bombard = true;
    const Game* gp = &G;
    d.validate = [gp, p, sys, spec](const Answer& a) { return checkLandPlan(*gp, p, sys, a.data, spec); };
    Answer a = E.ask(std::move(d));
    auto defenderOn = [&](int pl) {
        int q = -1;
        for (int x = 0; x < G.numPlayers; ++x)
            if (x != p && groundForcesOn(G, x, pl) > 0) q = x;
        if (q < 0 && neutralGroundOn(G, pl) > 0) q = kNeutral;
        return q;
    };
    // (0.44.8, fixes 12) all of a player's bombardment is one roll (LRR 15.1): Plasma Scoring, Trrakan Aun Zulok,
    // Starfall Array and Strike Wing Ambuscade add their dice once - to one unit, at the planet with the most
    // defending ground forces - not once per planet bombarded
    int extraPlanet = -1, extraOnce = 0;
    if (G.fixes >= 12) {
        int most = 0;
        std::vector<Option> where;  // (0.44.9, fixes 13 - the owner's answer W5: the player picks the planet)
        for (int pl : targets) {
            bool shooter = false;
            for (size_t i = 0; i < a.data.size(); i += 3)
                if (a.data[i] == pl && a.data[i + 2] > 0 && unitDef(G, p, UnitType(a.data[i + 1])).bombard > 0) shooter = true;
            const int q = defenderOn(pl);
            const int n = q < 0 ? 0 : q == kNeutral ? neutralGroundOn(G, pl) : groundForcesOn(G, q, pl);
            if (shooter && n > most) most = n, extraPlanet = pl;
            if (shooter && n > 0) where.push_back({pl, planetName(pl), std::to_string(n) + " ground force" + (n > 1 ? "s" : "") + " there"});
        }
        if (extraPlanet >= 0) extraOnce = abilityDice(p, sys);
        if (G.fixes >= 13 && extraOnce > 0 && where.size() > 1)
            extraPlanet = pick(p, Tag::UseTech, "Your extra bombardment " + std::string(extraOnce > 1 ? "dice" : "die") + " (Plasma Scoring and the like): at which planet?",
                               where, "All of your bombardment is one roll: the extra dice go with one unit, at one planet.");
    }
    bool modBombard = false;  // (0.83.0) Modular Designs' Bombardment 3: one unit, one die - at the first planet its type fires at
    for (int pl : targets) {
        Force shooters, blitzers, brShooters;
        for (size_t i = 0; i < a.data.size(); i += 3)
            if (a.data[i] == pl) {
                UnitType t = UnitType(a.data[i + 1]);
                if (unitDef(G, p, t).bombard > 0 || dsBombardDiceOf(G, p, sys, t) > 0) shooters.add(t, a.data[i + 2]);
                else if (brOn() && !blitz_ && (kohiDef(G, p, t, sys).bombard > 0 || modularAt(G, p, t, sys, -1, 3))) brShooters.add(t, a.data[i + 2]);
                else blitzers.add(t, a.data[i + 2]);
            }
        std::vector<std::pair<int, int>> brDice;  // (0.83.0) Kohi's copied Bombardment, Modular Designs' Bombardment 3
        if (brOn()) {
            for (int t = 0; t < kUnitTypes; ++t) {
                if (!brShooters.n[t]) continue;
                const UnitDef k = kohiDef(G, p, UnitType(t), sys);
                if (k.bombard > 0) brDice.push_back({brShooters.n[t] * std::max(1, int(k.bombardDice)), k.bombard});
            }
            const int mt = G.fx.modType;
            if (!modBombard && mt >= 0 && modularAt(G, p, UnitType(mt), sys, -1, 3) && (shooters.n[mt] || brShooters.n[mt])) {
                brDice.push_back({1, 3});
                modBombard = true;
            }
        }
        if (shooters.empty() && blitzers.empty() && brDice.empty()) continue;
        int q = defenderOn(pl);
        if (q < 0 && dsSlingsAt(p) && G.planets[pl].owner >= 0 && G.planets[pl].owner != p) q = G.planets[pl].owner;  // (fixes 28: Meteor Slings)
        if (q < 0) continue;
        int mod = G.planets[pl].owner == bunkerOwner_ && bunkerOwner_ >= 0 ? -4 : 0;  // Bunker
        mod += classifiedWeapons(p, sys, shooters.total());                       // Classified Weapons (Uncharted Space)
        if (q < G.numPlayers) mod += assail(p, q);                                // Assail (Thunder's Edge)
        if (G.modules & kModDiscordant) mod += dsAbilityMod(p);                  // Issac of Sinci, Omniscience Field
        RollMods galvDice;  // Galvanize: 1 more die each
        for (int t = 0; t < kUnitTypes; ++t) galvDice.extraDice[t] = std::min<int>(shooters.n[t], s.space[size_t(p)].galv[t]);
        if (shooters.n[int(UnitType::Flagship)]) galvDice.extraDice[int(UnitType::Flagship)] += worldCrackerDice(p, sys);  // (fixes 29: World-Cracker)
        if ((G.modules & kModDiscordant) && q < G.numPlayers) wraegRoll29(p, q, sys, shooters, RollKind::Bombard, &galvDice);  // (fixes 29: Suldhan Wraeg)
        if (G.modules & kModDiscordant) dsBombardBefore(p, sys, pl, shooters);  // (fixes 29: Hyperkinetic Ordnance before the dice)
        // (fixes 29, the Zelian review) Impactor I: "During invasion, this unit must commit to a planet it bombards" - invasion() lands the
        // ones that weren't committed there (not Impactor II: its card doesn't say so)
        if (G.fixes >= 29 && (G.modules & kModDiscordant) && shooters.n[int(UnitType::Infantry)] && !std::strcmp(unitDef(G, p, UnitType::Infantry).key, "zelian_infantry"))
            impactorCommit_.push_back({pl, shooters.n[int(UnitType::Infantry)]});
        RollResult r = rollUnits(p, shooters, RollKind::Bombard, mod, G.fixes >= 12 ? (pl == extraPlanet ? extraOnce : 0) : abilityDice(p, sys),
                                 0, &galvDice);
        for (const auto& x : brDice) addDice(r, x.first, x.second - mod);  // (0.83.0) Kohi, Modular Designs
        for (int t = 0; t < kUnitTypes; ++t)  // Blitz: bombardment 6
            for (int i = 0; i < blitzers.n[t]; ++i) {
                int v = E.rng().d10();
                r.dice.push_back(int8_t(v));
                r.need.push_back(int8_t(6 - mod));
                if (v >= 6 - mod) ++r.hits;
            }
        if (G.modules & kModDiscordant) dsBombardDice(p, sys, r, mod, shooters);  // Davish S'Norri, the Lady, Raid Leaders
        reportRoll(p, sys, "Bombardment of " + planetName(pl), r);
        if (G.fixes >= 28 && (G.modules & kModDiscordant)) dsbtTribuneBombard(p, sys, r);  // (the Kortali review) a Tribune's hit repairs it
        afterUnitRoll(p, q, sys, r, "bombardment");
        if (x89Omega(G, p) && r.hits > 0) {  // X-89 Bacterial Weapon (Codex, Thunder's Edge's version - 0.43.3)
            r.hits *= 2;
            say(p, pn(p) + "'s bombardment hits are doubled (X-89 Bacterial Weapon): " + std::to_string(r.hits) + ".", sys);
        }
        if (G.modules & kModDiscordant) dsBombardHits(p, q, sys, pl, r);  // Shard Volley, Hyperkinetic Ordnance, Meteor Slings
        int infBefore = G.planets[pl].units[q].count(UnitType::Infantry);
        // (fixes 31, the secret objectives' pass) Make an Example of Their World: the Titans' Hel-Titans are ground forces too; as
        // printed (games without the Codex) "Use BOMBARDMENT to destroy the last of a player's ground forces on a planet" - what
        // the bombardment's hits destroyed (not X-89 Bacterial Weapon's own ability afterwards); the Codex's: "... during the
        // bombardment step" (as before)
        const bool v31 = G.fixes >= 31;
        auto gfNow = [&]() { return v31 && q < G.numPlayers ? groundForcesOn(G, q, pl) : G.planets[pl].units[q].groundForces(); };
        const bool mewPrinted = v31 && !codexOn(G);
        int gfBefore = gfNow();
        int mask = (1 << int(UnitType::Infantry)) | (1 << int(UnitType::Mech)) | (helTitans(G, q) ? (1 << int(UnitType::PDS)) : 0);
        const int bk = brOn() ? std::min(r.hits, qhetUncancellable(p, r, RollKind::Bombard)) : 0;  // (0.87.0) the Khage (Qhet flagship)
        r.hits = proximaCancel(q, sys, pl, r.hits);  // Proxima Targeting VI: 1 hit less per galvanized unit there
        if (bk) r.hits = std::max(bk, r.hits);  // (... "cannot be canceled")
        if (eventOn(G, kEvConventions) && r.hits > 0) r.hits *= 3;  // Conventions of War Abandoned: 3 units per hit
        if (bk) {  // (0.87.0) the Khage's hits first, without SUSTAIN DAMAGE
            hitsNoSustain_ = true;
            assignHits(q, sys, pl, bk, mask, "bombardment - cannot be canceled", p);
            hitsNoSustain_ = false;
        }
        assignHits(q, sys, pl, r.hits - bk, mask, "bombardment", p);
        if (mewPrinted && gfBefore > 0 && gfNow() == 0) actionSecret(p, "mew");
        // (fixes 31, the Uncharted Space card pass) Contagion: "After you destroy 1 or more of another player's infantry on a planet" -
        // the bombardment's too (it was only offered in ground combat)
        if (G.fixes >= 31 && (G.modules & kModUncharted) && q < G.numPlayers &&
            G.planets[size_t(pl)].units[q].count(UnitType::Infantry) < infBefore && G.planets[size_t(pl)].units[q].count(UnitType::Infantry) > 0) {
            WinCtx w;
            w.w = Win::InfantryKilled;
            w.a = p;
            w.b = q;
            w.sys = sys;
            w.planet = pl;
            w.space = false;
            window(w);
        }
        int infAfter = G.planets[pl].units[q].count(UnitType::Infantry);
        if (x89Omega(G, p) && !G.planets[pl].exhausted && !obeliskGuards(G, pl, p)) {  // ...and the planet it bombarded is exhausted
            G.planets[pl].exhausted = true;
            say(p, planetName(pl) + " is exhausted (X-89 Bacterial Weapon).", sys);
        }
        if (infAfter < infBefore && infAfter > 0 && owns(p, "x89_base") && !x89Omega(G, p) &&
            yesNo(p, Tag::UseTech, "Use X-89 Bacterial Weapon?", "Destroy all of their infantry on " + planetName(pl) + "."))
            destroyUnits(q, UnitType::Infantry, infAfter, sys, pl, p, "X-89");
        if (!mewPrinted && gfBefore > 0 && gfNow() == 0) actionSecret(p, "mew");
    }
    if (tfOn()) {  // (0.89.1) The Dragon, Freed: if it bombarded, every other planet in and next to its system too
        int firedAt = -2;
        for (size_t i = 0; i < a.data.size(); i += 3)
            if (a.data[i + 1] == int(UnitType::WarSun) && a.data[i + 2] > 0) firedAt = a.data[i];
        if (firedAt != -2) tfDragonFreed(p, sys, firedAt);
    }
}

// Scramble Frequency: the target makes the roller reroll all of their dice.
void Rules::afterUnitRoll(int roller, int target, int sys, RollResult& r, const char* what) {
    if ((G.modules & kModDiscordant) && roller >= 0 && roller < G.numPlayers) dsUnitRolled(roller, target, sys, r, what);  // Wayfinder, Orion Platform
    afterUnitAbilityRoll(roller, sys, r);  // Agnlan Oln
    confusedSage(roller, target, sys, r);  // Uncharted Space (0.33.0)
    if (target < 0) return;
    WinCtx w;
    w.w = Win::AfterUnitRoll;
    w.a = roller;
    w.b = target;
    w.value = target;  // (the action cards review: for the AI - a third party's Scramble Frequency, fixes 27)
    w.sys = sys;
    if (!cardHas(window(w), "scramble")) return;
    rerollDice(roller, r, true);
    reportRoll(roller, sys, std::string("Rerolled ") + what, r);
}

void Rules::invasion(int p, int sys) {
    SystemState& s = G.systems[sys];
    impactorCommit_.clear();  // (fixes 29: filled by this invasion's bombardment)
    if (s.planets.empty()) return;
    // A player can only invade if they won (or avoided) space combat (Sh'val skips all that). (0.82.1) The Pelagion: no combat was
    // triggered - LRR 49.2 needs only ground forces in the space area
    if (otherShipsIn(G, p, sys) && !shval_ && !pelagionNoCombat_) return;

    blitz_ = false;
    disabled_ = false;
    bunkerOwner_ = -1;
    // (0.46.1: ground forces brought in to land - Revenant, Combat Drones, G'hom Sek'kus - need no capacity; the
    // check before each question waits until the invasion is over)
    struct Hold {
        int& n;
        explicit Hold(int& x) : n(x) { ++n; }
        ~Hold() { --n; }
    } hold(fleetHold_);
    // Crimson mech: through an active breach (fixes 24: in the Commit Ground Forces step, after bombardment - below)
    int revenantBase = -1;
    if ((G.modules & kModThundersEdge) && G.fixes < 24) revenant(p, sys);
    {
        WinCtx w;
        w.w = Win::InvasionStart;
        w.active = p;
        w.sys = sys;
        for (const Played& x : window(w))
            if (!std::strcmp(kActionCards[x.card].key, "bunker")) bunkerOwner_ = x.player;
    }
    if (G.modules & kModDiscordant) dsInvasionStart(p, sys);  // Hkot Tokal, Zelian A, Collider, Davish S'Norri, Combinatorial Bypass
    if (brOn()) brInvasionStart(p, sys);                      // (0.83.0) Kapoko Vui, Tri-Weave Shielding (Atokera)

    if (!shval_) bombardment(p, sys);

    // 0.43.4 (tester, fixes >= 5): G'hom Sek'kus brings the ground forces in first, so the ones it brings can remove
    // the custodians token too (landing on Mecatol Rex from nearby planets with no ships there)
    const bool ghomFirst = G.fixes >= 5;
    if (ghomFirst) ghomSekkus(p, sys);
    // (before the custodians: a Revenant that can be committed to Mecatol Rex lets them be removed - LRR 27.2a)
    if ((G.modules & kModThundersEdge) && G.fixes >= 24) revenantBase = revenant(p, sys);
    // --- custodians token on Mecatol Rex (LRR 27.2)
    int mustLand = -1;
    const int custodiansCost = fac(p, "winnu") ? 0 : 6;  // Blood Ties (Winnu)
    if (s.custodians && !G.custodiansRemoved && s.space[p].groundForces() + avatarCount(G, p, s.space[p]) > 0 && spendable(G, p, true) >= custodiansCost) {
        if (yesNo(p, Tag::Custodians,
                  custodiansCost ? "Spend 6 influence to remove the custodians token?" : "Remove the custodians token (Blood Ties: no influence needed)?",
                  "You gain 1 victory point and must then land at least 1 ground force on Mecatol Rex. "
                  "The agenda phase begins from now on.")) {
            if (custodiansCost == 0 || pay(p, custodiansCost, true, "removing the custodians token", false)) {
                if (custodiansCost == 0) say(p, pn(p) + " removes the custodians token for free (Blood Ties).", sys);
                G.custodiansRemoved = true;
                G.custodiansBy = int8_t(p);
                s.custodians = false;
                for (int16_t pl : s.planets)
                    if (!std::strcmp(kPlanets[G.planets[pl].def].key, "mr")) mustLand = pl;
                gainVP(p, 1, "custodians token");
                Event pf;  // the planetfall scene (display only)
                pf.kind = EventKind::Planetfall;
                pf.player = int8_t(p);
                pf.system = int16_t(sys);
                pf.text = "The Council has been summoned: agenda phases from now on.";
                E.emit(pf);
            }
        }
    }

    // --- commit ground forces
    if (!ghomFirst) ghomSekkus(p, sys);  // Sardakk commander: bring ground forces from nearby planets
    if (monumentsOn()) relayCommit(p, sys);  // (0.82.3) Hyperlane Relay (Celdauri monument): ground forces to the dock planets here
    if (s.space[p].groundForces() == 0 && !dsSlingPlanets_.empty()) {  // (Meteor Slings: those infantry still fight)
        for (int pl : std::vector<int>(dsSlingPlanets_)) dsResolvePlanet(p, pl);
        dsSlingPlanets_.clear();
    }
    // (fixes 27, the Naalu review) the Matriarch's fighters may be committed without ground forces
    // ((0.83.0) Kapoko Vui: the Atokera's ships, as if they were ground forces)
    const bool kapoko = kapokoShips(p, sys) && s.space[p].ships() > 0;
    const bool avatar = avatarCount(G, p, s.space[p]) > 0;  // (0.89.88) Avatar of Mirrors: a mech - it may be committed
    if (s.space[p].groundForces() == 0 && !(G.fixes >= 27 && fightersLand(p, sys) && s.space[p].count(UnitType::Fighter) > 0) && !kapoko && !avatar) {
        engageCoexisting(p, sys, {});  // (0.44.2: the ground forces already on a planet can end a coexistence)
        coexistStructures();           // (fixes 25: LRR 63.4 / 79.4 after those fights)
        blitz_ = disabled_ = false;
        bunkerOwner_ = -1;
        return;
    }
    Decision d;
    d.player = p;
    d.kind = DecisionKind::Land;
    d.tag = Tag::LandForces;
    d.prompt = "Land ground forces in " + sysName(sys) + "?";
    d.context = mustLand >= 0 ? "At least 1 must land on Mecatol Rex."
                              : "Choose how many infantry / mechs go to each planet. Landing nothing is allowed.";
    d.system = sys;
    d.planet = mustLand;
    LandSpec spec;
    spec.mustLand = mustLand;
    // (fixes 66, GitHub #50) Impactor I: "During invasion, this unit must commit to a planet it bombards" - the plan says so (they could be
    // sent to another planet; the ones left in space were landed afterwards, unasked)
    if (G.fixes >= 66 && !impactorCommit_.empty()) {
        int left = s.space[p].count(UnitType::Infantry);
        for (const auto& ic : impactorCommit_) {
            const int k = std::min(ic.second, left);
            // (never a landing the rules forbid, nor one that leaves nobody for Mecatol Rex when the custodians were just removed)
            if (k <= 0 || G.planets[size_t(ic.first)].destroyed || isDMZ(G, ic.first) || arcaneShield(G, ic.first)) continue;
            if (s.custodians && !G.custodiansRemoved && !std::strcmp(kPlanets[G.planets[size_t(ic.first)].def].key, "mr")) continue;
            if (mustLand >= 0 && mustLand != ic.first) continue;
            left -= k;
            d.commits.push_back(ic.first);
            d.commits.push_back(k);
            d.context += " " + std::to_string(k) + " infantry must land on " + planetName(ic.first) + ": they bombarded it (Impactor I).";
        }
        spec.commits = d.commits;
        const std::string nothing = " Landing nothing is allowed.";  // (not now)
        const size_t at = d.commits.empty() ? std::string::npos : d.context.find(nothing);
        if (at != std::string::npos) d.context.erase(at, nothing.size());
    }
    const bool matriarch = fightersLand(p, sys) && s.space[p].count(UnitType::Fighter) > 0;
    if (matriarch) {  // Matriarch (Naalu flagship): fighters land and fight as ground forces
        spec.typeMask = kGroundMaskT | (1 << int(UnitType::Fighter));
        d.hitMask = spec.typeMask;
        d.context += wyvernsLand(p, sys) ? " Wyverns: your fighters may land too (they return to space after the combat)."
                     : tfOn() && tfHasUp(G, p, tfu::Morphwing)
                         ? " Morphwing: your fighters may land too (after the combat each goes back to space or becomes 1 infantry)."
                         : " Matriarch: your fighters may land too (they return to space after the combat).";
    }
    if (kapoko) {  // (0.83.0) Kapoko Vui (Atokera hero): ships commit as ground forces, back to space at the end of the action
        spec.typeMask = (spec.typeMask ? spec.typeMask : kGroundMaskT) | kShipMaskAll;
        d.hitMask = spec.typeMask;
        d.context += " Kapoko Vui: your ships may commit too (they return to space at the end of this tactical action).";
    }
    if (avatar) {
        spec.typeMask = (spec.typeMask ? spec.typeMask : kGroundMaskT) | (1 << int(UnitType::Monument));
        d.hitMask = spec.typeMask;
        d.context += " Avatar of Mirrors: your monument is a mech - it may be committed too.";
    }
    for (int16_t x : s.planets)  // Omniopiares (Keleres mech): landing there costs influence
        if (const int toll = omniopiaresToll(p, x))
            d.context += " Landing on " + planetName(x) + " costs " + std::to_string(toll) + " influence (Keleres mech).";
    const Game* gp = &G;
    d.validate = [gp, p, sys, spec](const Answer& a) { return checkLandPlan(*gp, p, sys, a.data, spec); };
    Answer a = E.ask(std::move(d));
    std::vector<int> landed, tollPaid, tollRefused;
    // (0.69.0, the map sounds) the landing as a whole: is any planet it goes to defended (bit 0), do mechs come down
    // (bit 1: onto a defended planet when there is one, else anywhere)
    int landSum = 0;
    {
        bool mechDef = false, mechAny = false;
        for (size_t i = 0; i + 2 < a.data.size(); i += 3) {
            if (a.data[i + 2] <= 0 || a.data[i] < 0 || size_t(a.data[i]) >= G.planets.size()) continue;
            const bool def = defendedAgainst(p, a.data[i]), mech = a.data[i + 1] == int(UnitType::Mech);
            if (def) landSum |= 1;
            mechDef |= def && mech;
            mechAny |= mech;
        }
        if (landSum & 1 ? mechDef : mechAny) landSum |= 2;
    }
    for (size_t i = 0; i < a.data.size(); i += 3) {
        int pl = a.data[i], t = a.data[i + 1], k = a.data[i + 2];
        if (const int toll = omniopiaresToll(p, pl)) {
            if (std::find(tollPaid.begin(), tollPaid.end(), pl) == tollPaid.end() &&
                std::find(tollRefused.begin(), tollRefused.end(), pl) == tollRefused.end()) {
                if (pay(p, toll, true, "committing ground forces to " + planetName(pl) + " (Omniopiares)", false)) {
                    tollPaid.push_back(pl);
                } else {
                    tollRefused.push_back(pl);
                    say(p, pn(p) + "'s ground forces can't land on " + planetName(pl) + ": the Keleres mech's toll isn't paid.", sys);
                }
            }
            if (std::find(tollRefused.begin(), tollRefused.end(), pl) != tollRefused.end()) continue;
        }
        Force& src = s.space[p];
        int undamaged = src.n[t] - src.dmg[t];
        int dmgMoved = std::max(0, k - undamaged);
        const int galvMoved = std::min<int>(k, src.galv[t]);
        src.galv[t] = uint8_t(src.galv[t] - galvMoved);
        src.remove(UnitType(t), k, false);
        G.planets[pl].units[p].add(UnitType(t), k);
        G.planets[pl].units[p].dmg[t] = uint8_t(G.planets[pl].units[p].dmg[t] + dmgMoved);
        G.planets[pl].units[p].galv[t] = uint8_t(G.planets[pl].units[p].galv[t] + galvMoved);
        if (std::find(landed.begin(), landed.end(), pl) == landed.end()) landed.push_back(pl);
        landEvent(p, sys, pl, UnitType(t), landSum,
                  pn(p) + " lands " + std::to_string(k) + " " + unitTypeName(UnitType(t), k > 1) + " on " + planetName(pl) + ".");
    }
    // (fixes 29, the Zelian review) Impactor I: "During invasion, this unit must commit to a planet it bombards" - the infantry that bombarded
    // a planet and weren't committed to it land there now (from those still in the space area)
    for (const auto& ic : impactorCommit_) {
        const int pl = ic.first;
        int already = 0;
        for (size_t i = 0; i + 2 < a.data.size(); i += 3)
            if (a.data[i] == pl && a.data[i + 1] == int(UnitType::Infantry)) already += a.data[i + 2];
        Force& src = s.space[p];
        const int k = std::min(ic.second - already, src.count(UnitType::Infantry));
        if (k <= 0 || G.planets[size_t(pl)].destroyed) continue;
        const int galvMoved = std::min<int>(k, src.galv[int(UnitType::Infantry)]);
        src.galv[int(UnitType::Infantry)] = uint8_t(src.galv[int(UnitType::Infantry)] - galvMoved);
        src.remove(UnitType::Infantry, k, false);
        G.planets[size_t(pl)].units[p].add(UnitType::Infantry, k);
        G.planets[size_t(pl)].units[p].galv[int(UnitType::Infantry)] = uint8_t(G.planets[size_t(pl)].units[p].galv[int(UnitType::Infantry)] + galvMoved);
        if (std::find(landed.begin(), landed.end(), pl) == landed.end()) landed.push_back(pl);
        landEvent(p, sys, pl, UnitType::Infantry, landSum,
                  pn(p) + " lands " + std::to_string(k) + " " + unitTypeName(UnitType::Infantry, k > 1) + " on " + planetName(pl) +
                      " (Impactor I: the infantry that bombarded a planet must commit to it).");
    }
    impactorCommit_.clear();
    // (fixes 25, Sardakk review 2026-11-11) G'hom Sek'kus "commits (moves)" ground forces: the ones it brought that didn't
    // land go back to their planets (no ship carries them) - whatever is left above what the ships brought in
    if (G.fixes >= 25 && !ghomBrought_.empty()) {
        Force& sp = s.space[p];
        int excess[2] = {sp.count(UnitType::Infantry) - ghomBefore_[0], sp.count(UnitType::Mech) - ghomBefore_[1]};
        int back = 0;
        for (auto it = ghomBrought_.rbegin(); it != ghomBrought_.rend(); ++it) {
            const UnitType t = UnitType(it->type);
            const int i = t == UnitType::Mech ? 1 : 0;
            if (excess[i] <= 0 || sp.count(t) <= 0) continue;
            --excess[i];
            const bool dmg = it->damaged && sp.dmg[int(t)] > 0;
            sp.remove(t, 1, dmg);
            Force& f = G.planets[size_t(it->planet)].units[p];
            f.add(t, 1);
            if (dmg) ++f.dmg[int(t)];
            ++back;
        }
        if (back) say(p, pn(p) + " sends " + std::to_string(back) + (back == 1 ? " ground force back to its planet" : " ground forces back to their planets") +
                             " (G'hom Sek'kus: not landed).", sys);
    }
    ghomBrought_.clear();
    // The Revenant is committed or not at all (fixes 24): one that wasn't landed goes back to the reinforcements
    if (revenantBase >= 0 && s.space[p].count(UnitType::Mech) > revenantBase) {
        s.space[p].remove(UnitType::Mech, 1, false);
        say(p, pn(p) + "'s Revenant isn't committed and returns to reinforcements.", sys);
    }
    // Auriga (Kyro flagship, Discordant Stars): 1 more infantry from the reinforcements with each commitment here
    if ((G.modules & kModDiscordant) && flagshipAbility(G, p, "kyro") && flagshipIn(G, p, sys))
        for (int pl : landed)
            if (unitsAvailable(G, p, UnitType::Infantry) > 0 &&
                fyes(p, Ab::DsAuriga, "Auriga: commit 1 more infantry from your reinforcements to " + planetName(pl) + "?", "")) {
                addUnits(p, UnitType::Infantry, 1, sys, pl);
                say(p, pn(p) + "'s Auriga adds 1 infantry on " + planetName(pl) + ".", sys);
            }
    if ((G.modules & kModDiscordant) && !landed.empty()) dsLanded(p, sys, landed);  // Jgin Faru (Dih-Mohn agent)
    if (brOn()) pharLanded(p, sys, landed);  // (0.85.0) Black Pyramid DEPLOY, Pharad'n the Immortal
    if (shval_) {
        // Sh'val, Harbinger: purged, and the ships in the active system go back to reinforcements.
        purgeHero(p);
        Force& sp = s.space[p];
        int n = sp.ships();
        for (int t : kShipIdx) sp.n[t] = sp.dmg[t] = 0;
        if (n && G.fixes >= 25 && n == 1) say(p, pn(p) + "'s ship in " + sysName(sys) + " returns to reinforcements (Sh'val).", sys);
        else if (n) say(p, pn(p) + "'s " + std::to_string(n) + " ships in " + sysName(sys) + " return to reinforcements (Sh'val).", sys);
        removeExcessCapacity(p, sys);
    }

    // --- the planet's owner may respond to the landing (Parley, Ghost Squad)
    for (int pl : std::vector<int>(landed)) {
        int owner = G.planets[pl].owner;
        if (owner < 0 || owner == p) continue;
        WinCtx w;
        w.w = Win::AfterLanding;
        w.a = p;
        w.b = owner;
        w.sys = sys;
        w.planet = pl;
        const std::vector<Played> resp = window(w);
        const bool pax = cardHas(resp, "tf-pax");  // (0.89.0) Pax (Twilight's Fall): Parley, then 1 of them is destroyed
        if (cardHas(resp, "parley") || pax) {
            Force& f = G.planets[pl].units[p];
            std::vector<Option> back;
            for (UnitType t : {UnitType::Infantry, UnitType::Mech, UnitType::Fighter, UnitType::Monument}) {  // + Matriarch fighters
                if (t == UnitType::Monument && !avatarMech(G, p)) continue;  // (0.89.88: the Avatar of Mirrors - a mech)
                int k = f.count(t);
                int dk = f.dmg[int(t)];
                f.remove(t, k, false);
                s.space[p].add(t, k);
                s.space[p].dmg[int(t)] = uint8_t(s.space[p].dmg[int(t)] + dk);
                if (k > 0) back.push_back({int(t), unitTypeName(t), std::to_string(k) + " returned"});
            }
            landed.erase(std::find(landed.begin(), landed.end(), pl));
            say(owner, pn(p) + "'s ground forces return to space (" + (pax ? "Pax" : "Parley") + ").", sys);
            if (pax && !back.empty()) {
                const int prev = curCard_;
                curCard_ = findActionCard("tf-pax");
                const int t = back.size() == 1 ? back[0].id : pick(owner, Tag::CardTarget, "Pax: destroy which of the returned units?", back);
                curCard_ = prev;
                destroyUnits(p, UnitType(t), 1, sys, -1, owner, "Pax");
            }
        }
    }

    // Meteor Slings (Khrask): infantry thrown down by the bombardment fight like landed units
    for (int pl : dsSlingPlanets_)
        if (std::find(landed.begin(), landed.end(), pl) == landed.end() && G.planets[pl].units[p].groundForces() > 0) landed.push_back(pl);
    dsSlingPlanets_.clear();
    // Ragh's Call: the Saar player's ground forces leave the planet
    for (int pl : landed) raghsCall(p, pl);

    // --- (fixes 25, owner's faction debug pass) "When ground forces are committed": Viper EX-23 / Research Team decide to
    // coexist right after the commit - before space cannon defense (LRR 40: commit, space cannon defense, ground combat);
    // a fresh meeting only (neither side coexisting there yet - those keep their questions at the ground combat). The
    // Viper may coexist with neutral units too (Thunder's Edge: they count as another player's for abilities).
    std::vector<std::pair<int, int>> coexistAsked;  // (planet, other player) decided now
    // (0.82.0) The Cenotaph (Sol): infantry committed may be placed on its planet instead ("'place' triggers off ... commit")
    if (monumentsOn())
        for (int pl : landed) monSolCommit(p, pl);
    if (G.fixes >= 25 && coexistOn())
        for (int pl : landed) {
            PlanetState& ps = G.planets[size_t(pl)];
            for (int q = 0; q < G.numPlayers; ++q) {
                // (a planet with only the other side's structures: no question - LRR 63.4 / 79.4 destroy a PDS / dock
                // without its owner's ground forces beside another player's units, coexisting or not; checked in the
                // Deepwrought review)
                if (q == p || !(ps.units[size_t(p)].groundForces() > 0 && groundForcesOn(G, q, pl) > 0)) continue;
                if (((ps.coexist >> p) & 1) || ((ps.coexist >> q) & 1)) continue;
                coexistAsked.push_back({pl, q});
                if (!coexistInstead(p, q, pl) && monumentsOn()) monCoexist(p, q, pl);  // (0.82.0) Nefishh Projector (Naalu)
            }
            if (ps.units[size_t(p)].groundForces() > 0 && neutralGroundOn(G, pl) > 0 && !((ps.coexist >> p) & 1) && fac(p, "firmament") &&
                mechAbilities(G) && ps.units[size_t(p)].count(UnitType::Mech) > 0) {
                curFor_ = kNeutral;
                const bool co = fyes(p, Ab::FirmamentMech, "Viper EX-23: coexist with the neutral units on " + planetName(pl) + " instead of fighting?",
                                     "No combat - and no control of the planet while you coexist (Viper Hollow takes it when you become the Obsidian).");
                curFor_ = -1;
                if (co) startCoexisting(p, pl);
            } else if (G.fixes >= 27 && ps.units[size_t(p)].groundForces() > 0 && neutralGroundOn(G, pl) > 0 && !((ps.coexist >> p) & 1) &&
                       fac(p, "deepwrought")) {
                // (fixes 27, the Deepwrought review) Research Team with neutral units (they count as another player's units)
                curFor_ = kNeutral;
                const bool co = fyes(p, Ab::ResearchTeam, "Research Team: coexist with the neutral units on " + planetName(pl) + " instead of fighting?",
                                     "No combat - and no control of the planet while you coexist (you take it if they are gone).");
                curFor_ = -1;
                if (co) startCoexisting(p, pl);
            }
            // (0.82.0, owner M7) Nefishh Projector (Naalu) with only neutral ground forces there ("if able": neutral units count as
            // another player's units for abilities - as for the Viper and the Research Team above)
            if (monumentsOn() && ps.units[size_t(p)].groundForces() > 0 && neutralGroundOn(G, pl) > 0 && !((ps.coexist >> p) & 1)) {
                bool players = false;
                for (int q = 0; q < G.numPlayers; ++q)
                    if (q != p && groundForcesOn(G, q, pl) > 0) players = true;
                if (!players && monCoexist(p, kNeutral, pl)) coexistAsked.push_back({pl, kNeutral});
            }
        }

    // --- space cannon defense (L4 Disruptors: none against the invader; none inside an entropic scar)
    for (int pl : landed) {
        if (owns(p, "l4") || (scarAt(G, sys) && G.fixes < 8)) break;
        cannonDefense(p, sys, pl, matriarch);
    }

    // --- ground combat and control
    const bool te = coexistOn();  // (the coexistence rules - Thunder's Edge, or Monuments+)
    // (fixes 27, the Naalu review) the Matriarch's fighters committed alone fight too (no control: they return to space)
    auto committed = [&](int pl) {
        return G.planets[pl].units[p].groundForces() > 0 || (G.fixes >= 27 && matriarch && G.planets[pl].units[p].count(UnitType::Fighter) > 0) ||
               (kapoko && G.planets[pl].units[p].ships() > 0) ||  // (0.83.0) Kapoko Vui
               (avatar && avatarCount(G, p, G.planets[pl].units[p]) > 0);  // (0.89.88) the Avatar of Mirrors
    };
    for (int pl : landed) {
        // (fixes 27, the Saar review - a game ended with the Saar and Sol sharing Tar'mann: the Saar declined to end their
        // coexistence against Sol, then ended it against the Deepwrought) our coexistence on the planet ends or not as one
        // decision, asked once before the fights - then we fight every player there who doesn't coexist
        bool endedAll = false;
        // (fixes 37, found with Monuments+'s Nefishh Projector) not when the coexistence was chosen just now, at this commit
        const bool justChosen = G.fixes >= 37 && std::any_of(coexistAsked.begin(), coexistAsked.end(), [pl](const std::pair<int, int>& x) { return x.first == pl; });
        if (te && G.fixes >= 27 && ((G.planets[pl].coexist >> p) & 1) && committed(pl) && !groveBlocks(p, pl) && !justChosen) {
            int foe = -1, most = 0;
            for (int q = 0; q < G.numPlayers; ++q) {
                if (q == p) continue;
                const int k = groundForcesOn(G, q, pl) * (((G.planets[pl].coexist >> q) & 1) ? 1 : 4);  // (those who'd fight first)
                if (k > most) most = k, foe = q;
            }
            if (foe >= 0) {
                curFor_ = foe;
                endedAll = yesNo(p, Tag::EngageCoexisting, "End your coexistence on " + planetName(pl) + ": attack the units there?",
                                 "Your ground forces there fight every other player's units that don't coexist (and those that do, if you "
                                 "choose); if you win you take the planet. Or keep coexisting.");
                curFor_ = -1;
                if (endedAll) {
                    G.planets[pl].coexist = uint16_t(G.planets[pl].coexist & ~(1u << p));
                    say(p, pn(p) + " ends their coexistence on " + planetName(pl) + ".", sys);
                }
            }
        }
        for (int q = 0; q < G.numPlayers; ++q) {
            if (q == p) continue;
            if (!(committed(pl) && (groundForcesOn(G, q, pl) > 0 || sleepingWorldOn(G, q, pl)))) continue;  // Hel-Titans defend too (and the Sleeping World - 0.82.2)
            // (fixes 25) decided at the commit: coexisting now = no combat, else the fight (no second question)
            if (std::find(coexistAsked.begin(), coexistAsked.end(), std::make_pair(pl, q)) != coexistAsked.end()) {
                if (((G.planets[pl].coexist >> p) & 1) || ((G.planets[pl].coexist >> q) & 1)) continue;
                groundCombat(p, q, pl);
                continue;
            }
            bool engaged = false, ended = endedAll;
            if (te) {  // Thunder's Edge: coexistence
                if (((G.planets[pl].coexist >> p) & 1) && G.fixes >= 27) continue;  // (still coexisting: decided above)
                if ((G.planets[pl].coexist >> p) & 1) {  // our units here coexist: no fight -
                    // 0.44.2 (fixes >= 7, TE rulebook "Coexist"): unless we commit them to end it
                    if (G.fixes < 7 || groveBlocks(p, pl)) continue;
                    curFor_ = q;
                    const bool end = yesNo(p, Tag::EngageCoexisting, "End your coexistence on " + planetName(pl) + ": attack " + pn(q) + "'s units?",
                                           "Your ground forces there fight " + pn(q) + "'s; if you win you take the planet. Or keep coexisting.");
                    curFor_ = -1;
                    if (!end) continue;
                    G.planets[pl].coexist = uint16_t(G.planets[pl].coexist & ~(1u << p));
                    say(p, pn(p) + " ends their coexistence on " + planetName(pl) + ".", sys);
                    ended = true;
                }
                if ((G.planets[pl].coexist >> q) & 1) {  // they coexist: fight them only if we choose to
                    curFor_ = q;
                    const bool engage = yesNo(p, Tag::EngageCoexisting, "Attack " + pn(q) + "'s coexisting units on " + planetName(pl) + "?",
                                              "You may leave them coexisting.");
                    curFor_ = -1;
                    if (!engage) continue;
                    engaged = true;
                    G.planets[pl].coexist = uint16_t(G.planets[pl].coexist & ~(1u << q));
                    if ((G.modules & kModDiscordant) && breakthroughsOn(G)) dsbtCoexistEnded(q, p);  // (0.43.0)
                }
                if (coexistInstead(p, q, pl, ended ? p : -1)) {  // Research Team / Viper EX-23 (not the one who chose to fight)
                    // (fixes 28, the Celdauri review's simulations - a game ended with the Free Systems, the Kyro and the
                    // Deepwrought on Tinnes: the Deepwrought chose to attack the Free Systems' coexisting units, then took
                    // Research Team instead of fighting) no fight after all: the units we chose to attack coexist again
                    if (engaged && G.fixes >= 28) G.planets[pl].coexist = uint16_t(G.planets[pl].coexist | (1u << q));
                    continue;
                }
            }
            groundCombat(p, q, pl);
            // 0.43.0 (debug passes): coexisting units that beat off the invader still only coexist with the planet's
            // controller - the fight was with the invader, not with them
            if (engaged && G.fixes >= 2 && groundForcesOn(G, q, pl) > 0 && G.planets[pl].owner != q)
                G.planets[pl].coexist = uint16_t(G.planets[pl].coexist | (1u << q));
        }
        if (committed(pl) && neutralGroundOn(G, pl) > 0 && !(G.fixes >= 25 && ((G.planets[pl].coexist >> p) & 1)))
            groundCombat(p, kNeutral, pl);  // Thunder's Edge (fixes 25: not while coexisting with them - Viper EX-23)
        if ((G.planets[pl].units[p].groundForces() + avatarCount(G, p, G.planets[pl].units[p]) > 0 || (kapoko && G.planets[pl].units[p].ships() > 0)) &&
            !((G.planets[pl].coexist >> p) & 1)) {  // (0.89.88: the Avatar of Mirrors takes a planet as a mech does)
            bool contested = neutralGroundOn(G, pl) > 0;
            for (int q = 0; q < G.numPlayers; ++q)
                if (q != p && (groundForcesOn(G, q, pl) > 0 || sleepingWorldOn(G, q, pl)) && !((G.planets[pl].coexist >> q) & 1)) contested = true;
            if (!contested && G.planets[pl].owner != p) setControl(pl, p);
        }
    }
    engageCoexisting(p, sys, landed);  // (0.44.2: planets nobody landed on)
    coexistStructures();               // (fixes 25: LRR 63.4 / 79.4 after the combats and bombardment)
    if (matriarch) returnLandedFighters(p, sys);
    blitz_ = disabled_ = false;
    bunkerOwner_ = -1;
}

// 0.44.2 (fixes >= 7, tester: "when activating / invading a planet with coexisting units, I don't get prompted to fight
// them"): at the invasion step of a tactical action the active player may end a coexistence on a planet of the active
// system with the ground forces already on it - no new ones need to land (Thunder's Edge rulebook "Coexist": combat can
// be started by units committed to the planet "including units that they were already coexisting with", and a
// coexisting player ends it by committing the coexisting units). Asked per planet and player; `skip` = the planets
// ground forces just landed on (asked there already).
void Rules::engageCoexisting(int p, int sys, const std::vector<int>& skip) {
    if (!(G.modules & kModThundersEdge) || G.fixes < 7 || sys < 0) return;
    for (int16_t pl : std::vector<int16_t>(G.systems[size_t(sys)].planets)) {
        if (std::find(skip.begin(), skip.end(), int(pl)) != skip.end()) continue;
        if (groveBlocks(p, pl)) continue;  // (Mended Grove: those infantry can't be committed this action)
        // (fixes 27, the Saar review) our own coexistence ends or not as one decision for the planet; ended, we fight every
        // player there who doesn't coexist, and those who do if we choose
        if (G.fixes >= 27 && ((G.planets[size_t(pl)].coexist >> p) & 1)) {
            if (G.planets[size_t(pl)].units[size_t(p)].groundForces() == 0) continue;
            int foe = -1, most = 0;
            for (int q = 0; q < G.numPlayers; ++q) {
                if (q == p) continue;
                const int k = groundForcesOn(G, q, pl) * (((G.planets[size_t(pl)].coexist >> q) & 1) ? 1 : 4);
                if (k > most) most = k, foe = q;
            }
            if (foe < 0) continue;
            curFor_ = foe;
            const bool end = yesNo(p, Tag::EngageCoexisting, "End your coexistence on " + planetName(pl) + ": attack the units there?",
                                   "Your ground forces already on the planet fight every other player's units that don't coexist (and those "
                                   "that do, if you choose); if you win you take the planet. Or leave things as they are.");
            curFor_ = -1;
            if (!end) continue;
            G.planets[size_t(pl)].coexist = uint16_t(G.planets[size_t(pl)].coexist & ~(1u << p));
            say(p, pn(p) + " ends their coexistence on " + planetName(pl) + ".", sys);
            for (int q = 0; q < G.numPlayers; ++q) {
                PlanetState& ps = G.planets[size_t(pl)];
                if (q == p || ps.units[size_t(p)].groundForces() == 0 || groundForcesOn(G, q, pl) == 0) continue;
                if ((ps.coexist >> q) & 1) {
                    curFor_ = q;
                    const bool go = yesNo(p, Tag::EngageCoexisting, "Attack " + pn(q) + "'s coexisting units on " + planetName(pl) + "?",
                                          "Your ground forces already on the planet fight them. Or leave them coexisting.");
                    curFor_ = -1;
                    if (!go) continue;
                    ps.coexist = uint16_t(ps.coexist & ~(1u << q));
                    if ((G.modules & kModDiscordant) && breakthroughsOn(G)) dsbtCoexistEnded(q, p);
                }
                groundCombat(p, q, pl);
                PlanetState& after = G.planets[size_t(pl)];
                if (groundForcesOn(G, q, pl) > 0 && after.owner != q) after.coexist = uint16_t(after.coexist | (1u << q));  // (still a guest)
            }
            PlanetState& after = G.planets[size_t(pl)];
            if (after.units[size_t(p)].groundForces() > 0 && after.owner != p) {
                bool contested = neutralGroundOn(G, pl) > 0;
                for (int r = 0; r < G.numPlayers; ++r)
                    if (r != p && groundForcesOn(G, r, pl) > 0 && !((after.coexist >> r) & 1)) contested = true;
                if (!contested) setControl(pl, p);
            }
            continue;
        }
        for (int q = 0; q < G.numPlayers; ++q) {
            PlanetState& ps = G.planets[size_t(pl)];
            if (q == p || ps.units[size_t(p)].groundForces() == 0 || groundForcesOn(G, q, pl) == 0) continue;
            const bool mine = (ps.coexist >> p) & 1, theirs = (ps.coexist >> q) & 1;
            if (!mine && !theirs) continue;
            curFor_ = q;
            const bool go = yesNo(p, Tag::EngageCoexisting,
                                  mine ? "End your coexistence on " + planetName(pl) + ": attack " + pn(q) + "'s units?"
                                       : "Attack " + pn(q) + "'s coexisting units on " + planetName(pl) + "?",
                                  "Your ground forces already on the planet fight them" +
                                      std::string(mine ? "; if you win you take the planet." : ".") + " Or leave things as they are.");
            curFor_ = -1;
            if (!go) continue;
            ps.coexist = uint16_t(ps.coexist & ~((1u << p) | (1u << q)));
            say(p, pn(p) + (mine ? " ends their coexistence on " : " attacks the coexisting units on ") + planetName(pl) + ".", sys);
            if (theirs && (G.modules & kModDiscordant) && breakthroughsOn(G)) dsbtCoexistEnded(q, p);
            groundCombat(p, q, pl);
            PlanetState& after = G.planets[size_t(pl)];
            if (groundForcesOn(G, q, pl) > 0 && after.owner != q) after.coexist = uint16_t(after.coexist | (1u << q));  // (still a guest)
            if (after.units[size_t(p)].groundForces() > 0 && after.owner != p) {  // the coexisting attacker won: the planet is theirs
                bool contested = neutralGroundOn(G, pl) > 0;
                for (int r = 0; r < G.numPlayers; ++r)
                    if (r != p && groundForcesOn(G, r, pl) > 0 && !((after.coexist >> r) & 1)) contested = true;
                if (!contested) setControl(pl, p);
            }
        }
    }
}

// ------------------------------------------------------------------ production
void Rules::production(int p, int sys, int capacityLimit, bool viaWarfare, bool shipsOnly) {
    productionCore(p, sys, capacityLimit, viaWarfare, shipsOnly);
    // Keleres: another Production, in any other system (0.44.5, fixes 9: not after units produced by another ability)
    if (!shipsOnly && !(G.fixes >= 9 && notProductionAbility_)) agencySupply(p, sys);
}

void Rules::productionCore(int p, int sys, int capacityLimit, bool viaWarfare, bool shipsOnly) {
    if (capacityLimit <= 0) return;
    // 0.44.5 (fixes 9): produced by another ability (Sling Relay, Chaos Mapping, Umbat...) - no Sarween Tools, no AI
    // Development Algorithm (both work with the PRODUCTION ability only)
    const bool otherAbility = G.fixes >= 9 && notProductionAbility_;
    struct NoSarween {
        Game& g;
        bool prev;
        NoSarween(Game& gg, bool on) : g(gg), prev(gg.fx.noSarween) { if (on) g.fx.noSarween = true; }
        ~NoSarween() { g.fx.noSarween = prev; }
    } noSarween(G, otherAbility);
    int discount = 0;
    if (!shipsOnly) {
        // War Machine: +4 production and 1 cheaper. (0.44.4: not offered for a production that costs nothing - Matriphagy)
        const bool freeProd = G.fixes >= 8 && dsFreeProd_;
        WinCtx w;
        w.w = Win::Production;
        w.a = p;
        w.sys = sys;
        if (!freeProd && cardHas(window(w), "war_machine")) {
            capacityLimit += 4;
            discount += eventOn(G, kEvWild) ? 5 : 1;  // Wild, Wild Galaxy: 5 cheaper
        }
        // Harrugh Gefhara: free this time ("When 1 or more of your units use PRODUCTION" - fixes 26, the Hacan review, owner
        // 2026-11-12: not for productions by other abilities, as Sarween Tools / AI Development Algorithm since 0.44.5)
        if (!(G.fixes >= 26 && otherAbility) && harruhgFree(p)) discount += 1000;
        if (dsFreeProd_) discount += 1000;     // Matriphagy (Cheiran breakthrough, 0.43.0): these units cost nothing
        // AI Development Algorithm: cheaper by the number of unit upgrades you own.
        int ups = 0;
        for (int16_t t : G.players[p].techs)
            if (kTechs[t].unitUpgrade) ++ups;
        if (ups > 0 && !freeProd && !otherAbility && techReady(p, "aida") &&
            yesNo(p, Tag::UseTech, "Exhaust AI Development Algorithm?", "Your units produced now cost " + std::to_string(ups) + " less.")) {
            exhaustTech(p, "aida");
            discount += ups;
        }
        // Hegemonic Trade Policy (0.44.5, fixes 9): a space dock on the swapped planet gets the higher Production value
        const int capBefore = G.fixes >= 9 ? productionCapacity(G, p, sys) : 0;
        discount += productionDiscount3(p, sys);  // Berekar Berekon, Hegemonic Trade Policy
        if (G.fixes >= 9 && G.fx.swapPlanet >= 0 && capacityLimit >= capBefore)
            capacityLimit += std::max(0, productionCapacity(G, p, sys) - capBefore);
        if (G.fixes < 8) discount += particleSynthesis(G, p, sys);  // Particle Synthesis (Creuss breakthrough)
        if (G.modules & kModDiscordant) capacityLimit += dsProductionBonus(p, sys, capacityLimit);  // Durran, Merged Replicators
    }
    // Particle Synthesis (0.44.4 fixes 8): 1 cheaper per wormhole in the system - ships there or not, ships-only too
    if (G.fixes >= 24 && breakthroughIs(G, p, "ghost"))
        discount += wormholeCount(G, sys);  // (fixes 24: each wormhole, not each kind)
    else if (G.fixes >= 8 && breakthroughIs(G, p, "ghost"))
        for (uint8_t w = wormholesOf(G, sys); w; w &= uint8_t(w - 1)) ++discount;
    const int zhaRen = monProductionDiscount(p, sys);  // (0.82.2) Zha'Ren Foundry (Roh'Dhna monument): 2 cheaper in its system
    discount += zhaRen;
    const int costCap = dsCostCap_;  // Maximus (Dih-Mohn flagship): a combined cost limit
    discount += dsDiscount_;  // Moult, Brood Pod, Obsessive Designs (Discordant Stars)
    discount += dsDiscount2_;  // Industry Secrets (Discordant Stars)
    dsDiscount2_ = 0;
    // which unit types may be produced (ships only / Umbat: cost 4 or less)
    int typeMask = dsTypeMask_;  // (Obsessive Designs: the new design only)
    // Combat Drones (Mirveda, Discordant Stars): no infantry from their space docks
    if (!typeMask && (G.modules & kModDiscordant) && fac(p, "mirveda") && !anyPlanetGFFor(G, p))
        typeMask = ((1 << kUnitTypes) - 1) & ~(1 << int(UnitType::Infantry));
    if (shipsOnly || maxUnitCost_ > 0)
        for (int t = 0; t < kUnitTypes; ++t) {
            if (shipsOnly && !isShip(UnitType(t))) continue;
            if (maxUnitCost_ > 0 && unitCost2(G, p, UnitType(t)) > 2 * maxUnitCost_) continue;
            typeMask |= 1 << t;
        }
    const bool molds = commanderUsable(G, p, "cabal") && !shipsOnly;  // That Which Molds Flesh: +2 fighters / infantry
    Decision d;
    d.player = p;
    d.kind = DecisionKind::Produce;
    d.tag = Tag::Production;
    d.prompt = shipsOnly ? (capacityLimit > 1 ? "Produce up to " + std::to_string(capacityLimit) + " ships in " : std::string("Produce 1 ship in ")) + sysName(sys)
                         : "Produce units in " + sysName(sys) + "?";
    d.context = "Up to " + std::to_string(capacityLimit) + " units." +
                (lawInPlay(G, "conscription") ? " Regulated Conscription: fighters and infantry cost 1 each."
                                              : " Fighters and infantry cost 1 for two.") +
                (discount >= 1000 ? std::string(dsFreeProd_ ? " Everything is free this time (Matriphagy)." : " Everything is free this time (Harrugh Gefhara).")
                 : discount       ? " " + std::to_string(discount) + " cheaper this time."
                                  : std::string());
    d.system = sys;
    d.amount = capacityLimit + (molds ? 2 : 0);
    d.value = discount;
    d.hitMask = typeMask;
    if (maxUnitCost_ > 0) d.context += " Only units that cost 4 or less.";
    if (zhaRen > 0 && discount < 1000) d.context += " (" + monName(monumentIndex("rohdhna")) + ": 2 of that.)";
    if (costCap > 0) d.context += " Their combined cost is " + std::to_string(costCap) + " or less.";
    d.costCap = costCap;
    if (molds) d.context += " That Which Molds Flesh: 2 fighters / infantry don't count against the limit.";
    if (G.fixes >= 14) d.context += " Ships beyond your fleet pool are removed afterwards - you choose which.";
    if (breakthroughIs(G, p, "sol"))
        d.context += " Bellum Gloriosum: ground forces and fighters up to the capacity of the ships you produce don't count.";
    if (amalgamationSavings(G, p, std::vector<int>(kUnitTypes, 20).data()) > 0)
        d.context += " Amalgamation: your captured units can pay for units of their type.";
    const Game* gp = &G;
    // Contractual Obligations (0.44.5, fixes 9): 1 unit must be produced when one fits and can be paid
    bool must = false;
    if (G.fixes >= 9 && mustProduce_) {
        for (int t = 0; t < kUnitTypes && !must; ++t) {
            if (shipsOnly && !isShip(UnitType(t))) continue;
            std::vector<int> one(kUnitTypes + 1, 0);
            one[size_t(t)] = 1;
            one[kUnitTypes] = -1;
            if (!checkProducePlan(G, p, sys, one, capacityLimit, typeMask).empty()) continue;
            int c[kUnitTypes] = {};
            c[t] = 1;
            if (std::max(0, productionCost(G, p, c) - discount) + terrafactoryExtra(G, p, sys, c) <= spendable(G, p, false)) must = true;
        }
        if (must) d.context += " You must produce 1.";
    }
    d.mustProduce = must;
    // (0.61.1, fixes 32 - owner 2026-11-18 W19) LRR 23.4a: units past the reinforcements come back off the board (asked after paying)
    d.reclaim = G.fixes >= 32;
    if (d.reclaim) {
        std::string out;
        for (int t = 0; t < kUnitTypes; ++t)
            if (!isStructure(UnitType(t)) && unitsAvailable(G, p, UnitType(t)) == 0 && reclaimable(G, p, UnitType(t)) > 0)
                out += std::string(out.empty() ? "" : ", ") + unitTypeName(UnitType(t), true);
        if (!out.empty()) d.context += " None left: " + out + " - you may take yours off the board to place them here (Living Rules 23.4a).";
    }
    // (0.89.88) The Flesh Cathedral: "You may spend captured infantry as if they were resources when producing units on this planet."
    const int cathedral = monumentsOn() && tfOn() ? cathedralInfantry(G, p, sys) : 0;
    if (cathedral > 0) d.context += " The Flesh Cathedral: your " + std::to_string(cathedral) + " captured infantry can pay as resources.";
    // (0.90.02, owner 2026-11-29 22:20: building from captured units in Twilight's Fall) the words only - the rule is unchanged
    if (tfOn() && discount < 1000 && !G.players[size_t(p)].captured.empty() && facAb(G, p, "cabal", tfa::Amalgamation))
        d.context += " Amalgamation: each captured unit pays for 1 unit of its type you produce.";
    d.validate = [gp, p, sys, capacityLimit, discount, shipsOnly, typeMask, costCap, must, cathedral](const Answer& a) -> std::string {
        std::string e = checkProducePlan(*gp, p, sys, a.data, capacityLimit, typeMask, false, gp->fixes >= 32);
        if (!e.empty()) return e;
        int counts[kUnitTypes];
        int total = 0;
        for (int t = 0; t < kUnitTypes; ++t) {
            counts[t] = a.data[t];
            total += counts[t];
            if (shipsOnly && counts[t] && !isShip(UnitType(t))) return "Only ships can be produced here.";
        }
        if (must && total == 0) return "Contractual Obligations: you must produce 1 ship.";
        if (costCap > 0 && unitsCostValue(*gp, p, counts) > costCap) return "Their combined cost can't be more than " + std::to_string(costCap) + ".";
        int cost = std::max(0, productionCost(*gp, p, counts) - discount - amalgamationSavings(*gp, p, counts)) + terrafactoryExtra(*gp, p, sys, counts);
        if (cost > spendable(*gp, p, false) + cathedral) return "You can't afford that (" + std::to_string(cost) + " resources).";
        return "";
    };
    Answer a = E.ask(std::move(d));
    int counts[kUnitTypes];
    int total = 0;
    for (int t = 0; t < kUnitTypes; ++t) {
        counts[t] = a.data[t];
        total += counts[t];
    }
    if (total == 0) {
        G.fx.swapPlanet = -1;
        return;
    }
    const int saved = discount >= 1000 ? 0 : amalgamation(p, sys, counts);  // Vuil'raith: captured units pay
    int cost = std::max(0, productionCost(G, p, counts) - discount - saved) + terrafactoryExtra(G, p, sys, counts);
    if (cathedral > 0 && cost > 0) cost -= tfmCathedralSpend(p, sys, cost);  // (0.89.88) The Flesh Cathedral
    // Privateer (Florzen mech, Discordant Stars): the mechs' part may be paid with influence
    const int infl = (G.modules & kModDiscordant) && cost > 0 && counts[int(UnitType::Mech)] ? dsPrivateer(p, counts, cost) : 0;
    if (!pay(p, cost - infl, false, "production", false, infl)) {
        G.fx.swapPlanet = -1;
        return;
    }
    // (0.91.17, pull request #17) where the new ground forces go: one planet, or groups of [planet, infantry, mech] split between
    // the destinations. (0.91.15's split - kProduceSplit, then a question per planet below - only in games at rules level 60.)
    const bool oldSplit = a.data.size() == size_t(kUnitTypes) + 1 && a.data[kUnitTypes] == kProduceSplit;
    std::vector<GfDrop> drops = oldSplit ? std::vector<GfDrop>{} : producedGroundForces(a.data);
    if (counts[int(UnitType::Flagship)] && commanderUsable(G, p, "nomad")) say(p, pn(p) + "'s flagship costs nothing (Navarch Feng).", sys);
    reclaimForPlacement(p, counts, sys);  // (fixes 32, LRR 23.4a: the player picks the units that come back off the board)
    const int overBefore = capacityOverflow(G, p, sys);  // (0.82.3 Corsairs' Cove: what may stay over the capacity)
    Force made;
    // (fixes 60, GitHub #16 - 0.91.15 only) the new ground forces split between the producing planets: one question per planet but
    // the last. Kept so the games that used it replay the same.
    std::vector<std::pair<int, int>> gfSplit[kUnitTypes];  // per ground-force type: (planet, count)
    if (oldSplit) {
        const std::vector<int> pls = producePlanets(G, p, sys);
        int most = -1, mostN = -1;
        for (UnitType ut : {UnitType::Infantry, UnitType::Mech}) {
            int left = counts[int(ut)];
            for (size_t k = 0; k < pls.size() && left > 0; ++k) {
                int n = left;
                if (k + 1 < pls.size()) {
                    std::vector<Option> opts;
                    for (int c = left; c >= 0; --c) opts.push_back({c, std::to_string(c), ""});
                    n = pick(p, Tag::Production, "How many of the new " + std::string(unitTypeName(ut, left != 1)) + " go to " + planetName(pls[k]) + "?",
                             opts, std::to_string(left) + " to place; the rest go to the next planet" + (k + 2 < pls.size() ? "s." : " (" + planetName(pls.back()) + ")."));
                    n = std::max(0, std::min(left, n));
                }
                if (n > 0) gfSplit[int(ut)].push_back({pls[k], n});
                left -= n;
            }
        }
        for (int x : pls) {
            int n = 0;
            for (UnitType ut : {UnitType::Infantry, UnitType::Mech})
                for (const auto& [pl, k] : gfSplit[int(ut)]) n += pl == x ? k : 0;
            if (n > mostN) most = x, mostN = n;
        }
        // the planet with the most new ground forces stood for "where they went" (Trilossa Aun Mirik, Lakoe's Roots)
        drops = {GfDrop{most, counts[int(UnitType::Infantry)], counts[int(UnitType::Mech)]}};
    }
    for (int t = 0; t < kUnitTypes; ++t) {
        if (!counts[t]) continue;
        UnitType ut = UnitType(t);
        made.add(ut, counts[t]);
        if (isGroundForce(ut)) {  // (in the order of the unit types, as before: infantry, then mechs)
            if (oldSplit) {
                for (const auto& [pl, k] : gfSplit[t]) addUnits(p, ut, k, sys, pl);
                continue;
            }
            for (const GfDrop& d : drops)
                if (const int k = ut == UnitType::Infantry ? d.inf : d.mech; k > 0) addUnits(p, ut, k, sys, d.planet);
            continue;
        }
        addUnits(p, ut, counts[t], sys, -1);
    }
    std::string where;  // (0.91.17) the ground forces' planets, when they are split
    if (!oldSplit && drops.size() > 1)
        for (const GfDrop& d : drops) {
            Force f;
            f.add(UnitType::Infantry, d.inf);
            f.add(UnitType::Mech, d.mech);
            where += std::string(where.empty() ? "" : ", ") + unitList(f, &G, p) + (d.planet >= 0 ? " on " + planetName(d.planet) : " in space");
        }
    event(EventKind::Produce, p,
          pn(p) + " produces " + unitList(made, &G, p) + " in " + sysName(sys) + (where.empty() ? "" : " (" + where + ")") +
              (viaWarfare ? " (Warfare)" : "") + ".",
          sys);
    if (monumentsOn()) coveTake(p, sys, counts[int(UnitType::Fighter)], overBefore);  // (0.82.3) Corsairs' Cove (Florzen monument)
    removeExcessCapacity(p, sys);
    if (G.fixes >= 27) checkFloatingFactories(sys);  // (fixes 27, the Saar review: ships produced beside a lone floating factory)
    afterProduction3(p, sys, made);  // Rowl Sarrig; Hegemonic Trade Policy ends
    afterProduction4(p, sys, made, drops);  // Tungstantus, Trilossa Aun Mirik
    btProduced(p, sys, counts);                 // Auto-Factories (Thunder's Edge)
    if (tfOn()) tfProduced(p, sys, counts, drops);  // (0.89.0) Production Biomes, Lakoe's Roots
    if (monumentsOn()) monProduced(p, sys, made);  // (0.82.2) Anvil of Atlas (Axis monument)
    if (G.modules & kModDiscordant) dsAfterProduction(p, sys);  // Rond Bri'ay
    if (G.modules & kModDiscordant) ds4Produced(p, sys, made);  // Cloaked Fleets, Walik
    if (G.modules & kModDiscordant) ds5Produced(p, sys, made);  // Rally to the Cause, the Lady or the Lord
    if (G.modules & kModDiscordant) ds7Produced(p, sys, made);  // Parallel Production, Tioleombp
    theIcon(p, sys, counts);                    // The Icon (Last Bastion breakthrough)
    phantomProduced(p, sys, counts);            // Homesick Phantom (Crimson hero)
    yinSpinner(p, sys);
    // (fixes 26, the Muaat review - owner 2026-11-12) the original Magmus Reactor (games without the Codex / Thunder's
    // Edge): "After 1 or more of your units use PRODUCTION in a system that either contains a war sun or is adjacent to a
    // supernova, gain 1 trade good." (not after another ability's production - Umbat, Sling Relay...)
    if (magmusOriginal(G) && !notProductionAbility_ && ownsTechKey(G, p, "mr")) {
        const SystemState& ms = G.systems[size_t(sys)];
        bool warSun = false, nova = false;
        for (int q = 0; q < kSides; ++q) warSun = warSun || ms.space[size_t(q)].count(UnitType::WarSun) > 0;
        for (int16_t a2 : ms.adj) nova = nova || (G.systems[size_t(a2)].d().anomalies & kSupernova);
        if (warSun || nova) {
            say(p, pn(p) + " gains 1 trade good (Magmus Reactor).", sys);
            gainTG(p, 1);
        }
    }
    if (shipsOnly) return;
    absolProduced(p, sys, counts);  // (0.81.0) Absol's Prophecy of Ixth: returned / taken
    // Prophecy of Ixth: lost unless 2 or more fighters were produced.
    if (lawOwner(G, "prophecy") == p && counts[int(UnitType::Fighter)] < 2)
        for (size_t i = 0; i < G.laws.size(); ++i)
            if (!std::strcmp(kAgendas[G.laws[i].agenda].key, "prophecy")) {
                discardLaw(int(i), "fewer than 2 fighters produced");
                break;
            }
    // Self-Assembly Routines: place a mech on a planet you control in this system.
    // (0.44.8, fixes 12: only after the PRODUCTION ability - not an ability's own production; no Demilitarized Zone)
    if (techReady(p, "sar") && unitsForPlacement(G, p, UnitType::Mech) > 0 && !(G.fixes >= 12 && notProductionAbility_)) {
        std::vector<Option> opts;
        for (int16_t x : G.systems[sys].planets)
            if (G.planets[x].owner == p && !(G.fixes >= 12 && isDMZ(G, x))) opts.push_back({x, planetName(x), ""});
        if (!opts.empty()) {
            opts.push_back({-1, "Don't use it", ""});
            int x = pick(p, Tag::UseTech, "Exhaust Self-Assembly Routines to place a mech?", opts, "", false, true);
            if (x >= 0) {
                exhaustTech(p, "sar");
                addUnits(p, UnitType::Mech, 1, sys, x);
                say(p, pn(p) + " places a mech on " + planetName(x) + ".", sys);
            }
        }
    }
}

// Magen Defense Grid Omega (Codex, 0.31.0): when any player activates a system with your structures, 1 infantry
// from your reinforcements joins each of them. (0.44.8, fixes 12: called before the "after activation" effects
// such as Minister of Peace; the Cheiran's Byssus mechs count; structures in space - floating factories, carried
// structures - get theirs in the space area as far as capacity allows)
void Rules::magenActivation(int sys) {
    if (!codexOn(G)) return;
    const bool v12 = G.fixes >= 12;
    for (int q = 0; q < G.numPlayers; ++q) {
        if (!owns(q, "md_base") || G.players[q].eliminated) continue;
        for (int16_t x : G.systems[sys].planets) {
            int s = G.planets[x].units[q].structures();
            if (v12 && (G.modules & kModDiscordant) && G.planets[x].owner == q && fac(q, "cheiran"))
                s += G.planets[x].units[q].count(UnitType::Mech);
            const int n = std::min(s, unitsAvailable(G, q, UnitType::Infantry));
            if (n <= 0) continue;
            addUnits(q, UnitType::Infantry, n, sys, x);
            say(q, pn(q) + " places " + std::to_string(n) + " infantry on " + planetName(x) + " (Magen Defense Grid).", sys);
        }
        if (v12) {
            const int s = G.systems[sys].space[q].structures();
            const int room = shipCapacity(G, q, sys) - transportedInSpace(G, q, sys);
            const int n = std::min({s, room, unitsAvailable(G, q, UnitType::Infantry)});
            if (n > 0) {
                addUnits(q, UnitType::Infantry, n, sys, -1);
                say(q, pn(q) + " places " + std::to_string(n) + " infantry in space in " + sysName(sys) + " (Magen Defense Grid).", sys);
            }
        }
    }
}

// Integrated Economy: after gaining a planet, produce there up to its resource value.
void Rules::integratedEconomy(int p, int planet) {
    if (!owns(p, "ie")) return;
    int budget = planetResources(G, planet);
    if (budget <= 0) return;
    const int sys = G.planets[planet].system;
    Decision d;
    d.player = p;
    d.kind = DecisionKind::Produce;
    d.tag = Tag::Production;
    d.prompt = "Integrated Economy: produce on " + planetName(planet) + "?";
    d.context = "Units with a combined cost of up to " + std::to_string(budget) + ". Ground forces go on " + planetName(planet) + ".";
    d.system = sys;
    d.amount = 20;
    d.planet = planet;
    d.costCap = budget;  // 0.43.0 (debug passes): the bots didn't know the limit (and had answers turned down)
    d.reclaim = G.fixes >= 32;  // (0.61.1: LRR 23.4a)
    const Game* gp = &G;
    struct NoSarween {  // 0.44.5 (fixes 9): Integrated Economy isn't the PRODUCTION ability - no Sarween Tools
        Game& g;
        bool prev;
        NoSarween(Game& gg, bool on) : g(gg), prev(gg.fx.noSarween) { if (on) g.fx.noSarween = true; }
        ~NoSarween() { g.fx.noSarween = prev; }
    } noSarween(G, G.fixes >= 9);
    d.validate = [gp, p, sys, planet, budget](const Answer& a) -> std::string {
        if (a.data.size() != size_t(kUnitTypes) + 1) return "Bad answer.";
        int counts[kUnitTypes];
        bool gf = false;
        for (int t = 0; t < kUnitTypes; ++t) {
            counts[t] = a.data[t];
            if (counts[t] < 0) return "Bad count.";
            if (counts[t] && isStructure(UnitType(t))) return "Structures can't be produced.";
            if (counts[t] && unitDef(*gp, p, UnitType(t)).cost2 <= 0) return "That unit can't be produced.";
            if (counts[t] > (gp->fixes >= 32 ? unitsPlaceable(*gp, p, UnitType(t)) : unitsAvailable(*gp, p, UnitType(t))))
                return "Not enough units left in your supply.";
            if (counts[t] && isShip(UnitType(t)) && blockaded(*gp, p, sys) && !gp->fx.noBlockade &&
                !(breakthroughsOn(*gp) && breakthroughIs(*gp, p, "dihmohn")))  // (Exodus Engineering, 0.43.0)
                return "Blockaded: no ships can be produced here.";
            if (counts[t] && isGroundForce(UnitType(t))) gf = true;
        }
        if (gf && a.data[kUnitTypes] != planet) return "Ground forces go on " + std::string(kPlanets[gp->planets[planet].def].name) + ".";
        int cost = productionCost(*gp, p, counts);
        // (0.43.0: the combined cost is the units' cost - Sarween Tools lowers what you pay, not the cost; fixes >= 2)
        if (unitsCostValue(*gp, p, counts) > budget) return "Total cost is limited to " + std::to_string(budget) + ".";
        if (cost > spendable(*gp, p, false)) return "You can't afford that.";
        return "";
    };
    Answer a = E.ask(std::move(d));
    int counts[kUnitTypes];
    int total = 0;
    for (int t = 0; t < kUnitTypes; ++t) {
        counts[t] = a.data[t];
        total += counts[t];
    }
    if (!total) return;
    if (!pay(p, productionCost(G, p, counts), false, "Integrated Economy", false)) return;
    reclaimForPlacement(p, counts, sys);  // (fixes 32, LRR 23.4a)
    Force made;
    for (int t = 0; t < kUnitTypes; ++t)
        if (counts[t]) {
            made.add(UnitType(t), counts[t]);
            addUnits(p, UnitType(t), counts[t], sys, isGroundForce(UnitType(t)) ? planet : -1);
        }
    event(EventKind::Produce, p, pn(p) + " produces " + unitList(made, &G, p) + " on " + planetName(planet) + " (Integrated Economy).", sys);
    // (fixes 49) Lakoe's Roots: "When this unit is produced" / The Sharpened Edge: "When your flagship is placed"
    if (tfOn() && G.fixes >= 49 && (counts[int(UnitType::Mech)] > 0 || counts[int(UnitType::Flagship)] > 0)) {
        const bool prev = notProductionAbility_;
        notProductionAbility_ = true;  // (not a unit's PRODUCTION: no Production Biomes)
        tfProduced(p, sys, counts, {GfDrop{planet, counts[int(UnitType::Infantry)], counts[int(UnitType::Mech)]}});
        notProductionAbility_ = prev;
    }
    if (((G.modules & kModThundersEdge) || (tfOn() && G.fixes >= 46)) && G.fixes >= 24) phantomProduced(p, sys, counts);  // Homesick Phantom
    enforceFleetLimit(p);
    removeExcessCapacity(p, sys);
}

// Space cannon defense against the ground forces p committed to planet pl (LRR 49.3) - the invasion's step 3, also for Contagion (fixes 28)
void Rules::cannonDefense(int p, int sys, int pl, bool matriarch) {
    // (0.87.0) Commando I / II (Qhet): "Units cannot use SPACE CANNON against this unit." - nothing else landing: nobody fires
    int targets = (1 << int(UnitType::Infantry)) | (1 << int(UnitType::Mech)) | (matriarch ? 1 << int(UnitType::Fighter) : 0);
    if (brOn() && qhetCommando(G, p)) {
        targets &= ~(1 << int(UnitType::Infantry));
        bool any = false;
        for (int t = 0; t < kUnitTypes; ++t)
            if (((targets >> t) & 1) && G.planets[size_t(pl)].units[size_t(p)].n[t]) any = true;
        if (!any) return;
    }
    for (int q = 0; q < G.numPlayers; ++q) {
        if (q == p || (scarAt(G, sys) && !ignoresScars(G, q))) continue;  // (0.44.4: the Nivyn ignore the scar)
        Force guns;
        const Force& f = G.planets[pl].units[q];
        for (int t = 0; t < kUnitTypes && !quietusAt(G, q, sys); ++t) {  // (the Quietus: no unit abilities)
            if (!f.n[t] || unitDef(G, q, UnitType(t)).cannon <= 0) continue;
            if (disabled_ && UnitType(t) == UnitType::PDS) continue;  // Disable
            guns.add(UnitType(t), f.n[t]);
        }
        const int ul = G.planets[pl].ulHero && G.planets[pl].owner == q ? 3
                       : sys == G.mecatol() && G.planets[pl].owner == q && custodiaMecatol(G, q) ? 1  // Custodian's Favour
                                                                                                  : 0;  // Ul the Progenitor
        if (G.fx.bypass == p) continue;  // Combinatorial Bypass (Discordant Stars): no space cannon against this invasion
        if (G.modules & kModDiscordant) dsCannonLimit(q, p, guns);  // Starfall Gunnery
        // Dhonraz Installations (Gledge breakthrough, 0.44.4 fixes 8): their station planet's Space Cannon 5 defends it too
        const int dhonraz = G.fixes >= 8 && (G.modules & kModDiscordant) && G.planets[pl].owner == q && breakthroughIs(G, q, "gledge") &&
                                    stationFor(G, q, pl) && !quietusAt(G, q, sys)
                                ? 1
                                : 0;
        if (guns.empty() && !ul && !dhonraz) continue;
        if (!yesNo(q, Tag::SpaceCannonFire, "Fire space cannon at the forces landing on " + planetName(pl) + "?",
                   "Space cannon defense."))
            continue;
        const bool converge = tfOn() && tfConverge(q, p, sys, true);  // (0.89.0) Converge: hits on mechs first
        int mod = owns(p, "amd") ? -1 : 0;
        mod += classifiedWeapons(q, sys, guns.total());  // Uncharted Space (0.33.0)
        mod += assail(q, p);                              // Assail (Thunder's Edge)
        if (G.modules & kModDiscordant) mod += dsAbilityMod(q);
        RollMods galvDice;  // Galvanize: 1 more die each
        for (int t = 0; t < kUnitTypes; ++t) galvDice.extraDice[t] = guns.n[t] ? std::min(f.galv[t], f.n[t]) : 0;
        if (G.modules & kModDiscordant) wraegRoll29(q, p, sys, guns, RollKind::Cannon, &galvDice);  // (fixes 29: Suldhan Wraeg, Nivyn agent)
        RollResult r = rollUnits(q, guns, RollKind::Cannon, mod, abilityDice(q, sys), 0, &galvDice);
        if (ul) addDice(r, ul, 5 - mod);
        if (dhonraz) addDice(r, dhonraz, 5 - mod);
        reportRoll(q, sys, "Space cannon defense", r);
        afterUnitRoll(q, p, sys, r, "space cannon");
        if (r.hits > 0 && !classified_ && !((G.modules & kModDiscordant) && flagshipAbility(G, q, "kolume") && flagshipIn(G, q, sys)) &&
            !(dsbtOn(q, "veldyr") && (anomaliesFor(G, q, sys) & kNebula))) {
            WinCtx w;
            w.w = Win::BeforeCannonHits;
            w.a = p;
            w.b = q;
            w.sys = sys;
            w.value = r.hits;
            if (cardHas(window(w), "mjets")) r.hits = eventOn(G, kEvWild) ? 0 : r.hits - 1;  // (Wild, Wild Galaxy: all)
        }
        const int mask = targets;
        if (converge && r.hits && G.planets[size_t(pl)].units[size_t(p)].count(UnitType::Mech)) {
            const int mechs = 1 << int(UnitType::Mech);
            const int first = std::min(r.hits, maxAbsorbableHits(G, p, sys, pl, mechs));
            if (first > 0) assignHits(p, sys, pl, first, mechs, "space cannon defense", q);
            r.hits -= first;
        }
        if (r.hits) assignHits(p, sys, pl, r.hits, mask, "space cannon defense", q);
    }
    // Thunder's Edge (0.34.0): neutral PDS on the planet always fire
    Force nguns;
    for (int t = 0; t < kUnitTypes; ++t)
        if (G.planets[pl].units[kNeutral].n[t] && unitDef(G, kNeutral, UnitType(t)).cannon > 0 && !(disabled_ && UnitType(t) == UnitType::PDS))
            nguns.add(UnitType(t), G.planets[pl].units[kNeutral].n[t]);
    if (!nguns.empty() && G.planets[pl].units[p].groundForces() > 0 && !scarAt(G, sys)) {
        RollResult r = rollUnits(kNeutral, nguns, RollKind::Cannon, owns(p, "amd") ? -1 : 0, 0);
        reportRoll(kNeutral, sys, "Space cannon defense", r);
        afterUnitRoll(kNeutral, p, sys, r, "space cannon");
        if (r.hits > 0) {
            WinCtx w;
            w.w = Win::BeforeCannonHits;
            w.a = p;
            w.b = kNeutral;
            w.sys = sys;
            w.value = r.hits;
            if (cardHas(window(w), "mjets")) r.hits = eventOn(G, kEvWild) ? 0 : r.hits - 1;  // (Wild, Wild Galaxy: all)
        }
        const int mask = targets;
        if (r.hits > 0) assignHits(p, sys, pl, r.hits, mask, "space cannon defense", kNeutral);
    }
}

}  // namespace ti
