FALLEN IMPERIUM - for Windows, the Steam Deck and the Miyoo Mini Plus
(an unofficial fan project of Twilight Imperium)
Not affiliated with or endorsed by Asmodee or Fantasy Flight Games.
Version 0.92.01 - Beta

NEW IN 0.92.01 - the Monuments screen
  - Monuments (Monuments+): the right side of the screen was a jumble, the
    wide card squeezed into a narrow column. The card now stands upright
    there: its picture, where it may stand and all of its text, with whose
    it is and where it stands below. The list shows the whole names.
  - The same fault with breakthroughs, in Technology & Breakthroughs and in
    Your cards: the card fills the column and shows all of its text.
  - Your cards: a stray character in the kind line of the plots, the
    Olradin policies and the Oceanbound cards is gone.

NEW IN 0.92.0 - saved games by name, and the Firmament's other side
  (0.92.0 also brings everything of 0.91.73 - 0.91.77 below: the new look
  of every screen, the fixes from the GitHub reports and the mouse fixes.)
  - Saved games: MENU > Saved games keeps the game you are in under a name
    of your own. Load one there or with Load game on the title screen;
    rename, save over and delete them in the same place. The list shows
    who you play, the round, everyone's points and when it was saved. A
    named save stays as it was when you play on from it.
  - Your game still saves itself after every answer, as always, and
    Continue game goes on from there - the title now says which game that
    is. When a new or a loaded game takes its place, it is kept in the
    list by itself (the last three; rename one to keep it for good). So
    starting a new game no longer loses the old one.
  - Casual games and Twilight's Fall have named saves. Leagues, the
    tutorial and online games keep their own save, as before.
  - The files are in the folder "saves" beside your profile (Windows:
    Saved Games\Fallen Imperium\saves).
  - The Firmament (Thunder's Edge): their faction overview has two sides.
    Tab, or a click at the lower left, turns the table to the Obsidian:
    leaders, flagship and mech, abilities, technologies, home planets,
    promissory note and plots. The other way round once they have turned.
    Another player's face-down plots stay face down there.

NEW IN 0.91.77 - mouse fixes
  - Faction overview: a click opens the Faction Pieces corner. The game's
    own buttons under the screen caught it. No screen over the game lets
    clicks through to them any more.
  - Your turn: the list of component actions stays open when the mouse
    moves away from its button. A click on another button of the row
    closes it and does that action.
  - Looking at the map with Tab, on your turn or someone else's: the
    pinned objectives stay on screen, and X opens all of them.
  - Rules Reference: the mouse wheel scrolls the side the pointer is on,
    the list of topics or the page. A click on a topic opens it, and the
    sections, the books and the search can be clicked while you read. A
    click on the page's words no longer jumps to a related topic.

NEW IN 0.91.75 - a new look, and fixes from the GitHub reports
  THE NEW LOOK (Windows and the Steam Deck; the Miyoo Mini Plus keeps
  its own screens)
  - Every screen is new: the title, New Game, the Career, online games,
    the map, the strategy cards, voting, research, combat, negotiations,
    your cards, the faction overview, the Rules Codex, options and the
    end of the game. The cards themselves are the ones you know.
  - New keys: N opens Negotiations, F the faction overview, F1 the Rules
    Reference. Like every key they can be changed in Options > Controls,
    and the key pictures on the screen follow your choice.
  - A card played by someone stands in the middle of the screen, with
    what happened under it. Tab shows the map; Tab again brings the card
    back.
  - Tutorial, Rules and Credits are at the top right of the title
    screen. Point at the Tileset row to see example tiles.
  - The Classic tileset's skies were painted again: no more parts of the
    printed tile in the background, sharp red corners on anomalies, and
    the fan-made systems that were black have their own sky (GitHub #44,
    #46 and #49).
  - The flagship's wireframe has lines inside it, like the other ships.
  FIXES
  - Computer players keep Bribery and Distinguished Councilor unless the
    extra votes change who wins, and spend only the trade goods it
    takes. Ancient Burial Sites goes to someone with ready cultural
    planets, or stays in hand (GitHub #42).
  - Eye of Vogul: its two ships no longer use up the extra movement of
    the Ionian Fuel Refinery or Gravity Drive, so another ship can take
    it. More ships of the same kind may come along the normal way
    (GitHub #43).
  - Thunder's Edge no longer removes the frontier token of the system it
    is placed in. It can still be explored (GitHub #45).
  - The Naalu can take a mech along with Foresight (GitHub #48). The
    Nomad's Field Marshal Mercer had the same fault with mechs.
  - Impactor I infantry must land on the planet they bombarded. The
    landing screen says how many, and won't send them elsewhere (GitHub
    #50).
  - The Zelian hero's line in the log names the system it destroyed
    (GitHub #41).
  - Captain Mendosa (Clan of Saar): when Gravity Drive could also bring
    the flagship, the game used that up and never used him. Now he takes
    one ship and Gravity Drive another. A carrier he speeds up can pick
    up units on its way.
  - Lists of planets show what each planet is worth, for example when
    Anti-Intellectual Revolution makes you exhaust some (GitHub #51).
  - "Since your last turn": after its replay your turn begins. It went
    back to the list, where Space only started the replay again.
  - The end of a Career game says the right place: a win reads 1st, not
    0th (GitHub #47).
  - The rule fixes (#43, #45, #48, #50, Captain Mendosa) apply to games
    started in 0.91.75; saved games carry on as they were. In an online
    game everyone needs 0.91.75.
  Thanks to everyone who reported these.

NEW IN 0.91.71 - the title screen uses the whole widescreen
  - On a widescreen (16:9, or the Steam Deck's 16:10) the Classic
    title screen filled only the middle, with black bars at the sides.
    It now fills the whole screen, as the other tilesets' titles do.
  - On a widescreen, the title's Credits, Tutorial and Rules sit in the
    screen's own corners instead of inside the old 4:3 middle, so Rules
    is no longer hidden behind the tile examples (every tileset).

NEW IN 0.91.69 - no freeze on a computer that has been on for weeks
  - On a computer that had been running for 25 to 50 days without a
    restart, a game froze at its first event. It now plays normally
    however long the computer has been on. Thanks to nellthu for the
    fix (GitHub #40).

NEW IN 0.91.67 - fixes from the GitHub reports
  - The Naalu have their own mech, the Iconoclast. It showed as the
    factionless mech (GitHub #31).
  - Skipping a cutscene hands the game straight back. After the
    custodians scene or the War Sun scene was skipped, the game
    waited out the rest of the scene's time (GitHub #32).
  - When you play Spy, your log names the card you took; when Spy is
    played on you, your log names the card you lost. Nobody else's
    log shows it (GitHub #33).
  - The faction draft shows every faction's whole description and
    full name. Long names are shortened to their first word where
    space is tight, and twelve faction summaries that ended in "..."
    are complete again. The New Game and online faction pickers use a
    smaller size for the longer ones (GitHub #34 and #37).
  - A war sun produced with Freelancers or Salvage Operations unlocks
    Magmus, the Muaat commander (GitHub #35).
  - A technology purged with the Mystic Library (or let go by
    Blessing of the Ancients) can't be researched or gained again
    (GitHub #36).
  - The secret objective choice at the start shows each card's whole
    text, in a smaller size when it is long. Become the Gatekeeper
    was cut off (GitHub #38).
  - The two rule fixes (#35, #36) apply to games started in 0.91.67;
    saved games carry on as they were.

NEW IN 0.91.65 - the Classic tileset
  - A new tileset, Classic: the real Twilight Imperium tiles, redrawn in
    high definition. Every system's background is painted from its
    printed tile - the same clouds, colours and stars, sharp at any
    size - and drifts slowly. Every planet is a turning globe painted
    from its printed picture: Mecatol Rex grey, Hope's End wrapped in
    its red-orange cloud. The planets sit where they do in the other
    tilesets.
  - Planets printed large on their tiles (Mecatol Rex, Hope's End,
    Primor, Elysium and others) are drawn at Mecatol Rex's size.
  - Gravity rifts and supernovas turn, nebulas and asteroid fields
    drift, and the alpha and beta wormholes show their printed swirls.
  - Classic is now the main tileset. The Tilesets menu goes Classic,
    Retrowave, Voidfall, Artificial, Cosmic Hatred. Simplistic is gone
    from the list; if you had chosen it, you start in Classic. (The
    simple drawn tiles still show if the art files are missing.)
  - A title screen of its own: Mecatol Rex rising under the menu at
    dawn, turning slowly, its cities glowing gold on the night side,
    the printed tiles' cyan half-rings turning round it. The menus take
    the tiles' navy, gold and cyan. The New Game screen has it too.
  - Credits: Classic tileset art (c) Fantasy Flight Games, supplied by
    Async, redesigned by Warchem.

NEW IN 0.91.63 - fairer bots, and fewer ways to game them
  - Hard and up no longer pounce on every opening. Against a player
    they're on good terms with (a promise or a promissory note between
    them, or friendly), they leave it alone. Against a player they're on
    neutral terms with, they may make a demand instead: pay a trade good
    or two, or they take the open planet or attack the lone fleet. If
    you refuse, they may well follow through. They attack straight
    away only if that player attacked them, broke a promise to them,
    made them pay under a threat, or is close to winning. The A.I.
    level doesn't do any of this: it plays only to win.
  - A computer player's answer to your offer can't be undone any more,
    the same as dice. Offering, undoing and offering again got round the
    two-offer limit and showed exactly what it would accept.
  - Normal and up now value your promises by your record, as the A.I.
    level already did: every promise you've broken makes your word
    worth less (Normal half as much), and one broken to that player
    halves it again.
  - A computer player won't lend to you again if you didn't pay it back.
  - Hard and up keep a ship at home, from round 3, while someone
    they aren't on good terms with has ships within two systems. In
    test games, homes left open fell from 13-17% of rounds to about 9%.
  - In head-to-head test games none of these changes made the bots
    win more or less often: they play as well, but are harder to game.
  - Fixed: in Twilight's Fall, a computer player with no ships away
    from home could pick Flock Migration over and over and never move
    on.

NEW IN 0.91.61 - difficulty levels that play differently
  - Easy now makes the mistakes a person makes. Now and then it forgets
    to score an objective it has done (it scores it a round later if it
    still can), has a reckless round - it attacks at poor odds and takes
    its last ships out of its home system - or takes a bad trade. It
    never forgets the point that would win it the game, and the
    tutorial's first three rounds stay as they were. In test games Easy
    wins about as often as before.
  - Hard and up now punish mistakes: a fleet left on its own far from
    home, a planet left with no ground forces and no ships, a home system
    with none of its owner's ships in it. Each is worth more to them
    while it lasts, and an open home is a target for an invasion.
  - Normal plans, as before. The New Game menu says what each level does.
  - Computer players now spend fewer turns bringing ships together for
    a planned attack, and more on everything else. In 900 test games
    between the old and new settings, the new one won 52.8% of them.

NEW IN 0.91.59 - invasions planned over several turns
  - From round 3, computer players run invasion campaigns against other
    players' planets: they pick a target near their fleets, build the
    infantry and a carrier for it, bring loaded carriers forward and go
    in once the landing force is ready. Before, their fleets often stood
    next to a planet they wanted with empty carriers and the infantry
    back home. Conquest plans, the points leader and their personality
    decide whose planets they go after; they keep their peace pacts and
    never give up a Support for the Throne point for it.
    Normal does a little of it, Hard and up all of it.

NEW IN 0.91.57 - computer players with a plan
  - Each computer player now picks a way to win: Mecatol Rex and the
    Imperial card, technology and objectives, expansion, conquest of a
    neighbour, or trade and politics. The choice comes from its faction,
    its personality, its part of the map and a roll of the dice, so the
    same faction plays differently from game to game. It changes plans
    when the board changes: no free planets left near home, someone
    else dug in on Mecatol Rex, a weak neighbour, the agendas starting.
    A bot set on conquering you won't sign a peace pact with you.
    Easy has no plans, Normal follows them loosely, Hard and up fully.
  - Politics and Diplomacy are now taken when they're worth it: Politics
    by the players who pick late (the speaker token) and by those with
    room for action cards, Diplomacy by a player whose home or best
    system is in reach of enemy fleets.

NEW IN 0.91.55 - computer players remember your deals
  - Each computer player now remembers what you've had out of it in
    deals, and the memory fades over a few rounds:
      * Its Ceasefire costs more each time you buy it. If you play it
        against them, they won't sell it to you again for a while -
        Warlords and Betrayers never again; Peacekeepers and Merchants
        only hold it against you that round.
      * Once they've sold you their Ceasefire, they keep out of your
        systems instead of walking into it.
      * Each demand they pay makes the next one harder. After two or
        three (four for a Peacekeeper or Merchant) they call your bluff.
        Threats you carried out keep their weight; empty ones lose it.
      * Buying the same note from them over and over no longer makes
        them like you more each time.
      * When their memory is the reason they decline or ask for more,
        they say so ("You've had my Ceasefire twice already..."). The
        offer screen lists it too.
    Easy remembers nothing, Normal only raises its prices, Hard,
    Competitive and the A.I. do all of it.
  - The Enigmatic Device shows in the play areas: on the map and on the
    faction sheet.
  - Twilight's Fall is always played without galactic events: the New
    Game screen no longer offers them for it.

NEW IN 0.91.53 - smarter computer players, part 1
  - Support for the Throne is a pact now, not a reflex. The computer
    players no longer all swap it in round 2: each has its own moment
    for it, depending on its personality, and weighs what it costs -
    holding your card means it can't enter your systems without losing
    the point, so it thinks twice about a neighbour it may need to
    attack, the player on Mecatol Rex or the leader. Peacekeepers and
    Turtlers swap early (your card in their hands keeps you out of
    their systems too); Warlords rarely swap with neighbours; a
    Betrayer swaps early with the player it means to strike. Nobody
    hands a point to a player close to winning.
  - The Swindler, the weakest personality, now treats its own Support
    for the Throne as a shield. In 240 test games it won 17% of the
    time (was 9%; a fair share is 17%).
  - A habits report checks how alike the computer players play in every
    version.

NEW IN 0.91.51 - the Rules Reference, part 2
  - Three more books in the Rules Reference, beside the Living Rules
    Reference 2.0 - L1 / R1 on its list switches between them:
      * Thunder's Edge: the expedition, breakthroughs and synergy, The
        Fracture, neutral units, space stations, entropic scars,
        coexisting, galactic events, setup and the rulebook's
        clarifications (23 topics).
      * Twilight's Fall: the starting draft, splicing, paradigms, edicts
        and the benediction phase, capture, the Veiled Heart variant
        (12 topics).
      * Discordant Stars: each of the 34 factions - abilities, home
        system, units, technologies, promissory note, leaders, mech,
        breakthrough, starting units and pieces - with the official
        clarifications for 17 of them, and the general rulings.
  - Newer rulings on the older topics: Gravity Rift shows Thunder's
    Edge's change (the +1 only once per ship), and Warfare and Abilities
    show its clarifications. Construction and Warfare say which card the
    game uses when Thunder's Edge is on.
  - The question you are answering opens its own page there too: the
    expedition, The Fracture, a splice, an edict, a genome or a paradigm.
  - Search looks through every book.

NEW IN 0.91.49 - the Rules Reference
  - The Living Rules Reference 2.0 is in the game: all 101 topics,
    Complete Setup, the errata and the FAQ. Each topic starts with
    "In short" - one or two plain sentences - then "In this game" when
    the game handles something its own way, then the official text.
  - On the title screen: the holo-codex in the bottom-left corner (an
    open book with a hologram of the galaxy). Click it, or press X.
  - In a game: MENU > Rules Reference opens at the rule for the question
    you are answering (moving ships opens Movement, a battle opens Space
    Combat, voting opens the Agenda Phase ...).
  - In the tutorial every lesson card names its rule: R1 (E on a
    keyboard) - Why? - opens it, and the lesson waits for you. The gold
    GOAL panel names the rule too.
  - Reading: left / right picks a section (A-Z, Turns, Map, Combat,
    Units, Planets, Cards, Strategy, Setup & FAQ), A reads a topic. In a
    topic, left / right and A follow the related topics, L1 / R1 go to
    the previous / next one, Y shows every topic, B goes back. Y on the
    list searches (a word or two: a unit, a card, a term).
  - Thunder's Edge and Discordant Stars rules come in a later version.

NEW IN 0.91.47 - the Tutorial (part 2), and "Since your last turn"
  - Guided first steps: the first time you pick strategy cards, activate
    a system, move, land and build, a gold GOAL panel says exactly what
    to do, and the step must meet it. Y (V on a keyboard) - Show me -
    does it for you. After the first time you are free.
  - Mistake checks: before a choice that would hurt a beginner (every
    ship leaving your home, passing with an objective to score, building
    only fighters) a card says why. A goes back, X does it anyway.
  - The opponents follow a few set moves in rounds 1 to 3: the Hacan
    use Trade early, leave a lone carrier you can attack, and take
    Mecatol Rex in round 3; the Xxcha pick Diplomacy. Nobody attacks
    you before round 4.
  - At the start of round 4 a last card hands the game over: keep
    playing to 10 points, or go back to the menu (it stays saved).
  - MENU > Lessons: START restarts the current round (it asks first).
  - In the tutorial the computer players move slowly and every card
    waits for you.
  - The turn summary is now called "Since your last turn". It opens by
    itself only when you continue a saved game; Options > Game > Since
    your last turn sets it to Never, When it concerns you or Every turn.
    The game's menu always has it.

NEW IN 0.91.45 - the Tutorial (part 1)
  - A Tutorial star in the top-right corner of the title screen: a
    pulsar with the Sol, Hacan and Xxcha emblems circling it. Click it,
    or press Y (V on a keyboard), to play a real 3-player game that
    teaches as it goes: the Federation of Sol against the Hacan and the
    Xxcha (Easy computer players), always on the same map.
  - 24 lesson cards: each comes up the first time its moment happens
    (your first strategy card pick, your first move, your first battle,
    your first vote ...). The part of the screen it talks about is
    ringed in gold. A closes a card; X turns the lessons off for that
    game (it asks first). MENU > Lessons reads them again.
  - The tutorial keeps its own save: it never replaces your Continue
    game. Opening the star again offers Continue or Start again.
  - On a first start the title screen asks once whether you are new to
    Twilight Imperium and offers the tutorial.
  - The game's bottom bar now always shows how to view the map (Tab on
    the keyboard, R2 on a controller) while the computer players move.
  - Still to come in part 2: guided first moves, the opponents' set
    moves for rounds 1 to 3, and the hand-over card at round 4.

NEW IN 0.91.43 - online lobby fixes
  - The lobby's buttons no longer react to the mouse just passing over
    them. Before, resting the pointer on Ready, the faction / colour
    arrows or the host's faction draft line kept pressing them.
  - Friends joining a game now get the same faction and colour windows
    as the host: A (or a click) on "Your faction" or "Your colour" opens
    a window with every faction (with its summary and difficulty) or
    every colour. Taken ones are greyed and say who has them.
  - Ready is now its own row: A on it, START from anywhere, or a click.
    Left / Right still step through factions and colours quickly.
  - Twilight's Fall: a card on the sheet no longer opens from the mouse
    moving over it; a click (or A) opens it.

NEW IN 0.91.41
  - Rival commanders keep their name at the table. When "Our Enemies'
    Ambitions have been Revealed!" comes up at the end of round 3, the
    card names them (The Broker, with their faction under the name), and
    from then on MENU > Players shows their personality under their name.
  - Landing ground forces (GitHub #30): the suggested split now puts a
    mech on a hazardous planet nobody controls yet, when no fight needs
    it elsewhere. Exploring such a planet often asks for a mech there
    (Volatile Fuel Source, Expedition, Core Mine) - otherwise you lose an
    infantry. Each planet still gets as many ground forces as before.
    Computer players land the same way.

NEW IN 0.91.39 - fixes for GitHub #28 and #29
  - Gravity rifts (#28): with Gravity Drive, a ship that can reach the
    system the safe way using the drive's +1 now takes that way, instead
    of flying through a gravity rift and rolling for it. The rift way is
    still used when it's the only one, when the +1 is needed by another
    ship of the same move, or when the ship ignores rifts anyway (the
    Crucible). The arrows on the map show the way it will really take.
  - Ground forces on a planet in the system you activate (#29): by the
    rules (95.1), only a ship that moves picks them up - a ship already
    there that stays put doesn't. The message now says so, and when a
    ship there has enough move it tells you how: fly it out of the system
    and back in (rule 58.4e) by setting its route with Waypoints (X on
    the ship's row), then pick up the ground forces.
  - The Miyoo Mini Plus build has both fixes.

NEW IN 0.91.37 - While you were away, the game's story, the Opponent window
  - "While you were away" (games you play alone against the computer -
    Casual, Career and Twilight's Fall; not hot-seat or online): a moment
    after "Your turn", a panel says what the others did since your last
    turn - anything aimed at you first (attacks, planets taken, broken
    promises, your losses), then each player (strategy cards, systems
    activated, fleets moved, battles, production, research), then the
    table (objectives scored, laws, new objectives). A replays it on the
    map: the camera goes to each system in order while the fleets fly in
    (A the next stop, B back). X sets when it opens by itself - when it
    concerns you (the default), always, or off. The game menu has it too.
  - The game's story: after the winner, A shows two pages - the victory
    points of every player round by round, the key moments (the first and
    the biggest battle, Mecatol Rex, the lead taken for good, the winning
    point), and the players' numbers (planets, battles won and lost, units
    destroyed and lost, trade goods, deals, promises kept and broken) with
    awards (Warlord, Conqueror, Tycoon, Diplomat, Scholar, Backstabber). A
    Career game adds your place and league points. Every offline game has
    it, hot-seat and watched games too.
  - The Opponent window (New Game > Factions & seats): A on a computer
    seat's Difficulty or Personality opens one window for that seat - the
    five difficulties on top, then the personalities as cards, and the
    rival commanders you have beaten in the Career, one league at a time
    (L1 / R1 switch, L2 / R2 the league): their grudge, their words and
    your record together. A rival always keeps their own personality (the
    card shows a lock); the A.I. difficulty has none, so no rival sits
    there. The mouse only highlights - nothing scrolls under it.
  - The Miyoo Mini Plus build has all of it.

NEW IN 0.91.35 - chat and a faction draft for online games
  - Typed chat, always on in online games: MENU > Chat shows the last
    messages, then "Type a message..." and the quick messages. A real
    keyboard types straight in (Enter sends, Backspace deletes, Esc
    cancels); with a controller or on the Steam Deck the on-screen
    keyboard has letters, numbers and punctuation (X Shift, Y Space,
    START Send). Up to 120 characters, to everyone in the game.
  - A faction draft for the whole group, the host's choice: X in the
    lobby turns it on (it's remembered for next time). Friends then only
    pick a colour and say Ready. When the host starts, everyone sees the
    draft: players + 3 factions on offer, a random seat picks first, then
    round the table, and the last to pick is the speaker. People pick on
    their own screens; the host's computer picks for the computer seats
    (A hurries them). If a friend drops out on their turn, the host can
    let the computer pick for them. The Council Keleres always keep a home
    (one of the Mentak, Xxcha and Argent Flight stays out). B stops the
    draft and goes back to the lobby. Not with Twilight's Fall (it deals
    its own kings) or a game going on from another night.
  - The League's draft screen showed "?" between the seats - arrows now.
  - Online play: everyone updates to 0.91.35 together.
  - Miyoo Mini Plus: a new Miyoo build with every fix since 0.91.17 (the
    Vuil'raith reports and their new Dimensional Tear, GitHub #24 to #27,
    the League draft's arrows). Online play stays on Windows, Linux and
    the Steam Deck. Copy the "TwilightImperium" folder into "App" on the
    SD card over the old one (let it replace the files; your saved game
    and Career are kept in it).

NEW IN 0.91.33 - the rivals' cards (GitHub #27)
  - Tournament > a league > Rivals: each card's record with you fits now
    ("1 game: you +1, them +0, 0 broken"), and A - or a click on a card -
    opens that rival's whole card: their grudge, what they say, and your
    record together in full. B goes back. (A used to leave the screen.)
  - Online play: everyone updates to 0.91.33 together.

NEW IN 0.91.31 - your own faction, and the internet
  - Online lobby: each friend picks their own faction (and colour) on
    their Join screen - Up/Down for faction or colour, Left/Right to
    change - then presses A for Ready. A faction another person plays is
    skipped; a computer seat's swaps with them. The host can start once
    every friend is ready.
  - Playing over the internet without Tailscale: when you host, the game
    asks your router to open its port by itself (UPnP) and shows a code
    for friends anywhere, first on the lobby. If the router won't, the
    lobby says so: open TCP port 27360 to your computer in the router's
    settings (the code works once it is open). If your internet provider
    shares one address among many homes, the lobby says that too - then
    Tailscale or ZeroTier is the way. (When no router answers, the game
    asks a public STUN server - Google's or Cloudflare's - for your
    home's internet address.) The port is closed again when you stop
    hosting.
  - Online play: everyone updates to 0.91.31 together.

NEW IN 0.91.29 - another night
  - Online play: Continue online game. The host's last online game is
    kept; another night, Online game > Continue online game (first on the
    menu) opens it where it stopped. Friends Join a game with the new code
    and the name they played with, and get their own seat and colour back.
    The host can go on before everyone is there: the computer plays for
    anyone missing until they join.
  - Warfare (GitHub #7): checked again in 8 more whole games every time
    the tests run - the original card always takes the token back. The
    Thunder's Edge card (in Career leagues with Thunder's Edge) never
    does: its words say so.
  - Online play: everyone updates to 0.91.29 together.

NEW IN 0.91.27 - online play, the next step
  - A friend drops out: a Competitive computer player takes over their
    seat at once on the host's computer, so the game never stops for a
    lost connection. Everyone's screen says so (a line in the feed, and
    "Computer playing for Ana (Sol)" at the top while it lasts). When
    they join again with the same code and name, they take their seat
    back at their next question.
  - Deals between people: an offer to a friend goes to their screen and
    waits for them to accept, decline or counter, as with a computer
    player but at their own pace. While you wait ("Ana is considering
    your offer"), START takes the offer back. Computer players still
    answer at once. The Negotiations history shows "taken back".
  - Online play: everyone updates to 0.91.27 together.

NEW IN 0.91.25 - the GitHub reports
  - The Nekro's Valefar Assimilator X and Y (GitHub #24): when you copy a
    technology with a token that is already on another card, the choice
    says which card it leaves ("X is on Advanced Carrier II now: it
    moves"), and the log says where it went. On the Technology screen
    the X and Y cards say which technology their token is on. (The
    faction overview's pieces corner shows both tokens for any Nekro
    player, computer ones too.)
  - Legendary planet cards before anyone owns them (GitHub #25): open a
    system with a legendary planet (A on the map). Its card is named in
    the corner and X shows it large, with who has it - or that nobody
    does yet.
  - Promissory notes with the same name (GitHub #26): in negotiations
    each note says whose it is - "Ceasefire (Sol)", "Ceasefire (yours)".
    Other choices that list notes (Debts Come Due, Mindsieve and the
    rest) and the deal's line in the log name the owner too.
  - Online play: everyone updates to 0.91.25 together.

NEW IN 0.91.23 - your online test
  - Online play: each friend picks their own colour. While waiting in the
    host's lobby, Left and Right (or the arrows beside "Your colour")
    change it, from the colours unlocked on that friend's own computer.
    A colour another person plays is skipped; one a computer player has
    swaps with the friend's old one. The host's lobby shows everyone's
    colour, and the game starts with them.
  - Online play: friends need the same version, so everyone updates to
    0.91.23 together.

NEW IN 0.91.21 - your Vuil'raith reports
  - The command token counts beside each faction's home (the info tiles on
    the map) were missing for players in an unlockable colour with an
    effect (Bronze and the others that shimmer) on Windows and the Steam
    Deck. They show again. The "+N" after a row of mechs on a planet and
    the "+N" and engine glow of fleets flying across the map had the same
    problem in those colours.
  - Warfare's secondary at the Vuil'raith home: a Dimensional Tear produces
    5 units (7 with Dimensional Tear II), not Acheron's 4 resources + 5.
    Rules level 62 for new games; saved games keep what they did.
  - Faction pieces on the faction overview (Windows and the Steam Deck): a
    corner under the command sheet shows the faction's own tokens, dice and
    cards - captured units, assimilator tokens, wormhole tokens, Omen dice
    and the rest - as the pieces themselves. Down from the command sheet
    (or the mouse) reaches it; A opens them large. Factions without pieces
    don't have the corner. On the Faction abilities page, the Faction pieces
    box no longer prints its line over the pieces.
  - The Vuil'raith's Dimensional Tear has a new look, picked from seven
    drafts: "Reaching Dark" - a jagged hole in space round the planet with
    their space dock (the printed token lies under the dock), pale tentacles
    reaching out of it and drawing back. In every tileset: Cosmic Hatred's
    are black-red flesh, Artificial's magenta strands, Retrowave's in pixels.
  - Online play: friends need the same version, so everyone updates to
    0.91.21 together.

NEW IN 0.91.19 - online play with friends (experimental)
  - Online game on the title screen: play with friends on their own
    computers. One player hosts, up to seven friends join, and computer
    players take the other seats. Windows, Linux and the Steam Deck play
    together in the same game. Everyone needs version 0.91.19.
  - Hosting: Online game > Host a game opens New Game. In Factions & seats,
    A on Who makes a seat a friend's. Then Invite friends: the screen shows
    an invite code and starts the game once every friend has joined.
  - Joining: Online game > Join a game, type the host's code (the number
    keys, or the number pad on the screen with a controller or the Steam
    Deck), then Join. Set the name the others see under Your name.
  - Where you can play:
      * At home, on the same network: nothing to set up.
      * Over the internet: everyone installs the same free virtual LAN app -
        Tailscale, ZeroTier or Radmin VPN - and joins one network in it. The
        host's screen then shows a code for that network too.
      * Straight over the internet without such an app (port forwarding,
        the router opening the port by itself) comes in a later version.
  - Playing: each person answers their own questions, and the screen says
    whom the game is waiting for ("Waiting for Ben (Letnev)"). MENU > Send
    a message sends a quick message to everyone. Undo is off online.
  - Dropping out: if a friend's connection drops, the game waits for them.
    They Join a game again with the same code and take their seat back. If
    the host leaves, the game ends for everyone.
  - Windows may ask the first time you host whether Fallen Imperium may use
    the network: allow it on private networks. The game uses TCP port 27360.
  - Being experimental, an online game can't be continued another day yet,
    and deals between two people, turn timers and typed chat come later.
    Please report anything odd on GitHub.

NEW IN 0.91.17 - splitting new ground forces, from a player's pull request
  - The production screen splits new infantry and mechs between planets
    before you confirm (thanks to nellthu, GitHub pull request #17). When
    2 or more places can take them, press X ("Distribute"): each planet
    with units that produce - and the space area, where that's allowed -
    gets a row for infantry and mechs. The split shows under the wheel
    before you confirm. It replaces 0.91.15's "Split between planets"
    questions after paying.
  - Effects that move new ground forces afterwards (the Argent Flight's
    agent, Lakoe's Roots in Twilight's Fall) now take them from every
    planet they were placed on. The log says where each group went.
  - The Arborec (Mitosis): their space docks can't produce infantry, so new
    infantry go only to a planet with a unit that produced them (a Letani
    Warrior) - or anywhere, if that unit is in space.
  - Changing key bindings in Options no longer reads from a list that had
    already been thrown away (thanks to nellthu, GitHub pull request #14).
  - Rules level 61 for new games; saved games keep what they did (0.91.15
    games that used its split load as they were).
  - Miyoo Mini Plus: a new Miyoo build with every fix since 0.91.11 (the
    GitHub reports of 0.91.15, the split above, the key bindings). Copy the
    "TwilightImperium" folder into "App" on the SD card over the old one
    (let it replace the files; your saved game and Career are kept in it).

NEW IN 0.91.15 - the players' GitHub reports
  - Producing ground forces in a system where 2 or more planets have units
    that produce (space docks, Letani Warriors...): "Ground forces go to"
    now also offers "Split between planets"; after paying you say how many
    go to each planet, as the rules allow (GitHub #16).
  - It Feeds on Carrion (the Vuil'raith hero) and gravity rifts: the dice of
    1-3 are the ones marked and counted as hits in the log and on the dice
    tray - they were shown the wrong way round (GitHub #20).
  - The galaxy draft's tile panel shows both traits and both technology
    specialties of the Thunder's Edge planets that have two (Olergodt:
    hazardous / cultural, red and yellow) (GitHub #21).
  - The Council Keleres: when New Game didn't name their home (Career's
    drafts, a random faction, the plain "Keleres" choice), the player is
    asked during setup which free faction's home to take - the Mentak, the
    Xxcha or the Argent Flight (GitHub #22).
  - Doctor Carrina (the Deepwrought's agent) only places her infantry on a
    planet that holds some of the researching player's units - there is
    nothing to coexist with on an empty planet (GitHub #15).
  - Rules level 60 for new games; saved games keep what they did.

NEW IN 0.91.13 - Beta, the testers' bugs, sharper Thunder's Edge emblems
  - The game is now in Beta (the title screen says so). From here on each
    update goes up by 0.02: 0.91.13, 0.91.15 and so on.
  - New Game > Factions and seats: the Personality list (with the rival
    commanders) no longer scrolls by itself under the mouse. It keeps its
    place and moves only to bring the highlighted choice into view (D-pad,
    wheel or scroll bar). A new, roomier opponent window comes later.
  - Captain Mendosa (the Saar's agent): you can now choose which ship gets
    the extra movement. On the move screen, a system that only the boosted
    ship can reach says "Mendosa: move N" and lets one ship go there (in
    Twilight's Fall games: "Genome").
  - The Mahact: the command sheet on the faction table shows the other
    players' command tokens in the fleet pool (from Edict), as "+N" under
    "FLEET (+ EDICT)".
  - Legendary planets: their ability cards in the play area carry the
    legendary symbol, so every player can tell them apart.
  - Thunder's Edge factions: sharp new emblems made from the official art
    (Crimson Rebellion, Deepwrought Scholarate, Ral Nel Consortium, Last
    Bastion, the Firmament and the Obsidian). The Firmament has its own
    emblem now instead of borrowing the Obsidian's.
  - Frontier tokens on the map and in the system view show the game's
    frontier symbol instead of a star.
  - No rule changes: new and saved games play as in 0.91.11.

NEW IN 0.91.11 - the GitHub issues and the testers' bugs (every game mode)
  - Miyoo Mini Plus: a new Miyoo build, with every fix since 0.91.6 (the
    Twilight's Fall strategy cards, the rift / war sun fix, all of the
    fixes below). The fleets fly across the map here too; the glow-and-light
    pass of the PC battles stays off on the handheld (it draws ~15x slower).
    Copy the "TwilightImperium" folder into "App" on the SD card over the
    old one (let it replace the files; don't delete the old folder first -
    your saved game and Career are kept in it).
  - End of your turn: with "End-of-turn step" switched OFF in Options > Game,
    the "End your turn? / Negotiate first" question showed for a moment and
    then vanished. It is now never shown when the step is off (your turn ends
    by itself), and when the step is ON it always waits for your answer.
    Switch the step ON to negotiate before your turn ends. The Negotiations
    web in the game menu can also start an offer from that question now.
  - Warfare (GitHub #7): in games with Thunder's Edge (some Career leagues,
    e.g. the Caco Invitationals) Warfare is Thunder's Edge's revised card - a
    tactical action that places no command token - not the original "take a
    token back". The question now says "Warfare (Thunder's Edge card)" so the
    two can't be mixed up. The original Warfare was checked on the screens
    (keys and mouse): it takes the token back every time.
  - Experimental Battlestation (GitHub #9): offered only after ships have
    actually moved into the system, and the question says who moved what.
  - Objectives screen (GitHub #10): a secret objective made public by
    Classified Document Leaks shows a coloured dot for each player who scored it.
  - Transit Diodes (GitHub #11): can't put ground forces on a Demilitarized
    Zone planet (or a space station).
  - Destroy Heretical Works (GitHub #12) and every other "purge relic
    fragments": you choose which fragments go when there is a choice.
  - Scepter of Emelpar: with no token in your strategy pool, the scepter can
    pay for a strategy card's secondary ability - the Uydai's Starlit Path
    (5 path tokens) included.
  - Legendary planets: their ability cards now appear in the play area (the
    play-area tile on the map, and the faction overview's Play area).
  - Loans (an X-1 on credit, or "pay back a loan" in a deal): you can pay them
    back with commodities - they become trade goods for the lender.
  - GitHub #4 (ground forces on a planet of the activated system): only ships
    that move carry units (rule 95.1) - the move screen now says so, and how
    to fly out and back with Waypoints. #6 (Galactic Crisis Pact): checked, it
    works (Politics' secondary without a token).
  - New games only for the rule changes; saved games keep their old rules.

NEW IN 0.91.10 - the Twilight's Fall strategy cards, checked one by one
  - Calamitas: its secondary now follows the card's current wording: "Spend
    1 token from your strategy pool. Then, you may either use the PRODUCTION
    abilities of the units in your home system or spend 4 resources to
    participate in the unit upgrade splice." Producing at home costs the
    token only (the units are paid for as usual) - before, it also took 4
    resources first, which often left nothing to build with. The card picture
    shows the new words.
  - A splice that runs out of cards now gives back everything a player paid
    to join it (the strategy token AND the resources or influence), as the
    rulebook says - before, only the token came back.
  - Magus: the extra ability (3 resources and 3 influence) is offered only
    when you can pay both from different planets, and is paid in one go -
    before, backing out halfway lost the 3 resources.
  - Aeterna: if you don't score a public objective (you choose not to, or
    don't pay its cost), you now draw the paradigm instead of getting nothing.
  - Civitas: its secondary is offered only when one of your planets can take
    another structure - before, a full board could cost the token for nothing.
  - Lux, Noctis, Tyrannus and Amicus checked: they work as printed.
  - New games only. Saved games keep their old rules.

NEW IN 0.91.9 - sharper art for 4K screens (Step 4, part 4) and a Twilight's Fall fix
  - The painted tilesets (Voidfall, Cosmic Hatred, Artificial) are painted at
    twice the size: their skies, the pictures that turn and drift over them
    and every planet's surface hold their detail on a 1440p or 4K screen
    instead of going soft. Zoomed out, the game uses halved copies, so small
    tiles stay calm and clean (no shimmer).
  - Sharper faction emblems and icons, a sharper action card back, and 4K
    backdrops for the negotiation screens and the New Game screen.
  - Twilight's Fall: the war sun every king starts with is now called
    "Warsun (TF)". Its printed move is 0: when it starts in a gravity rift it
    now gets the rift's +1 (rule 41.1) and can fly out to the system next
    door - it rolls for the rift as any ship does (and with the Crucible card,
    which also gets its extra +1, it doesn't roll). The +1 from Command,
    Aetherstream, Slipstream, Planesplitter and the Echo cards already
    applied to it in games started on 0.90.0 or later.
  - Crucible (Twilight's Fall): "Your ships do not roll for gravity rifts" -
    now also for the printed gravity rifts (before, only for Dimensional
    Tears). New games only; saved games keep their old rules.

NEW IN 0.91.8 - glow and light, smoother zooming, screen shake (Step 4, part 2)
  - Light in the battles: lasers, beams, missiles, explosions and a war sun
    charging light up the ships, troops and ground around them - the warm
    glow of a blast on the ship next to it, a laser's tint on the soldiers it
    passes. In every tileset (Retrowave's chunky pixels and the painted looks
    take the light in too).
  - Light on the map: wormholes glow onto their tiles in their own colour, a
    supernova's light spills onto its neighbours, an open wormhole nexus
    glows violet, and flying fleets carry their engine light with them.
  - Smoother zooming: zooming in and out with the shoulder buttons / keys
    glides to the new size instead of jumping, and the map's camera glides
    to the system the game shows (or where your cursor goes) instead of
    snapping there. Your own dragging and the mouse wheel still move it at
    once.
  - A small screen shake on big hits: a ship blowing up, a war sun's beam, a
    slug from orbit jolt the battle for a moment.
  - Options > Game > Motion: Full / Reduced, for players who prefer less
    movement - Reduced turns off the shake, the camera and the zoom jump
    where they go, and the lights hold steady. The fleets still fly.

NEW IN 0.91.7 - fleets that fly across the map (Step 4, part 1)
  - When ships move, they fly there along their route instead of an arrow
    pointing the way: they leave their tile in a row, string out into a
    column on the way (gentle curves through the turns, engine trails, a
    soft shadow under them) and close up again where they arrive. A faint
    dashed line ahead shows where they are going.
  - The route is the one the move really took: the one you chose in
    Waypoint Mode, otherwise the way the rules picked - through a gravity
    rift when that is how they got there.
  - Through a wormhole they fly into its symbol, vanish in a ring of its
    colour and come out of the other one; the same for the Creuss gate and
    other systems off the board.
  - Fleets from several systems fly at once; a retreat flies off too. The
    ships show up in the system they went to only when they get there.
  - Under the fog of war a fleet shows only over the systems you can see,
    coming out of the mist at the edge of your sight.
  - A longer way takes a little longer to watch (Slow / Normal / Fast and
    holding A work as before).
  - The Miyoo Mini build is retired: 0.91.6 was the last one.

NEW IN 0.91.6 - three Twilight's Fall bugs you found (rules level 56 for new
games - saved games keep what they did)
  - Miyoo Mini: this is the LAST Miyoo build, for good. It has everything up
    to 0.91.6 (the end-of-turn step, card pictures when choosing, these
    fixes); the graphics-card drawing and the interface sizes are for the
    Windows and Steam Deck versions only.
  - The Scepter of Emelpar now works on the Twilight's Fall cards'
    secondaries: when you follow one, the game asks whether to exhaust the
    Scepter and take the token from your reinforcements instead. It already
    worked for the base game's strategy cards and for objectives.
  - The Fracture now appears in Twilight's Fall games without Thunder's
    Edge ticked: Unravel (purging your own relic) and Planesplitter put it
    into play, but the game only had room for it with the Thunder's Edge
    module. Its place beside the board is kept clear from the start.
  - Technology screen in Twilight's Fall: only the two Twilight's Fall
    technologies, Wavelength and Antimatter, as large cards (yours lit,
    the other dimmed); A shows the card in full. The base game's technology
    grid is gone from that mode.
  - Every relic checked in Twilight's Fall simulations: the others all do
    their thing. Maw of Worlds, the Prophet's Tears and Quantumcore are left
    out of the relic deck in that mode on purpose (they deal with
    technology the usual way, which Twilight's Fall replaces).

NEW IN 0.91.5 -Step 3 of the plan after 0.90, part 3: everything on the
game screen drawn by the graphics card (Windows and Steam Deck)
  - The space and ground battles are now drawn by the graphics card, with
    every tileset's look: Retrowave's chunky pixels, the painted
    tilesets' colour grade and film grain, the ripple when a war sun goes
    down, the hex they are cut to. On a 4K screen a battle frame took the
    processor 12 to 50 ms (a stutter); now it takes about 1 ms.
  - The rest of the game screen follows: the panels, the game log, the
    questions, the menus and screens over the game, the expanded tile,
    the cards shown large (and their reveal), the Mecatol Rex planetfall.
    The processor no longer fills a 4K picture every frame (clearing it
    alone took 4 ms) and nothing is uploaded to the card per frame.
    Measured on a big screen: the processor's share of a frame went from
    about 13 ms to under 1 ms, and the frames slower than a screen refresh
    from about 1 in 10 to 1 in 400.
  - The cards revealed large (Mobius's objectives and relics) no longer
    stutter as they come in and turn over: the card enlarges and squeezes
    them itself.
  - A few moments are still drawn the old way (by the processor): the War
    Sun scene, the Fracture's ripple across the map, and anything the
    game finds it can't hand over - it then draws that frame the old way
    by itself.
  - If anything looks wrong on your machine, add the line picture_gpu=0
    to settings.cfg in your profile folder: only the map stays on the
    graphics card (as in 0.91.4). map_gpu=0 turns both off.

NEW IN 0.91.4 - Step 3 of the plan after 0.90, part 2: the map on the
graphics card (Windows and Steam Deck)
  - The galaxy map - the tiles in every tileset, planets, units, badges,
    tokens, borders, routes, the info tiles and the fog of war - is now
    drawn by the graphics card at your screen's own resolution, under the
    panels and menus (which still see through to it as before). The
    processor's work per frame is about halved (measured with a 4K
    picture: 14 ms down to 7 ms a frame), so panning and zooming stay
    smooth, and the map is sharp at every size.
  - On a 4K screen the whole picture is now drawn at 4K. 0.91.3 drew it at
    1440p and showed it smaller than the screen, with black borders round
    it - fixed: a picture that doesn't fill the screen is enlarged to fit.
  - The expanded tile, the battles and the other screens are still drawn
    by the processor - they are part 3.
  - If the map ever looks wrong on your machine, add the line map_gpu=0 to
    settings.cfg in your profile folder: the map is then drawn the old way
    (the processor). The system information screen says which way is in
    use ("Map: graphics card ..." or "Map: processor").

NEW IN 0.91.3 - Step 3 of the plan after 0.90, part 1: the picture on the
graphics card (Windows and Steam Deck)
  - The finished picture now goes to the graphics card (OpenGL) and is
    fitted to the window there: pixel for pixel when it was made for the
    window, with square sharp pixels at a whole-number enlargement, and
    with a sharp bicubic filter otherwise. On a 4K screen the Windows
    version used to enlarge the picture pixel by pixel on the processor
    (blocky, and slow); now the graphics card does it. Frames still wait
    for the screen's refresh (no tearing).
  - Windows and the Steam Deck use the same way of showing the picture,
    the ground for the next parts of Step 3 (the map, then everything
    else, drawn by the graphics card).
  - A graphics driver without OpenGL 3.3 keeps the old way by itself
    (DirectX or GDI on Windows, SDL's renderer on the Steam Deck). To
    choose the old way anyway, add a line to settings.cfg in your profile
    folder: renderer=dx or renderer=gdi (Windows), renderer=sdl (Steam
    Deck). The system information screen says which way is in use.
  - Your answer to RULES-CHECK Q1: when you activate a system where your
    ships could fly out and back in, the move question now always comes up
    - also to carry ground forces between your own planets there (new
    games only).

NEW IN 0.91.2 - out of the active system and back (rule 58.4e), and fixes
from the Spanish edition
  - Ships already in the system you activate may fly out and back in, if
    their move is high enough (rule 58.4e) - to pick up ground forces next
    door, or from another planet of that system, and land them on a
    planet there. On the move screen they are listed under "Out of ... and
    back": choose them and the units to pick up. When those units are all
    in one system next door, the route through it is set for you;
    otherwise set it with Waypoints (X): choose a system on the way, then
    the active system again to end the route. Fighters and ground forces
    already aboard ride along (they count against the ships' capacity).
  - When nothing else could move in, the game now asks the move question
    for those ships alone - if there is a planet in the system that isn't
    yours to land on (activating your home to build asks nothing new).
  - The computer players use it too: a carrier already in the system they
    activate fetches the ground forces the planets there still need from
    the next system.
  - New games only: saved games play on as they did.
  - From the Spanish edition: the combat talk box scrolls a long line one
    line at a time; button hints that don't fit squeeze closer and then
    use narrower buttons; a long question keeps up to 4 lines; the
    Breakthrough cards that say "exhaust this card" now carry the exhaust
    mark like the one that says "exhaust it".

NEW IN 0.91.1 - Step 2 of the plan after 0.90: every processor core
(Windows and Steam Deck)
  - The computer players think on a core of their own. The screen no
    longer waits while a bot decides: the map, the battles and the
    music keep moving, and the A.I. difficulty's long look-ahead no
    longer freezes the picture for a second at a time (in a test game
    of six A.I. seats the slowest frame went from 1.4 seconds to 0.04,
    and frames slower than 1/30 s from 75 to 9).
  - The A.I. difficulty plays its look-ahead copies side by side on the
    spare cores, so it can look as far in less time. Its choices are
    exactly the same as before (the same game, the same moves).
  - The big pictures - the faction portraits, the comms backgrounds, the
    card backs - are read on another core as the game starts, so the
    first negotiation or betrayal doesn't pause to load them.
  - Bigger picture caches for PCs: the card designs and the comms
    scenes are kept (256 MB and 192 MB) and only the pictures not drawn
    for longest make room, instead of everything being made again
    when the cache filled up mid-game.
  - Faster drawing of the comms window's background and of a card being
    revealed at 1080p and above.
  The rules don't change: saved games replay exactly as before.

NEW IN 0.91.0 - Step 1 of the plan after 0.90: your tester's ideas and an
interface size (Windows and Steam Deck)
  - An end-of-turn step. After your action the game asks "End your
    turn?" before the next player goes: End turn, or Negotiate first
    (trade with your neighbours or make promises - legal during your own
    turn). Until you choose, B still takes back your last step (a move,
    a production) - once the next player has moved, it can't. It is on
    by default; Options > Game > End-of-turn step turns it off. Only
    people's seats get it; games started before 0.91.0 end turns as
    they did.
  - A picture of the card whenever you choose between cards: the
    highlighted card shows large to the right of the question - secret
    objectives (to keep, score or discard), public objectives to score,
    action cards to play or discard, promissory notes to play or give,
    and an action card's or a relic's action in your action list. In
    the agenda phase the votes stay on the right; L2 swaps them for
    the card (the hint bar says so).
  - Interface size (Options > Picture): Auto, Small, Normal, Large or
    Extra large - how big the game screen's text and panels are. The
    smaller sizes show more of the map, longer question lists, bigger
    card pictures and more room for the held cards. Extra large is the
    game as you know it (laid out for 480 lines). Auto picks Extra
    large on the Steam Deck, and on a monitor by its height: Large
    around 900 lines, Normal at 1080, Small at 1440 and more. The menus
    and screens you open over the game (the game menu, the faction
    overview, research, negotiations, the expanded tile) keep their
    size. A window that is too small for more room stays as Extra large.
  - Your report: a ground force in space or on another planet of the
    system you activated. By the rules, ground forces already in space
    there land on any planet of the system in the invasion step (that
    always worked: the landing question comes after the move); ground
    forces on one planet of the active system can only reach another of
    its planets if a ship moving into the system picks them up on the
    way (rule 95.1: nothing else moves out of the active system). The
    move screen now says so - "N infantry in space here: they land
    after the move", "only a ship moving in can carry them", what the
    ships moving in carry - and a move that tries anyway says why.
  - Saved games, your Career progress and your options carry over.

NEW IN 0.90.02 - Twilight's Fall fixes (Windows, Steam Deck and Miyoo)
  - Your report: the kings' voices and lines were missing. The eight
    Mahact kings now talk - in negotiations, when you open an offer and
    in combat - each in a voice of their own: the Ruby Monarch (cold,
    machine-exact), Radiant Aur (a booming sun-priest), Avarice Rex
    (greedy, chuckling), Il Sai Lakoe (growls and whispers of thorns),
    the Saint of Swords (a knight's oaths), Il Na Viroset (a proud
    herald), El Nen Janovet (three faces speaking in turn) and the
    Sickening Lurch (always hungry). Their voices now play with the
    lines (they only play when there is a line to say).
  - Your report: captured units now show on the faction sheet - in the
    play area of the Windows / Steam Deck table (each unit's picture in
    the colour of the king it came from; tokens in grey) and on the
    Twilight's Fall sheet's left side, for every way to capture
    (Ravenous Genome, Amalgamation, Vortexer, Bone Picked Clean, ...).
  - Your report: the Ravenous Genome. Capturing works when another
    player refills their commodities (the Amicus card, the Silver
    Genome, ...). It offered units that were not in that player's
    reinforcements (all on the board) - picking one exhausted the
    genome and captured nothing; now it offers only what is really
    there - the Vuil'raith's agent (The Stillness of Stars) the same.
    (New games; a game already started keeps what it did.)
  - Your report: the Career's league drafts offered the Twilight's
    Fall kings (they only belong in Twilight's Fall). No more; a league
    that kept a king as your faction asks you to choose again.
  - A player's report: Galactic Crisis Pact (the Prophecy of Kings
    agenda) with Construction elected - "command tokens placed by the
    ability are placed from a player's reinforcements instead". The game
    placed no token at all in the system you chose (as if it were
    Acquiescence); now one comes from your reinforcements, so you can't
    activate that system this round, as with the card. The other
    strategy cards were right. (New games.)
  - Building from captured units: by the Twilight's Fall rules (rulebook
    p. 11) a captured unit only comes back through a deal, an ability
    that returns it, or a blockade - building from them takes the
    Amalgamation ability card (Vuil'raith origin; Vortexer for
    infantry / fighters, the Flesh Cathedral for infantry). With
    Amalgamation, the production screen now counts the captured units
    in the cost it shows ("Captured units pay 4") and says so in the
    question - before, it showed the full price.
  - Saved games, your Career progress and your options carry over as
    before.

NEW IN 0.90.0 - Twilight's Fall complete; the last Miyoo Mini build
  - 0.90.0 closes the Twilight's Fall stretch: the campaign game, its
    kings, cards and fixes from your reports are all in (the game itself
    is 0.89.96's, plus the fixes below).
  - This is the LAST build for the Miyoo Mini Plus: the handheld version
    is complete as it stands. From here on the game is made for Windows
    and the Steam Deck only - next: faster drawing, a bigger and clearer
    interface, sharper pictures on large screens.
  - Your tester's report: the Investment Genome (Artuno the Betrayer in
    the base game) with Temporal Command Suite. Putting trade goods on
    the genome exhausts it; when Temporal Command Suite readied it at
    once, the card paid out nothing and the trade goods stayed on it. Now
    they are on the card as it is exhausted, so readying it pays them
    into your pool. (New games; a game already started keeps what it
    did.)
  - Your tester's report: Twilight's Fall's starting war sun has a move
    of 0 on its card - a value that effects can add to, not "no move"
    like a fighter's. Command (+1 to every ship) and the other move
    bonuses now count for it, so it can move 1; its card shows "0"
    instead of "-". (New games.)
  - Twilight's Fall: the eight Mahact kings have their animated heads
    and their voices in negotiations and combat talk.
  - Twilight's Fall unit upgrade cards list their unit abilities under
    the text, as the printed cards do ("PRODUCTION 2" on Letani Warrior,
    SUSTAIN DAMAGE, BOMBARDMENT, SPACE CANNON, ...); smooth edges on the
    Twilight's Fall strategy cards.
  - Saved games, your Career progress and your options carry over as
    before.

NEW IN 0.89.96 - Your tester's Twilight's Fall reports
  - Twilight's Fall has no Thunder's Edge expedition: with Thunder's
    Edge ticked, the game still offered to join the expedition at the
    end of a turn. New games no longer do (a game already started keeps
    what it did, so its save loads the same).
  - Captain's Genome / Captain Mendosa: activating a system no ship could
    reach, then speeding one ship up with the genome, skipped the
    movement ("no ships can reach") and the turn ended. The game now
    counts the faster ship, so you get to move it. The warning before
    such an activation also says when your own genome could still get a
    ship there.
  - Lakoe's Roots (the green king's mech): "When this unit is produced,
    place it on any planet you control" now also works for a mech
    produced by an exploration card (Freelancers) or Integrated Economy;
    the same goes for The Sharpened Edge and a flagship produced that way.
  - Starting draft: every faction card now shows its home's resource and
    influence total (it was left out when the card was short of room).

NEW IN 0.89.95 - Cleaner card text
  - The words on the drawn cards (Twilight's Fall abilities, genomes,
    unit upgrades, paradigms, edicts and the base game's cards) were
    smudged: a card is drawn once and kept, and when that first happened
    on a screen that puts a dark outline round its text (the side panel,
    where the splice cards show), every letter of the card got the
    outline too. Cards are now always drawn without it, so the text is
    as clean as the titles.
  - On the Miyoo, a card shown at a size other than its own lost rows
    of its letters' pixels; it is now drawn at its own size and then
    shrunk smoothly.

NEW IN 0.89.94 - Your Twilight's Fall reports
  - Fixed a crash in Twilight's Fall's starting draft: before the kings
    are drafted nobody has a faction yet, and opening Negotiations and
    choosing a player, or the Faction overview, crashed the game. Until
    every player has a faction, those screens (and the faction sheet,
    units, technology, planets and play areas) now say "Not yet", and the
    Players screen says "no faction yet".
  - The tester's three Twilight's Fall improvements (the drafts you
    approved):
    * the starting draft's faction cards show each home planet with its
      resources and influence (and its technology specialty), and the
      home's total when it has more than one planet;
    * when drafting the kings, the king under the cursor opens up: its
      commodities, and its flagship's and mech's numbers and abilities;
    * when splicing, the card sits beside the question instead of under
      it (on a 4:3 screen the question gets a little narrower).

NEW IN 0.89.93 - Mobius's cards
  - Mobius's card art is in the game, as animated pixel cards made the way
    the Monuments+ pictures were: all 40 public objectives and all 30
    relics, his frames and pictures, with the words in English.
    A public objective, when it is first revealed, turns over from his
    stage I / II back to his card (the Objectives screen keeps its
    designs). A relic shows his card when it is gained or used, and in
    every play area: Your cards > Relics (the picture beside each relic;
    A opens the whole card), the play-area cells on the map and their
    window, and the faction table on PC.
  - Credits: rearranged under headings in two columns, with a new
    "Card Art Design" section for Mobiusuchronic and Cacotopos.

NEW IN 0.89.92 - Your notes
  - When two factions talk (a betrayal, or the words before a fight), the
    second one now waits until you have had time to read the first: about
    a second after a short line, up to three and a half seconds after a
    long one (it was half a second to a second).
  - Career: choosing a league with the D-pad follows the screen. Up and
    Down go through the list from top to bottom as it is drawn (before,
    they went in the game's own order, which jumps between the groups on
    screen - most noticeable on the Miyoo, with no mouse). On the map,
    each press goes to the nearest league in that direction.

NEW IN 0.89.91 - Your notes and a tester's report
  - Twilight's Fall has its own saved game. Casual games, leagues and
    Twilight's Fall now each keep their own: the title screen's Continue
    is your casual game, each league continues from Career, and
    Twilight's Fall from Campaigns (A continues it, X starts a new one -
    the setup screen says that starting replaces the saved one). A
    Twilight's Fall game saved by an older version moves to its own slot
    by itself. Save and quit says where each kind of game continues.
  - Minor Factions (galactic event): Blue Reverie home systems could turn
    up as minor factions in any game. Now only factions from the game's
    modules come - Blue Reverie ones only when you have unlocked them, as
    Mercenaries for Hire already did. Games saved before keep their board.

NEW IN 0.89.90 - A tester's report
  - Titans of Ul: once your sleeper tokens sat in two or more systems,
    the Terragenesis question opened on the map with only the moves lit
    up, so it looked as if you had to move a sleeper token. It is a list
    again: "Place a new sleeper token" (with how many are left) comes
    first and is already chosen, then moving one, then no sleeper. As the
    card says, you may place or move one; moving is your choice.

NEW IN 0.89.89 - Your 0.89.88 answers
  - Winning a league that unlocks a Blue Reverie faction now shows its
    unlock banner: the faction's portrait drawn large in Retrowave pixels
    with its emblem, next to the league's emblem and colour banners.
  - Twilight's Fall follows the cards' own words (new games; older saves
    keep what they did): the Valiant Genome works after ANY player's unit
    is destroyed in combat, and the player who loses a unit picks which;
    the Experimental Genome works when ANY player spends resources, and
    that player picks how many of their infantry go; Poison of the Nefishh
    may claim Bio-Synthetic Synergy itself; The Sharpened Edge also comes
    when you produce your flagship. The red king's DEPLOY units come only
    from your reinforcements (Living Rules 30.2).
  - Fog of war: other players' structures (space docks, PDS, monuments)
    out of sight are hidden and remembered as ghosts like their ships.

NEW IN 0.89.88 - Fog of war; Twilight's Fall with Monuments+; a debug pass
  - Fog of war (New Game > Game options > Fog of war): a homebrew galactic
    event and a handicap for you alone - the computer players still see
    everything. You see the systems with your units or planets and every
    system next to your ships or PDS. Elsewhere the other players' units
    and command tokens hide under a drifting mist; the tiles and who
    controls each planet stay known. The last units you saw in a system
    stay there as faded ghosts, with the round you saw them ("seen R3").
    What happens out of your sight - activations, moves, landings,
    production, combats - isn't shown, and isn't in the feed or the log.
    Any game, any modules; saved games keep it (after loading, the ghosts
    start afresh). Hot-seat: each person has their own fog.
  - Twilight's Fall with Monuments+ ticked on the Modules screen: the
    eight kings' monuments (The Serrated Throne, The Starlit Redoubt, Aura
    Vault, The Crown of Thorns, Caracas, Halo Cortex, Avatar of Mirrors,
    The Flesh Cathedral), the Dematerialize and Materialize action cards,
    and Monuments+'s Civitas card. The computer players use them all.
  - Twilight's Fall debug pass: every ability, genome, paradigm, action
    card and edict checked against its card. Fixed: Splitting Genome,
    Awakening, Amalgamation, Terraform (monuments count), Event Horizon
    (capacity), Production Biomes, the Helix / Evolve / Scarab decks,
    Rise / Arise and the DMZ, Bone Picked Clean, and the Ravenous and
    Mirror Genomes (they were never offered). The feed and the questions
    use the Twilight's Fall names (no more base-game leader names).
  - Twilight's Fall games saved with 0.89.x continue as they were (the
    fixes apply to new games); every other saved game is unchanged.

NEW IN 0.89.2 - Twilight's Fall: the kings' table and smarter kings
  - Windows / Steam Deck: the faction sheet's table view now shows a
    Twilight's Fall game as it is played - your abilities and unit
    upgrades sorted by colour, your genomes and paradigms (ready or
    exhausted), and your king: its commodities, flagship and mech with
    their abilities. A on any card shows it large. With the Veiled Heart
    variant, another player's face-down cards show only as a count (not
    even their colour).
  - The starting draft shows each faction's starting units with its home
    tile.
  - "The Dragon, Fred" is now "The Dragon, Freed" (a misspelling in the
    source data).
  - The computer players play their kings better: they build their
    king's mechs and flagship, A Strangled Whisper carries all the
    infantry it can into invasions, the Scarlet Knife gets used, and the
    pink, yellow and black kings value their own strengths when they
    splice. In test games the eight kings now win much more evenly.
  - Every saved game continues as before.

NEW IN 0.89.1 - Twilight's Fall, second build
  - Twilight's Fall now lives on the title screen's Campaigns list
    (Campaigns > Twilight's Fall > A), apart from the main game; it is no
    longer on the Modules list.
  - The Veiled Heart variant (Game options > Twilight's Fall): spliced
    cards are gained face down and secret, with no effect until you reveal
    them - on your turn ("Reveal face-down cards" in the action list; it
    doesn't use your action), or as a combat or the strategy phase starts.
  - A card you splice (or reveal) is shown large until you press A.
  - Shatter can cancel every genome now.
  - The last unit abilities: Morphwing fighters join invasions, The
    Dragon, Freed bombards every planet around it, the Prototype War Sun
    takes away Planetary Shields and crosses supernovas, Ambassadors may
    coexist, Enigma ignores anomalies, Nightbloom produces along its way,
    Tizona / Colada / The Faces of Janovet / Bone Picked Clean.
  - The computer players pick their kings with a taste of their own, so
    every king gets played.
  - Twilight's Fall games saved with 0.89.0 may not continue (the mode is
    still being built). Every other saved game is unchanged.

NEW IN 0.89.0 - Twilight's Fall, first playable version
  - Play one of the eight Mahact kings: a starting draft of faction cards
    (your seat, home system and starting units), Determine King, then the
    inaugural splice. Abilities, unit upgrades, genomes and paradigms are
    spliced during the game with the eight Twilight's Fall strategy cards;
    edicts replace agendas; 50 new action cards. MENU > Faction sheet
    shows the kings' sheet with every card you own.

NEW IN 0.88.6 - the cards, redrawn
  - Action cards, exploration cards, relics, agendas and objectives (secret
    and public) are shown in a new style when they come up: each deck has
    its own back - its colour, a pattern and its symbol glowing - and a
    card drawn, revealed or played from a hand comes in back first, its
    symbol flares, then it turns over to show its text. The face keeps the
    card's own words, with a plate under the title (law or directive, the
    phase, the deck) and the victory points along the bottom. A relic used
    or a public objective scored shows its face straight away.
  - A card with a long text (some agendas) is drawn taller rather than in
    tiny letters.
  - Fixed: a secret objective you drew (from Imperial, Derelict Vessel, the
    Obsidian...) went into your hand without being shown. It now opens
    large until you press A, like a new action card.

NEW IN 0.88.5 - the Faction overview: look closer at any card
  - A (or a click) on any card in an opened area now shows it large with
    all its text: technology cards (the card itself beside its full
    text), units, leaders, faction abilities and promissory notes,
    planets, objectives. Left / Right step to the previous / next card
    without closing it; A, B or a click closes it. Long texts like A.I.
    Development Algorithm or Dark Energy Tap no longer get cut short.
  - The strip under the cards uses a smaller letter before it cuts a long
    text short.
  - Fixed: a click on the breakthrough or the faction pieces opened them
    only while the mouse button was held - they now stay open until you
    close them.

NEW IN 0.88.4 - the Options screen, tidied
  - Options (on the title screen) is no longer one long list: it opens
    in the same kind of window as New Game's Game options, in tabs -
    Sound (music and sound volume, map sounds, the music player),
    Picture (picture, full screen, ground combat), Controls (keyboard &
    mouse or a controller, edge scrolling, key bindings), Game (bots
    learn your habits, unlock everything) and Help (your profile folder,
    make a bug report, device tests). L1 / R1 or a click changes the
    tab; the chosen setting is explained underneath. Every setting is
    saved as you change it.
  - Modules: the descriptions sit inside their rows again.

NEW IN 0.88.3 - a fix for the Faction overview
  - With a mouse, cards opened by themselves when the pointer passed over
    them (the faction pieces, the breakthrough, the Play area cards), the
    area tabs switched just by pointing at them, and so did the player
    emblems at the top. Now pointing only chooses a card; a click (or A)
    opens it, and the tabs and emblems wait for a click.

NEW IN 0.88.2 - the Faction overview (Windows and Steam Deck), who can vote, Game options
  - THE FACTION OVERVIEW takes the place of the faction sheet on Windows
    and the Steam Deck: a player's whole table seen at an angle - the
    Technology and Planets tabs at the back, Leaders on the left, Units in
    the middle, Faction abilities and the Command sheet (command tokens,
    trade goods, commodities) on the right, the Play area in front. Move
    with the D-pad or the mouse and the area under it lifts off the table;
    A (or a click) opens it flat and readable, Y goes on to the next area,
    B goes back to the table. L1 / R1, or the emblems at the top, show
    another player's table - their technology, leaders, units and play
    area (what is hidden in the board game stays hidden: their secret
    objectives are face down).
  - Open it with the "Faction overview" button in the top banner, from the
    menu, or with A on the info tiles beside a home system. The Units,
    Technology and Planets buttons open those areas of it, so the menu no
    longer lists them separately. On your own table, X in Technology or
    Planets opens the full technology list and the planet cards.
  - With Thunder's Edge the breakthrough sits with the technology cards.
  - The Play area: an Alliance you hold shows the commander it lends you,
    with that commander's ability (Yin Ascendant's alliances too), next to
    the other cards in play and your scored objectives.
  - (The Miyoo keeps the old faction sheet.)
  - WHO CAN VOTE: before a vote, the negotiation web marks in red the
    players who can't vote on this agenda, and the panel says why
    (Galactic Threat, Political Secret, a rider they played, Assassinate
    Representative, Public Execution, a spent Stellar Atomics token).
  - GAME OPTIONS (New Game) are laid out again in two groups: Computer
    players (Mecatol Rex, Round 1 trade, AI speed) and Rules and cards.
    Codex updates moved here from Modules (still on unless you switch them
    off; always on with Thunder's Edge), and the Galactic events list opens
    from here too (it needs Thunder's Edge). Modules now lists only the
    expansions and add-ons.

NEW IN 0.88.1 - Cosmic Hatred drawn again from nothing
  - COSMIC HATRED is now its own tileset, with nothing of Voidfall left in
    it (no triangle sheen, no printed tile edges, no painted planets). It
    is an ENGRAVING, like the ink plates that illustrated the old pulp
    horror stories: everything scratched in bone-white out of black, shaded
    with engraved lines, and blood red the only colour - Thunder's Edge is
    the one green thing in the galaxy.
  - The tiles: a scratched double rule round each one; open space as eight
    engravings of the hostile dark (a far galaxy whose core is an eye, a
    dead moon whose craters make a skull, briars growing in, the sky
    cracked like porcelain with blood seeping through, rays of darkness,
    currents, a forgotten star chart); nebulae of TV static (look closely
    at one of them); the gravity rift a spiral drawing everything in; the
    supernova a black sun with an engraved corona; asteroid fields an
    ossuary of bones and teeth; Mecatol Rex a star fort - bastions,
    ravelins, a moat, fires on the walls and searchlights sweeping; The
    Dark terraces winding down into black; the Creuss gate a rip full of
    static; Acheron a maw of teeth; the Wormhole Nexus a ritual circle; the
    entropic scar a stitched wound; the Fracture the inside of a dead god -
    ribs vaulting overhead, veins that pulse, wounds onto light.
  - The planets are engraved as the light falls on them (lines along their
    parallels, crossed in the deep shadow), each grim and its own -
    drowned, withered, bruised, bone deserts with ribs in the sand, dried
    blood, dead ice, embers - and some have an eye, some are stitched shut,
    some cracked open. A crown of thorns turns round each. Wormholes are
    eyes in their colours. Instead of twinkling stars, now and then an eye
    opens in the dark, looks about, and closes.
  - Battles: black briars creep in from the edges, an engraving's contrast
    and grain. The New Game screen is now live and sharp: the station from
    the title, turning - all well, except for the moments when it isn't.

NEW IN 0.88.0 - the Uydai Conclave (Blue Reverie 5, the last), Cosmic Hatred, Artificial
  - Blue Reverie's fifth faction, a secret unlockable like the others: the
    Uydai Conclave, desert seers who walk a path they have already
    foreseen. Finish its new Career league, Starlit Pilgrimage (after the
    Gold League: six seats, Thunder's Edge, Uncharted Space and Monuments+),
    to play them - the bots can then play them too. They start with no
    space dock (Construction builds their first). Everything on their
    cards, in the cards' exact wording:
  - Prescience: at the end of each turn they place a plan face down - a
    tactical action, a component action, a strategic action or a pass. At
    the start of their next turn it is revealed: follow it (that is the
    turn's action) to gain a path token, or refuse it and lose one. The
    faction sheet shows the tokens and the plan (face down to everyone
    else).
  - The Starlit Path: 5 path tokens resolve any strategy card's secondary,
    8 do it without a command token. Narrow Way: 1 path token moves 2 of
    their infantry onto a planet they control - on their turn, or when one
    of their planets is invaded. Harvest (Uikos): a commodity on the card
    for every path token gained, collected when its holder passes.
  - Leaders: Garstil lets any player send a card they drew to the bottom
    and draw another; Reides Lupaat looks at the top of a deck and can bury
    it; Londor II makes every unit of theirs adjacent to the system they
    activate. Desert Sage (flagship) rerolls a die each round; the Fulgurite
    mech grows stronger every round; Messiah Protocols and Navigation
    Relays; Eerie Predictions lets its holder look at the top of any deck.
  - With Thunder's Edge: Prescient Warriors - Death Commandos who take an
    enemy with them or come back to fight again. With Monuments+: the Hidden
    Oasis, which swaps the plan on the sheet.
  - Their emblem, their home world Uikos in the Retrowave and Voidfall
    looks (dunes, oases and lightning glass), a codec portrait, their own
    lines and a voice over the comms (a draft - on the sound page to mark).
  - A new tileset, COSMIC HATRED (title screen > Tilesets, after Voidfall):
    the galaxy hates you. Blood nebulae and veins that throb like a
    heartbeat, black suns, nebulae that are clouds of TV static, tiles that
    tear sideways now and then; every planet grim and nearly dead (Thunder's
    Edge alone is green and alive); Mecatol Rex the last fortified bastion;
    the gravity rift a drain with hands dragged into it; the Fracture the
    inside of a dead god (Styx is its eye). Battles in blood and shadow,
    brutalist concrete in the ground battles, its own New Game painting -
    and its own title screen: a station turning above a quiet world, until
    the breach in its hull turns towards you. (Unlocked by finishing the
    Twilight's Fall campaign once that campaign exists; open until then.)
  - A new tileset, ARTIFICIAL (title screen > Tilesets, after Cosmic
    Hatred). Its title screen is yours: the view pans down to a ringed
    planet setting in a synth sun's colours behind wireframe mountains, and
    a dreadnought, seen from behind with its engines lit, races a cruiser
    down a neon grid towards it while planets rush past - in the Retrowave
    title's pixels. New Game shows the same sunset, calm and sharp. The
    tiles are the galaxy as a machine maps it, drawn in light like an 80s
    vector screen: star charts joined into graphs, nebulae as flow fields,
    the gravity rift a space-time grid sagging into its well, supernovae as
    wavefronts, asteroid fields as point clouds, planets as survey globes of
    contour lines, Mecatol Rex the hub of the network, the Wormhole Nexus a
    spirograph, the Creuss gate a torus knot, The Dark unmapped, a neural
    network round Thunder's Edge, the Fracture the map itself shattered. A
    sensor sweep crosses a tile now and then; battles get signal traces and
    a phosphor glow, ground battles wireframe buildings on a survey grid.
    (Unlocked by finishing the Trade Wars campaign once that campaign
    exists; open until then.)
  - Miyoo: the Monuments+ pictures were missing from the Miyoo package (the
    monument cards showed no picture) - they're in, kept small in memory.
  - The Blue Reverie check: every card of the five factions read against
    the source again. Caled (Belkosea) now fires at ships in any active
    system, not only in combat. Razalka Gris (Belkosea) and Magruda
    (Atokera) can be used for any player when a person holds them; they,
    Zhroth Khuvad (Qhet) and Garstil (Uydai) ask with "No, and don't ask
    again this round". Colonial Redistribution follows its card with the
    Atokera's Living Metals in play. With Thunder's Edge the Atokera bots no
    longer box their carrier in at home with fighters in round 1.

NEW IN 0.87.0 - the Qhet Republic (Blue Reverie 4)
  - Blue Reverie's fourth faction, a secret unlockable like the others: the
    Qhet Republic, a military republic of shock troops. Finish its new Career
    league, Tempest Vanguard (after the Gold League: four seats, Thunder's
    Edge and Monuments+, a race to 10), to play them - the bots can then
    play them too. Everything on their cards, in the cards' exact wording:
  - Data Recovery: when their units are destroyed during another player's
    action, that player's control token goes on the Qhet faction sheet (the
    sheet shows whose and how many). Black Ops: after winning a combat as
    the attacker, 3 of the defeated player's tokens buy a command token, 2
    action cards or a secret objective.
  - Tempest Squads: 2 more infantry ride along on their turn. Commandos:
    space cannon can't fire at their infantry; Commando II come back to
    their space docks at the start of their turn. Battlecruiser II slips
    past other players' fleets. The Basilisk mech raises 2 infantry on
    every world it takes. The Khage flagship's hits can't be cancelled -
    and Alloy Shipments lends that to the player holding the note.
  - Leaders: Zhroth Khuvad lends the active player a unit upgrade for one
    tactical action (and can be sold in Negotiations); Ghaist Asmora gives
    an extra action after an action in which they won a combat; Tvor Khage,
    for one round, takes their command token back off the active system
    after each win against a player whose token is on their sheet.
  - With Thunder's Edge: Duranium Outfitting (an infantry that can sustain
    damage). With Monuments+: the Sacred Pools, where their fallen infantry
    are carried instead of dying.
  - Their emblem, home worlds in the Retrowave and Voidfall looks, a codec
    portrait, their own lines and a voice over the comms (a draft - it is on
    the sound page for you to mark).

NEW IN 0.86.0 - bots that defend what they hold, Blue Reverie voices
  - Competitive bots now defend their systems - Mecatol Rex, their home,
    their best planets - but only against an attack that is really coming.
    Before it moves, a Competitive bot works out what each rival with ships
    nearby would do on its own turn (with that rival's own way of choosing),
    and which fleet a rival is gathering over several turns toward its
    systems. It sends ships to guard a system only when one of those plans
    attacks it, when the guard would really change how that fight goes, and
    when what it would lose is worth more than its other moves. A big fleet
    parked nearby that has better things to do is not guarded against.
    In a test (a strong fleet gathering next to a lightly held Mecatol Rex,
    20 games), the holder now reinforces it first in 8 games (never before)
    and still holds it after the round in 9 (7 before).
  - The other difficulty levels and the A.I. difficulty play as before.
  - Voices for the Atokera, the Belkosea and the Pharad'n: their made-up
    tongues now play under their lines over the codec, in deals and in
    combat, like every other faction's.

NEW IN 0.85.3 - secret factions, the Pharad'n tombs
  - The Blue Reverie factions are secret unlockables now: the Modules screen
    no longer has a Blue Reverie box. Until you finish a faction's league
    nobody plays it - not you, not the bots - and the faction list shows a
    "?" there. Once unlocked it joins every game you set up (you and the
    bots may both play it). Options > "Unlock everything (testing)" opens
    them all.
  - The Career's three Blue Reverie leagues keep their factions a secret
    until you win (the reward reads "A secret faction").
  - Pharad'n tombs: only the Pharad'n purge a tomb (and capture 2 infantry)
    when they take its planet; another player taking it leaves it there, as
    the card says. Games started in 0.85.0 - 0.85.2 keep the old way.

NEW IN 0.85.2 - the Blue Reverie leagues
  - Three new advanced leagues in the Career, open once you finish the Gold
    League - each one unlocks a secret Blue Reverie faction for you:
      Living Forge Synod   Absol's agendas and Competitive politicians in a
                           race to 12 points
      Arsenal Directive    a war economy with Thunder's Edge and Monuments+:
                           no free refills, no X-1
      Necropolis Eternal   five seats, races to 14, Uncharted Space and
                           Monuments+, you choose the galaxy
    Each has its own rival commanders and its own emblem.
  - New descriptions for the Silver, Gold, Ultimate, Grand, Space Quest '26,
    SCPT Open and Caco Invitationals leagues.

NEW IN 0.85.1 - your profile folder: progress kept between versions
  - On Windows and the Steam Deck your Career progress, unlocks, options and
    the autosave now live in a folder outside the game's folder (Windows:
    Saved Games\Fallen Imperium; Steam Deck: ~/.local/share/Fallen
    Imperium), so a new version keeps them. The first start brings them over
    from your older version by itself (the game's folder or an older copy
    beside it) and says so on the title screen. Options > "Your profile
    folder" shows where it is. The Miyoo keeps its files next to the game.

NEW IN 0.85.0 - Blue Reverie: the Pharad'n Order
  - The third Blue Reverie faction (Modules > "Blue Reverie"): an undying
    empire that pays for its infantry with captured soldiers - and captures
    its own fallen. They start with tomb tokens on up to 14 planets; taking
    one opens it and captures 2 infantry. Everything on their cards with the
    cards' exact wording: Ancient Empire, Dark Purpose, Mark of Pharad'n,
    Immortal I / II, the Sacrotitan mech, the Sedtra flagship, Nokash,
    Avhkan, Pharad'n the Immortal, Death Binding, the Reality-Field
    Impactor, the Hidden Vaults breakthrough (Thunder's Edge games) and,
    with Monuments+, the Black Pyramid. My readings and your answers:
    RULES-CHECK.txt, P1-P13 (Nokash can be sold in Negotiations; Avhkan
    hits either side's infantry; the Impactor's anomaly is picked on the
    map; since 0.85.3 only the Pharad'n purge a tomb when they take it).
  - Tombs on the board: a small stepped pyramid with a glowing doorway at
    the foot of its planet (map) or beside it (expanded tile). The faction
    sheet's tray counts their captured infantry and the tombs still closed.
  - Their emblem, Retrowave / Voidfall home planet (Phar, a desert tomb
    world), a codec portrait, their own lines and the Black Pyramid's
    picture; the bots play them with their own strategy and two faction
    traits (Tomb Raiders, Endless Legion).

NEW IN 0.84.1 - your 0.84.0 notes
  - Negotiations: a SEND OFFER button at the top right of the offer screen,
    always in view (it was the last row of the scrolling list). Click it or
    press START / Enter; it is grey while the offer is empty or not allowed.
    The old row at the end of the list still works too.
  - The superweapon megastructure no longer floats: the cannon sits in a
    mount ring on a brutalist breech house to its right, with power lines
    that glow as it charges.
  - Superweapon tokens stand on the right edge of their planet, above the
    units' badges (in 0.84.0 a "2D" badge could hide them); in the expanded
    tile they sit just off the planet's edge with their name.

NEW IN 0.84.0 - Blue Reverie: the Belkosea Allied States
  - The second Blue Reverie faction (Modules > "Blue Reverie"): an arms race
    of five superweapons - Availyn, Caled, Glatison, Grom and Mors - built on
    their planets with Classified Developments and fired "at any time" (on
    their turn, or at the start of each round of a combat they fight).
    Everything on their cards with the cards' exact wording: Arrogance, the
    Wyvern fighters that fight on the ground, the Uzean Wardog mech, the
    Ascendancy flagship, Razalka Gris, Ciphus Gault, Spike, Mercenary
    Sortie, Synchrony Matrix, S.O.L.G. Industries Group on Conviction, the
    Trinity Stockpile breakthrough (Thunder's Edge games) and, with
    Monuments+, the Armageddon Project. My readings: RULES-CHECK.txt, S1-S18.
  - Superweapons on the board: a grey sphere with a glowing slit on its
    planet (map, expanded tile), in their play area, and in the faction
    sheet's tray - Y opens the Superweapons window: the five cards round the
    megastructure firing its plasma cannon.
  - Caled's line: while you pick a system to activate (or are asked to use a
    superweapon in a combat), the map shows how far Caled sees along its six
    straight lines, and a line to the system under the cursor - green when
    Caled can fire there, red where an anomaly or the board's edge stops it.
  - Their emblem, Retrowave / Voidfall home planet, a codec portrait and
    their own lines; the bots play them with their own strategy and two
    faction traits.

NEW IN 0.83.0 - Blue Reverie (a fan-made module by TacticBlue): the Atokera Legacy
  - Title screen > Modules > "Blue Reverie": its factions join the New Game
    faction list (their own group) and the random pool. The first one is the
    Atokera Legacy - living metal that turns every world it holds into a
    forge; Belkosea, Pharad'n, Qhet and Uydai come one by one. A saved game
    keeps the module it started with.
  - Everything on the Atokera's cards, with the cards' exact wording:
    Synthesis (every readied planet produces and is shielded), Living Metals,
    the Kohi flagship, the Obelisk mech, Mirrorshard cruisers, Modular
    Designs, Magruda, Ordagka, Kapoko Vui, Tri-Weave Shielding, the Panoply
    Animus breakthrough (Thunder's Edge games) and, with Monuments+, the
    Deepmantle Interface monument. My readings: RULES-CHECK.txt, B1-B12.
  - Their emblem, Retrowave / Voidfall home planet, a codec portrait and
    their own lines in negotiations and battles.
  - The bots play them with their own strategy (agenda-phase politics and
    production everywhere) and two faction traits.

NEW IN 0.82.5 - a tester's report
  - Voting with Elder Qanoj (the Xxcha commander): the vote screen's total
    now counts its 1 extra vote per planet (a 2/0 planet showed "Votes: 0";
    the game itself always counted the vote), and the screen says so.

NEW IN 0.82.4 - Monuments+ (a fan-made module by Cacotopos, after Blarknob's Monuments)
  - Title screen > Modules > "Monuments+": every faction gets its own
    monument - all 24 Prophecy of Kings factions and the Council Keleres, the
    Thunder's Edge factions and all 34 Discordant Stars factions (the Rhodun's
    card has two sides). A saved game keeps the module it started with.
  - A monument is a structure, raised with the Construction card (Monuments+
    replaces the Construction card: "If your monument is not on the board, you
    may place it"); it stands only on the planets its card allows (the icons
    on the card) and is lost with the planet, like a PDS or a space dock.
  - Each monument has its own ability, with the card's exact wording; the
    rules follow the Living Rules first, then the Monuments+ rulebook, then
    the online version (my readings are in RULES-CHECK.txt, M1-M80).
  - Menu > Monuments shows every monument in the game (animated pictures from
    the Monuments+ card art, turned into pixel art), where each one stands, and
    the full card on A. On PC a temple button on the map opens it.
  - Also from Monuments+: 3 action cards (Festival, Rebel Bombing,
    Renovation), 2 agendas and 2 secret objectives.
  - The bots raise their monuments where the ability works best and use
    every ability.
  - All of Monuments+ is new in this build (its RULES-CHECK sections 0.82.0 -
    0.82.4: M1-M80, with the rules pass over every card in M74-M80); also the
    Debris Field's reminder token on the map.

NEW IN 0.81.1 - Absol's Political Secret, scroll bars, the mouse wheel
  - With Absol's Agendas ticked, Political Secret is Absol's version: "When
    you cast votes: You may exhaust up to 3 of its owner's planets and cast
    votes as if you controlled the exhausted planets. Then return this card
    to its owner." You're asked while casting your votes (even with no ready
    planets of your own). Games started in 0.81.0 keep the original card.
  - Every list with more than fits on screen now has a slim scroll bar on
    its right side (click above or below the handle to page through it).
  - The Units screen shows all 11 units at once (the mech card was easy to
    miss below the first two rows).
  - The mouse wheel moves the list itself in the deal screen and the card
    screens (Units, Technology, research ...): the highlight only moves
    when it would leave the screen.

NEW IN 0.81.0 - Absol's Agendas (a fan-made agenda deck by Absol197)
  - Title screen > Modules > "Absol's Agendas": tick it and its 60 cards
    replace the normal agenda deck in your next games (untick it for the
    normal deck). A saved game keeps the deck it started with.
  - The cards use their exact printed wording (checked against Absol's own
    Version 4 cards), and the rules follow his rulebook and FAQ.
  - New kinds of votes: elect a non-home planet (Mecatol Rex allowed) or a
    unit upgrade technology. Emergency Session is not voted on: it adds one
    more agenda at the end of the agenda phase.
  - A tie for "the player who cast the most votes": the speaker decides.
    "Exhaust the X strategy card": nobody can pick that card in the next
    strategy phase.
  - Many laws carry control tokens or go into play on their "Against" side:
    Menu > Laws shows the tokens, the side in play and exhausted cards;
    "All agendas" lists the deck in play.
  - The bots know every card: how they vote, what they choose, when they
    spend a law's tokens.
  - Long cards fit: the agenda card shrinks its text when it must, and the
    side panel shows the whole text during the vote.
  - The game now says it is not affiliated with or endorsed by Asmodee or
    Fantasy Flight Games (title screen and Credits).
  - RULES-CHECK: what Absol's rulebook settled, two questions for you, and
    my choices where the cards still leave room.

NEW IN 0.80.11 - the Career, and rival commanders in Casual Game
  - The Tournament is now called the Career (title screen > Career): the
    same ladder of leagues against rival commanders who remember you.
  - Beat a rival - finish above them in a league game - and they become
    one of your commanders: a banner shows it the first time. Nothing
    tells you about this before it happens.
  - Casual Game > Factions & seats > Personality: once you have beaten a
    rival, a "Rival commanders" list appears under the ten personalities.
    Seat one and they play with their own personality, bring their own
    faction when the seat's faction is Random, show their name on the
    Players screen and at the end of the game - and they remember your
    Career games with them: break promises to them in a league and they
    come to your table holding a grudge.
  - Winning a league for the first time shows its emblem and its faction
    colour in the same banner.
  - Their cards on a league's Rivals page say "In Casual Game" once beaten.
  - Options > "Unlock everything (testing)" opens every commander too.

NEW IN 0.80.1 - two players' reports from GitHub
  - Keeping a secret objective (at the start of a game): the two secret
    objectives now show as two cards side by side. With the mouse, the
    first click on a card picks it out in gold and says "Click again to
    keep it"; a second click keeps it - one stray click can't keep the
    wrong one. With a controller or the keyboard: left / right, then A.
  - The Vuil'raith can build with their own captured units again. When
    The Terror Between captures their own ships, those ships no longer
    block building that kind of ship: Amalgamation gives them back to build
    it (they were refused with "none left"). Games started with 0.80.1 have
    this; older saves play as before.

NEW IN 0.80.0 - the Tournament (league mode)
  - Title screen > Tournament: a ladder of 17 leagues. Each league is a
    season of games against the same named rival commanders. Start with
    the Bronze League; finishing a league opens the next ones.
  - Every game's places earn league points (1st 6, 2nd 4, 3rd 3, 4th 1);
    shared places split the points, rounded up, and a player knocked out
    finishes last. +1 for each bonus: take Mecatol Rex first, win before
    round 7, finish above your rival, keep every promise you make, knock a
    player out, hold Support for the Throne from 3 players - and in the
    Thunder's Edge leagues hold Mecatol Rex and Styx, or every planet in
    the Fracture.
  - Reach the league's target first to win it. If a rival gets there
    first, or the game limit comes and someone else has the most points,
    the league is lost and starts again from 0.
  - Before most games there is a faction draft: a random seat picks first,
    then round the table, and the last to pick is the speaker. Some
    leagues have you pick one faction and keep it for the whole season.
  - Your rival: the commander nearest you in the standings sits at your
    table - finish above them for +1. Rivals remember every game with you
    (who finished above whom, promises you broke to them) and come to the
    next game with a grudge.
  - Each league keeps its own saved game: quit at any time and continue it
    from the league's page. Your casual game's save is separate.
  - Winning a league gives its emblem (shown under the title menu) and its
    faction colour: the 16 new colours are now earned in the Tournament
    (the classic eight are always open). Options > "Unlock everything
    (testing)" opens every league and colour.
  - Y on the Tournament screen swaps the list for a map of the leagues;
    X shows a league's rivals. The Custom League (Tournament Builder)
    comes in a later build.
  - The title menu: Continue game, Campaigns, Tournament, Casual game ...
    (Device tests moved into Options).

NEW IN 0.75.0 - eight new faction colours
  - New Game > Factions and seats > Colour now has a third column with
    eight more colours (24 in all):
      Brown - plain, like the classic eight.
      Retro Sunset - orange melting into purple; the line between them
        rises and sinks, and big pieces show the bands of a retro sun.
      Crystal - cut ice: its facets catch a turning light, a cold sheen
        runs over it and it glints.
      Ash - a grey crust with embers smouldering in its cracks; now and
        then a spark rises off it.
      Prismatic - a soft rainbow drifting across it, with a holographic
        sheen.
      Wireframe Green and Wireframe Blue - dark inside, every edge drawn
        as a glowing line over a faint grid, with a scan line running down.
      Rose Gold - polished rose gold that glints, like Gold.
  - They show everywhere a faction's colour does: units, tokens, the map
    borders, the faction web and the sheets.
  - Every colour is open to everyone for now; they become unlockables
    when the unlock system comes.

NEW IN 0.74.0 - the A.I. difficulty (experimental)
  - A fifth difficulty above Competitive: A.I. Pick it for any computer
    seat in New Game > Factions and seats (Difficulty column). An A.I.
    player has no personality - no archetype, grudges or betrayals - and
    makes every choice only to win.
  - It thinks ahead: before its big choices (the strategy card it takes,
    what it does with its turn, the system it activates) it plays its best
    few options out to the end of the round on copies of the game, and
    takes the one that leaves it best placed. While it does, a small
    "(A.I.) is thinking" marker shows over the map - usually for a second
    or less.
  - It never cheats: in those copies, the cards it can't see (other
    players' action cards and secret objectives, the order of every deck)
    and the dice are dealt again at random. It gets no extra resources.
  - It judges deals coldly: promises from a player who has broken promises
    before are worth less to it, and it keeps its own word unless breaking
    it stops someone winning or wins the game.
  - The other difficulties play exactly as before.

NEW IN 0.73.8 - the Obsidian unmasked
  - When the Firmament (a computer player or you) casts off its mask and
    becomes the Obsidian, the space behind the map slowly turns crimson
    while a rising scream swells - countless voices screaming across the
    galaxy. Then the screams stop dead, the Fracture's tearing sound comes
    back far deeper and badly distorted, and the same ripple runs out over
    the whole map - from the Obsidian's home system. The log's line
    appears along the top with a line under it: "A trillion voices cried
    out across the stars - and then the galaxy fell silent." Then the
    crimson drains away.

NEW IN 0.73.5 - the Fracture tears open
  - In games with Thunder's Edge the Fracture is hidden until it comes into
    play (its place on the map stays free, so nothing moves when it comes).
  - When it appears - by a breakthrough's roll or by an ability - the whole
    map ripples out from Styx, a crimson wave splitting the colours as it
    runs over the galaxy, with a cosmic, eldritch screech as spacetime tears
    open. The log's line, "The Fracture tears open at the edge of the
    galaxy.", appears along the top of the screen.

NEW IN 0.73.0 - the Age of the War Sun
  - The first time anyone in a game gets war sun technology (researched or
    gained any other way - once a game, for the first player only), a
    scene plays: the horizon of an ice planet, two ships flying past the
    camera and away into space, the camera slowly looking up past the
    traffic to a moon-sized war sun being built - "Technology Discovered.
    The Age of the War Sun Approaches." With its own sounds: the two ships
    going by, then war drums over a drone building up as the war sun comes
    into view. The music dips under it.
  - A (or a click) moves on; A pressed early skips the rest. Under MENU >
    Cards: Timed, it plays through on its own. At Instant speed it is left
    out.

NEW IN 0.72.0 - mouse polish and your own keys
  - Every button and clickable thing lights up under the pointer the same
    way on every screen: a gold edge. (In lists, the row you point at is
    chosen, as before.)
  - Hold Shift while moving the camera (WASD): it goes two and a half
    times as fast.
  - Edge scrolling: Options > Edge scrolling. Off unless you turn it on;
    then the map moves when the pointer touches the edge of the screen.
  - Your own keys: Options > Controls and key bindings. Choose an action
    and press the key you want. If another action had that key, it takes
    this one's old key; "Put every key back to the defaults" undoes it
    all. The key hints on screen show your keys.

NEW IN 0.71.0 - combat reactions
  - In one fight in three, space or ground, both sides' portraits come in
    at the lower corners of the battle, outside its hexagon: the attacker
    speaks first, then the defender answers, each with its voice, as the
    fight starts. The fight doesn't wait for them.
  - Every faction has three lines for attacking, being attacked, invading
    and being invaded, plus lines for its home being attacked, a fight at
    Mecatol Rex and a rematch with someone it fought earlier in the game.
  - Rivals (139 pairs - old enemies, kin, allies, grudges) have lines of
    their own for each other, used first when they meet.
  - A faction doesn't repeat a line until it has used its others.

NEW IN 0.70.0 - the sounds you approved (rounds 5-9 of the drafts)
  - Moments that were silent: your turn, a new round, a strategy card
    taken, an action card played, a technology researched, objectives
    scored (public and secret), a planet taken from another player, an
    agenda revealed and the ruling, deals made and refused, a betrayal,
    Kingslay, the dice, a relic gained, a hero unleashed (a warning) and
    the victory fanfare when you win.
  - The comms screen: a call coming in, the channel opening and closing,
    accepted, declined, a counter-offer, a threat, and the red alert of a
    broken promise.
  - A voice for every faction (a made-up tongue over the comms) as its
    lines type out: in your negotiations, when bots deal with each other,
    and on the betrayal screen.
  - All under the Sounds volume. None at Instant speed or while you hold A
    to speed the game up.

NEW IN 0.69.0 - map sounds
  - The grim sounds you kept from the drafts are in the game:
      - a short air-raid siren when someone activates a system that holds
        another player's units (with the red flash)
      - invasions: drop pods when mechs land on a defended planet, boots
        when only infantry land on one, a landing burn when nobody defends it
      - each faction's own sound as its ships move (all 65 factions)
  - Options > Map sounds: On / Off (on at first; the Sounds volume sets how
    loud). At Fast speed fewer of them play, at Instant none.

NEW IN 0.68.1 - a Titans of Ul fix
  - Ouranos, the Titans flagship, could replace a PDS that Awaken had only
    just placed in the same activation. It now replaces only a PDS that was
    already in the system when you activated it (your ruling). Games started
    before 0.68.1 keep the old behaviour, so their saves load unchanged.

NEW IN 0.68.0 - the music player: your own music in games
  - Title screen > Options > Music player. Put your own MP3 files in the
    "My Music" folder next to the game (folders inside it work too - one
    per album, say); the player lists them by their title and artist.
  - Choose what a game plays: the game soundtrack (as before - still the
    default), My Music, or both; in order or shuffled. Tick songs off to
    skip them. When a song ends the next one starts.
  - Listen to any song right there (X, or click Listen); the title
    screen's theme comes back when you leave. The title screen always
    keeps its own music.
  - Added songs while the game runs? Y (or "Look for new songs") looks in
    the folder again.
  - The player is only on the title screen, not in a game: games simply
    play what you chose. Your choices are remembered.
  - Only MP3 files play; the player says how many other music files
    (FLAC, M4A, WAV ...) it skipped.
  - Song titles with accents, Greek or Cyrillic letters now show properly.
  - No rule or computer-player changes: saved games load as before.

NEW IN 0.67.0 - the screen buttons move into the top banner
  - The SCREENS panel's buttons (Objectives, Laws, Your cards, Faction
    sheet, Units, Technology, Planets, Players, Game log) are now small
    pictures in the empty middle of the top banner, so nothing covers
    the map. Rest the pointer on one for a second to see its name.
  - A click opens that screen in its pop-out window as before: drag it,
    fold it, close it. Another button switches the window to its screen.
    A folded window waits at the top right of the map.
  - With Galactic Events in play, their button is the last picture (the
    purple one). In the agenda phase the "Waiting for you" tag sits to
    the left of the buttons.
  - The buttons appear once you use the mouse, like the panel did. On a
    4:3 or the original 640x480 picture the banner has no room for them,
    so the floating SCREENS panel stays there.
  - No rule or computer-player changes: saved games load as before.

NEW IN 0.66.0 - balance pass, part 1: the three weakest factions
  - The computer players were measured faction by faction (Competitive,
    6 players, the faction always in the same seat). A fair share is 1
    win in 6 (16.7%); the ten weakest won 6-11%. This version works on
    the bottom three; the next ones follow in later versions. Every
    change below was tested in 360-630 games and kept only if it helped
    in each separate batch of test games.
  - Savages of Cymiae: Autonetic Memory now takes the free infantry in
    rounds 1-3 and draws normally after that. Taking a card from the
    discard pile makes them discard one (Cybernetic Madness), so it only
    swapped cards and their hand never grew. Wins: 6.2% -> 11.3%.
  - Roh'Dhna Mechatronics: they now scrap carriers they no longer need,
    and damaged dreadnoughts, with Recycled Materials - which also brings
    out their mech. They no longer turn new space docks into war suns
    (Industrious): those war suns can't move, and every way of using
    them more cost the computer players wins. You can still use it.
    Wins: 11.1% -> 12.1%, a small gain.
  - Zealots of Rhodun: unchanged - none of the six changes tested
    helped them.
  - Computer players only: saved games load as before.

NEW IN 0.65.0 - the computer players vote like people
  - Each computer player now plans its votes for the whole agenda phase.
    It weighs what each outcome means to it (its faction and personality
    count too), reads the votes already cast and who still has to vote,
    then holds back, casts enough to swing it, or abstains.
  - Votes spent on the first agenda are gone for the second, so it keeps
    some for what the second card is likely to be - and if it put that
    card on top with Politics, it knows exactly what it is saving for.
  - Every computer player has a voting style from its personality:
    Spenders go big on the first card, Savers keep most for the second,
    Splitters spread their votes over both, Brokers sell their votes to
    whoever cares. Chaotic players pick a new style every round.
  - Computer players that don't care about an agenda offer to sell their
    votes. The Nekro Virus no longer sells votes it can't cast.
  - Laws the computer players used to ignore (Enforced Travel Ban,
    Wormhole Reconstruction, Nexus Sovereignty, Checks and Balances,
    Regulated Conscription, Incentive Program and others) are now judged
    by the board, so they get voted on.
  - Display and computer players only: saved games load as before.

NEW IN 0.64.0 - the opponent talks about you on your offer screen
  - When you open an offer to a computer player, a band above the rows
    switches on its portrait and it says a line about YOU, typed out
    like the comms codec. It picks the sharpest thing between you: a
    promise you broke, a fight you started, your lead in points, a
    promise you kept, deals you made together, or a shared border -
    and after the round-3 reveal how it feels about you (Friendly,
    Wary or Hostile). A plain greeting when there is nothing yet.
  - Every faction has two lines for each of those moments (1,300 new
    lines, in each faction's own voice). Broken promises, attacks and
    hostility show in a red box.
  - Tags beside its name on the right list what lies between you
    ("Neighbours", "You broke a promise", "2 deals made", ...).
  - The L1Z1X: whenever they say "Lazax", the a's and 1's of that word
    glitch back and forth (Lazax / L1z1x) - in every line they say.
  - Display only: your saved games play on exactly as before.

NEW IN 0.63.0 - the New Game screen from your document
  - New Game has five rows now: Players, Factions & seats, Victory points,
    Galaxy and Game options. A (or a click) on a row opens its window.
  - Players: the count with an example map for it, and Hyperlanes as a
    tick box - the map changes as you change them.
  - Galaxy: Draft, Random and Seed buttons; the seed can be typed on a
    keyboard (or stepped with the arrows, L1/R1 by 100, X for a new one).
    "Fair slices" (ticked = as before) evens out every seat's slice or
    draft hand; untick it for an unbalanced galaxy where some seats start
    richer. The window shows the map (the seed's own, or an example) and
    what each seat's slice holds, and how far apart the richest and the
    poorest are.
  - Game options: Mecatol Rex, Round 1 trade and AI speed moved here.

NEW IN 0.62.1 - a Confirm button on Factions & seats
  - The seat table has a Confirm button at the bottom: click it, or move
    down past the last seat (or up past the first) and press A or START.
    It keeps your choices and goes back to the New Game screen. B,
    Backspace and a right click still do the same.
  - A click on the table's background (not on a seat, a cell or the
    button) no longer opens the highlighted cell's choices.

NEW IN 0.62.0 - Factions & seats windows and 8 new colours
  - Factions & seats: A (or a click) on a seat's Colour, Difficulty or
    Personality opens a small window beside it with every choice - the
    colours with their swatches (a taken one is greyed and says which seat
    has it), the four difficulties with what each does, the personalities
    with their descriptions. Point with the D-pad or the mouse, A or a click
    takes one, B or a click beside the window closes it. Y and X still step
    back / pick at random.
  - 16 colours: the classic eight and eight new ones that move - Gold,
    Silver and Bronze (a light runs over them and they glint), Luminescent
    Green (a glow that breathes), Hatred Crimson (a glow that beats like a
    heart), Pearlescent (soft tints drift over it), Ion Cyan (small arcs of
    lightning crackle off it) and Void (black, with stars inside). They show
    on the map (borders, homes, planets, flags, control and command tokens,
    ships and their counts), on the expanded tile, in space battles, on mechs
    in ground battles and on the Negotiations web. Names in Void and Hatred
    Crimson are written a little lighter so they can be read.
  - Computer seats on Auto keep to the classic eight: the new colours are
    only ever picked (later they can become unlockables). Older saves keep
    their colours.

NEW IN 0.61.3 - the map list from your document
  - Windows: the picture now goes through DirectX and waits for the
    screen's refresh, so moving the map no longer tears (Voidfall too). If
    the screen ever stays black, add the line  gdi=1  to settings.cfg in
    the game's folder to go back to the old way of drawing.
  - Picking on the map: a question whose choices are planets in several
    systems (Construction, taking a unit back from the board, many faction
    abilities) lights those systems up on the map - point and click (or A)
    on one; with several choices there you get a short list of just those.
    Y still shows the whole list. A new tile (Star Charts, Age of
    Exploration, Dark Energy Tap) shows the empty spaces at the edge of the
    board to click.
  - Space instead of Enter: lists where you choose several (Trade's X-1
    offers and the like) end in a Confirm row, and the offer screen in
    Negotiations ends in a "Send the offer" button - Space, A or a click
    (Enter still works).
  - Pop-out windows (the SCREENS panel) have a minimize button: the window
    folds into a small strip under the panel and the game goes on; the
    strip's other button (or the panel's button) opens it again.
  - Your cards: the tabs never run over the title (with five tabs they use
    a smaller font).

NEW IN 0.61.2 - abilities can take a unit back too; more minor factions; menus
  - Taking a unit back from the board (Living Rules 23.4a) now works for
    every ability that places a unit too - a mech from Self-Assembly
    Routines, an exploration card's cruiser, a faction's deploy ability and
    so on. When none of that unit is left, the game asks which of yours
    comes off the board (from a system without your command token), always
    with "Don't take one back" - an ability can never force it - and asks
    once more before the piece goes.
  - Minor Factions (galactic event): the Ghosts of Creuss and the Crimson
    Rebellion can now be minor factions - their Creuss Gate or the Sorrow
    takes the spot and their home system sits beside the board, joined by
    its wormhole. The Council Keleres comes on one of its three possible
    homes (Mentak, Xxcha or Argent, if free), and the Firmament / the
    Obsidian on a random side (the Thunder's Edge rulebook).
  Games started with 0.61.2 have these; older saves play as before.
  - Menus over the map: pointing at a question's panel, the side panel, a
    pop-up or a button no longer moves the map's cursor to the tile
    underneath, and a click there never reaches the map (no faction tiles
    or Thunder's Edge opening by accident). Beside the menus the map
    follows the mouse as before.

NEW IN 0.61.1 - take a unit back from the board (Living Rules 23.4a)
  When you would place a unit and none of that kind is left in your
  reinforcements (fighters and infantry never run out), you may now take one
  of yours off the board - from a system without your command token - and
  place it at once. It works when you produce units (any production) and
  when you place a PDS or space dock (Construction and the like). The game
  always warns you first: the production screen says how many units come
  off the board and asks before you pay, and after you pick the piece a box
  asks "Take this piece off the board?" (A removes it, B picks another).
  A damaged unit taken back comes back repaired. Computer players only take
  back idle units. Games started with 0.61.1 have this rule; older saves
  play as before.

NEW IN 0.61.0 - every card in its own words, a sharper New Game screen
  The card-wording passes: every kind of card that still had our own short
  description now shows the card's own text - public and secret
  objectives, exploration cards (Prophecy of Kings and Uncharted Space),
  the strategy cards (with Thunder's Edge's Construction and Warfare), the
  generic promissory notes, the legendary planets, the Thunder's Edge and
  Uncharted Space action cards and the galactic events. Each was checked
  against the Living Rules and its card, and what didn't follow the card is
  fixed (games started with 0.61.0 - older saves keep the old rules):
  - Only one objective during or after each combat (Living Rules 61.7):
    when one fight fulfils several of your secret objectives, you pick one.
  - Action-phase secrets score only in the action phase, agenda ones in
    the agenda phase; Dictate Policy scores at the start of the agenda
    phase when 3 laws are already in play.
  - Without the Codex, Make an Example of Their World, Turn Their Fleets to
    Dust and Fight with Precision are the first printings (fighters count
    for Turn Their Fleets to Dust).
  - Betray a Friend counts only the promissory notes in your play area.
  - The Ghosts of Creuss' home system is on the edge of the board;
    Terraform, Ul the Progenitor and the Nano-Forge are attachments.
  - New: Codex III's six frontier cards (Entropic Fields, Keleres Ship,
    Dead World) are in the frontier deck in games with the Codex.
  - Merchant Station's refill answers a Trade Agreement; Functioning Base
    and Local Fabricators let you pick a trade good or a commodity to
    spend; a Demilitarized Zone's planet card can be traded in the agenda
    phase.
  - The Alliance goes back when you activate a system with its owner's
    units; Political Secret also stops Quash and Galactic Threat.
  - Brilliance can give a player their breakthrough; Contagion works after
    a bombardment; Mystic Library can gain a unit upgrade; Bi-Phasic
    Generators can put a frontier token in a supernova.
  - A computer game could stop on a Miscount Disclosed revote with nothing
    to vote for - fixed.
  RULES-CHECK.txt lists every call made on the way (W1-W28), with two
  questions for you (W19, W20).
  The New Game screen's Retrowave backdrop is now as detailed as the
  title's, with a new Federation cruiser and its fighters flying past.

NEW IN 0.60.0 - the Voidfall title, the agenda and relic passes
  The Voidfall title: with the Voidfall tileset the opening ends on a
  battlefield instead of a planet - a neon twilight of orange and purple
  over a dead, cratered plain full of ruins, warships and dreadnoughts
  above. Human troopers in grey-blue armour fight blue-skinned warriors in
  gilded armour from cover; walkers trade Gatling lasers and 3-second blue
  beams and blow up in a flash, a fireball and a shockwave, leaving burning
  wrecks; now and then the Sol dreadnought's bombardment lands anywhere on
  the field. The fallen stay for minutes. The Voidfall opening plays at
  start-up whenever Voidfall was the last tileset used.
  The opening's closing swell now blends into the title song, which starts
  from its beginning after the opening (not where it stopped last time).
  The agenda pass: all 50 agendas were checked outcome by outcome against
  their cards (99 checks); their texts are now the cards' wording. Fixed
  (games started with 0.60.0 - older saves keep the old rules):
  - Enforced Travel Ban and Nexus Sovereignty only stop MOVEMENT through
    those wormholes; space cannon still fires through them and players
    joined by them are still neighbours (the official FAQ).
  - Miscount Disclosed: the law stays in play during its revote (FAQ).
  - Representative Government: no extra votes (Zeal, Blood Pact).
  - Wormhole Research and Ixthian Artifact: you may decline to research.
  - Research Grant Reallocation offers Thunder's Edge and Discordant
    Stars factions their own technologies.
  - Economic Equality: the 5 trade goods are gained (Pillage can follow);
    eliminated players get none.
  - Classified Document Leaks: a leaked secret no longer counts toward its
    scorer's secret objectives (FAQ).
  - Committee Formation is used after the riders, just before the vote.
  - Space stations can't be elected as planets.
  The relic pass: all 27 relics checked; their texts are now the cards'
  wording. Fixed: The Codex takes several copies of one card; Neuraloop
  draws its objective from the unused ones (the game no longer runs out of
  objectives a round early); Maw of Worlds offers a faction's own
  technologies; the Crown of Thalnos destroys each unit that rerolled
  without a hit (not one unit per missed die); the Stellar Converter
  destroys neutral units too.
  New relics: the three Codex II relics - Dynamis Core, JR-XS455-O and
  Nano-Forge - join the relic deck in games with the Codex or Thunder's
  Edge.

NEW IN 0.59.70 - a new title screen, and the last ten Discordant Stars
factions
  A new opening: the game starts on a black screen with scrolling stars;
  "Fallen Imperium" appears letter by letter in the Lazaxian alphabet, each
  letter turning into English a moment later, each with its own sound - the
  title music waits until the name is complete. The view then pans down to a
  nuclear-battered world whose night side glows with the web of its one
  great city, a space station above it and ships coming and going. Any
  button skips the opening.
  With the Retrowave tileset (the default) this animated world stays behind
  the title and its menus, which take a see-through neon look; with
  Simplistic or Voidfall the title keeps its Simplistic background.
  The faction debug pass, part 6: the Nivyn Star Kings, the Nokar Sellships,
  the Olradin League, the Roh'Dhna Mechatronics, the Tnelis Syndicate, the
  Vaden Banking Clans, the Vaylerian Scourge, the Veldyr Sovereignty, the
  Zealots of Rhodun and the Zelian Purifier, checked card by card against
  the Discordant Stars Reference - all 64 factions are now through the pass
  (the calls made on the way are in RULES-CHECK.txt, N1-N49). Agents that
  work "for any player" now ask each player who can use them. Games started
  before 0.59.70 keep the old rules, so their saves replay the same.
  - Nivyn: the home system is a gravity rift; Suldhan Wraeg before the
    ability, for any player; Krill Drakkon stays until the end of the round.
  - Nokar: Sal Sparrow after any player's movement; Starsails stays until
    the end of the round.
  - Olradin: Exemplar's two sides the right way round; Baggil Wildpaw for
    any player; Rallypoint needs the flagship to move.
  - Roh'Dhna: Rond Bri'ay after any player's production; B-Unit 205643a with
    the Alliance too.
  - Tnelis: Davish S'Norri at any player's invasion; Fillipo Rois with the
    Alliance too.
  - Vaden: no limit on control tokens on their sheet; Fine Print by your own
    strategy cards; Yudri Sukhov at any player's turn.
  - Vaylerian: Yvin Korduul when any player gains a planet; Clan's Favor,
    Dyln Harthuul and Gravitic Disruption as their cards.
  - Veldyr: Solis Morden when any player spends resources; each Aurora
    Stormcaller mech has the ability.
  - Zealots: Priestess Tuh after any player researches; Bishop Ulin with the
    Alliance too; Favor of Rhodun and Sanctification Field as their cards.
  - Zelian: the home system is an asteroid field; World-Cracker, Impactor I,
    Hyperkinetic Ordnance, Zelian A and the Collider as their cards.
  - Crimson Rebellion: they start the game with Resonance Generator and
    roll for the Fracture before the first round.
  - Bots: Sardakk bots research Valkyrie Particle Weave more often and
    Creuss bots place wormhole tokens to unlock Sai Seravus (both won more
    in the tests).

NEW IN 0.59.40 - the faction debug pass, part 5: twenty-four Discordant
Stars factions
  The Augurs of Ilyxum, the Shipwrights of Axis, the Bentor Conglomerate,
  the Celdauri Trade Confederation, the Cheiran Hordes, the Savages of
  Cymiae, the Dih-Mohn Flotilla, the Edyn Mandate, the Florzen Profiteers,
  the Free Systems Compact, the Ghemina Raiders, the Ghoti Wayfarers, the
  Gledge Union, the L'tokk Khrask, the Berserkers of Kjalengard, the
  Kollecc Society, the Monks of Kolume, the Kortali Tribunal, the Kyro
  Sodality, the Lanefir Remnants, the Li-Zho Dynasty, the Mirveda
  Protectorate, the Glimmer of Mortheus and the Myko-Mentori: every card
  checked against the Discordant Stars Reference, one at a time (the
  game's texts now follow the cards). Games started before 0.59.40 keep
  the old rules, so their saves replay the same.
  Agents and other abilities that work "for any player" now ask a person
  each time, with "No, and don't ask again this round"; a bot that
  promised its agent to someone in a deal keeps that promise.
  - Augurs: Clodho for any player; Read the Fates is an action.
  - Axis: Military Industrial Complex, TckVsk, Demi-Queen, Shipmonger and
    Rift Engines as their cards.
  - Bentor: Ancient Blueprints at once; Ken Tucc in any order; Merged
    Replicators' match.
  - Celdauri: George Nobin, Titus Flavius and Supremacy as their cards.
  - Cheiran: Lithodax barrage, Brood Pod, Operator Kkavras, Spc. Phquaiset
    and Thakt Clqua as their cards.
  - Cymiae: Autonetic Memory's order, Cybernetic Madness, Skhot for any
    player, Koryl Ferax moves a mech, Unholy Abomination II one by one.
  - Dih-Mohn: Aegis for another Aegis, Jgin Faru for any player, Maximus
    never beside enemy ships, Exodus Engineering, Verrisus Ypru every round.
  - Edyn: Grace pays its token, Kadryn at Imperial / Unity, Sigil
    anomalies, Midir's order, Unity Algorithm once a phase.
  - Florzen: Mercenaries up to 2 fighters; Sal Gavda in the same system,
    on any player's turn.
  - Free Systems: Cordo Haved copies every legendary planet ability at its
    own moment, for any player.
  - Ghemina: the Rule of Two for the Lady and the Lord; Skarvald & Torvar
    for any active player.
  - Ghoti: Becece for any producing player; Tioleombp lets you choose the
    ship.
  - Gledge: Durran for any producing player; Dhonraz Installations as the
    Reference card.
  - L'tokk Khrask: Udosh B'rtul for any paying player, the Grove's
    influence, Meteor Slings / Stone Speakers, Splintering Gale.
  - Kjalengard: Glory's research for the units that fought; Merkismathr
    Asvand at any combat; Ygegnad any command token.
  - Kollecc: fighters can be cloaked; AI Survey shows all 3 exploration
    decks or the relic deck; Captain Dust for any player; Shroud of Lith
    at any player's move.
  - Kolume: Omniscience Field at any activation; Coil Overcharge without
    extra dice, with Starfall Gunnery's ships.
  - Kortali: the Kortali assign the Ruthless hit; Tempest Drive any
    command token; Queen Lucreia at any player's ground combat; Queen
    Lorena against the anti-fighter barrage; Justicar keeps its shield.
  - Kyro: Contagion against space cannon defense, and on your own and home
    planets; Plague Reservoir; Silas Deriga through the Alliance; Tox at
    any player's ground combat.
  - Lanefir: War Stories once per action; Memory of Dusk at any tactical
    action; Vassa Hagi at any exploration; The Venerable swaps relics in
    play; Erasure Corps 2 commodities.
  - Li-Zho: Vasra Ivo for any player; Dume Tathu with only fighters;
    Khaz-Rin's home planets; Oro-Zhin's swap; a Feint is revealed.
  - Mirveda: Privileged Citizenry's limit; Combat Drones; Rapid Excavation
    and Logic Machina as their cards; Assault Machina and Wrath Machina.
  - Glimmer of Mortheus: their home system is a nebula; Illusory Presence
    without their own vote; Walik for any player and any new unit.
  - Myko-Mentori: Divination one Omen die per die, on every roll of
    theirs; Lactarius Indigo before a roll, as the card says; Psychoactive
    Armaments per unit; Amanita Muscaria with a commodity or a trade good;
    Dreamwalkers as the card; the Soul Cage can resolve heroes that
    trigger on an event, not only actions.
  Also: the Encrypted Trade Hub lets a law change hands in a deal; 13 more
  agents can be promised in a deal; a system with only a space station
  counts as having no planets for objectives; threats leave a grudge; the
  two-step strategy cards (Trade, Construction, Thunder's Edge Warfare)
  say which step you are on; in the agenda phase a small "Waiting for
  you" tag in the top bar when the game waits for you to press A.

NEW IN 0.59.30 - the faction debug pass, part 4: twelve more factions, the
technologies and the action cards
  The Mentak Coalition, the Xxcha Kingdom, the Naaz-Rokha Alliance, the
  Titans of Ul, the Naalu Collective, the Clan of Saar, the Universities of
  Jol-Nar, the Last Bastion, the Council Keleres, the Deepwrought
  Scholarate, the Ral Nel Consortium and the Nekro Virus: every card
  checked against its wording, one at a time (the game's texts now follow
  the cards). Then the 24 shared technologies and unit upgrades, and the
  93 action cards of the base game and Prophecy of Kings. Games started
  before 0.59.30 keep the old rules, so their saves replay the same.
  The Mentak Coalition:
  - Ssruu can be used as Suffi An. Pillage also after commodities become
    trade goods (The Stillness of Stars, Crimson Legionnaire). The
    Cavalry can't use Sustain Damage where Sustain Damage is blocked.
  The Xxcha Kingdom:
  - Peace Accords not onto a planet with neutral units; Political Favor
    needs a token in your strategy pool; Ggrocuto Rinn removes the
    infantry. Xxekir Grom is purged last, and nobody else's abilities can
    be used while it resolves; the Omega version counts both values for
    votes too.
  The Naaz-Rokha Alliance:
  - Garv and Gunn at the end of any player's turn; Hesh and Prit purged
    last; Absolute Synergy doesn't use your action; the Z-Grav Eidolon
    has no Sustain Damage.
  The Titans of Ul:
  - Tellurian works for any player's units; Ul the Progenitor stays on
    Elysium (not purged). Planet cards show the traits a planet has right
    now. The bots wake their sleepers and keep PDS until Tungstantus.
  The Naalu Collective:
  - Foresight can't move into a nebula and takes ground forces along; the
    Matriarch's fighters can be committed alone. Thunder's Edge's own
    Z'eu and Iconoclast.
  The Clan of Saar:
  - Captain Mendosa for any player's activation; Gurno Aggero is purged
    last and destroys neutral units too; Rowl Sarrig places the new units
    dock by dock; a floating factory left blockaded (after a retreat,
    Foresight, a production or at the end of a turn) is destroyed;
    Deorbit Barrage has no 10-dice limit. Thunder's Edge coexistence is
    one choice per planet.
  The Universities of Jol-Nar:
  - Brilliant also below 4 resources (only when a command token was
    spent); Doctor Sucaban for any player's research; Research Agreement
    only for a technology the holder could own.
  The Last Bastion:
  - Phoenix Standard / Raise the Standard only for units that took part;
    Dame Briar for any player's units (a PDS too); Nip and Tuck unlocked
    by anyone's galvanized units.
  The Council Keleres:
  - Suffi An's extra action shows in the log; Xander is offered on any
    payment their commodities can go toward; the Omniopiares fee stacks.
  The Deepwrought Scholarate:
  - Carrina: a refused research is picked again, and she can keep a
    specialty planet ready; Research Team with neutral units; the ocean
    card limit at any time (exhausted cards go first); ocean cards vote and
    ready after the agenda phase; Aello for everyone who holds it; Share
    Knowledge gained; D.W.S. Luminous +1 through every system with your
    units. The bots build more mechs.
  The Ral Nel Consortium:
  - Survival Instinct and Watchful Ojz ships take their cargo along; Ojz
    retreats right when the retreat is announced; Alarum from the same
    system's other planets. The bots use Ojz.
  The Nekro Virus:
  - The Alastor: choose how many of your infantry and mechs fight, from
    the space area AND from the system's planets. Those on planets don't
    need capacity, fight on after your ships are gone, stay on their
    planet if you retreat, and can be picked like ships (Assault Cannon,
    Dimensional Splicer, Direct Hit on a Mordred that used Sustain
    Damage...).
  - Mordred's +2 in space combat too. Nekro Malleon: choose any player,
    who then decides. Technological Singularity and Antivirus from the
    very start of a combat (after an Assault Cannon kill). Reveal
    Prototype and the Book of Latvinia give the Nekro 3 command tokens
    instead of a technology. No Nekro Acidos card for a Valefar token.
  The technologies (everyone):
  - Dreadnought II can't be destroyed by Direct Hit; Predictive
    Intelligence's extra votes and exhaust show in the log; Integrated
    Economy in every phase. Every technology's text is the card's.
  The action cards (everyone):
  - Manipulate Investments: any split of the 5 trade goods over 3 or more
    cards; Scramble Frequency for anyone but the player who rolled; Decoy
    Operation from space areas and the system's other planets; Ghost
    Squad moves any number of ground forces to any of your planets in the
    system. Plagiarize and the Maw of Worlds count as gaining a
    technology, not researching it. Every card's text is the card's.
  Thunder's Edge:
  - The entropic scar can be paid with the Scepter of Emelpar, and the
    feed tells you when your ships are in a scar but your strategy pool is
    empty (the faction technology costs 1 strategy token).

NEW IN 0.59.15 - the faction debug pass, part 3: fourteen more factions
  The Embers of Muaat, the Arborec, the Yin Brotherhood, the Mahact
  Gene-Sorcerers, the Barony of Letnev, the Vuil'raith Cabal, the L1Z1X
  Mindnet, the Federation of Sol, the Emirates of Hacan, the Winnu, the
  Yssaril Tribes, the Empyrean, the Nomad and the Argent Flight: every card
  checked against its wording, one at a time (the game's texts now follow
  the cards). Games started before 0.59.15 keep the old rules, so their
  saves replay the same.
  The Embers of Muaat:
  - Umbat: the Muaat choose the player, and that player produces.
  - Ba'al also destroys neutral units, is never used in the Fracture, and
    the Muaat's own units there go back to their reinforcements; a
    frontier token stays.
  - Stellar Genesis also counts a war sun moving THROUGH Avernus's system.
  - Fires of the Gashlai / Advent of the War Sun give a faction with its
    own war sun upgrade that one.
  - Magmus Reactor: the original card when the Codex and Thunder's Edge
    are both off.
  The Arborec:
  - Letani Ospha works on any player's ship (that player picks the
    replacement). Smarter bot use of the hero.
  The Yin Brotherhood:
  - Devotion: the Yin choose the ship that takes the hit, after the
    Retreat step. Van Hauge also destroys neutral ships. Brother Milor's
    fighters are no longer wiped out with the rest; the original card
    works for any player's ships.
  - Dannel of the Tenth fights neutral ground forces, and can target your
    own planets and Mallice. Indoctrination can always take the mech.
  - The bots research Yin Spinner far more often.
  The Mahact Gene-Sorcerers:
  - Il Na Viroset: the token goes and the turn ends at once (nothing
    "after you activate"), for anyone who holds it. No Skilled Retreat
    while Airo Shir Aur forbids retreats. Scepter of Dominion reaches the
    nexus; Jae Mir Kan works with Construction.
  The Barony of Letnev:
  - War Funding (Omega): you reroll your own misses, then may reroll ALL
    of your opponent's dice - two separate choices.
  - Rear Admiral Farran (and the Sardakk's Valkyrie Exoskeleton) when
    every unit is destroyed at once. Smarter bots with Darktalon Treilla.
  The Vuil'raith Cabal:
  - The Crucible: +1 more move out of or through a gravity rift.
  - Devour only in the Vuil'raith's own combats. The bots seek gravity
    rifts with their commander.
  The L1Z1X Mindnet:
  - The Helmsman's dreadnoughts bring their fighters and ground forces.
    Harrow includes your mechs on the system's other planets. Cybernetic
    Enhancements: the original card without the Codex. I48S can be used
    for other players. The bots take the dreadnought upgrade first.
  The Federation of Sol:
  - Claire Gibson resolves after the attacker's start-of-combat abilities;
    the bots always use her.
  The Emirates of Hacan:
  - Gila the Silvertongue counts every trade good. The units on a traded
    Pride of Kenara planet go where the Hacan choose. Bots (everyone)
    offer X-1 trades only when they can pay; better hero timing.
  The Winnu:
  - Mathis Mathinus: you choose which players may use the secondary.
    Acquiescence: the original card without the Codex. Reclaimer also
    after Reclamation. Production discounts only on the PRODUCTION
    ability. Smarter bots with Mathis and Blood Ties.
  The Yssaril Tribes:
  - So Ata: you choose which of the three to look at.
  The Empyrean:
  - Acamar for any player's move; Dynamo repairs any player's unit; Dark
    Pact pays out with a Trade Agreement; Procyon purged last; space
    stations don't count as planets.
  - Void Tether as the card says: when you activate; choose which token
    moves; a tethered border blocks movement, retreats, space cannon and
    neighbours. The bots sell Blood Pact and tether near home.
  The Nomad:
  - Field Marshal Mercer at the end of any player's turn, with units from
    anywhere; The Thundarian in other players' combats; Quantum
    Manipulators after the anti-fighter barrage; Future Sight only in the
    agenda phase; Ssruu as Artuno; Ahk-Syl Siven without the flagship;
    Memoria may retreat into a system with your mechs.
  - The Cavalry: the ship really uses Sustain Damage.
  The Argent Flight:
  - Zeal: first to vote only in the agenda phase (not on Executive Order's
    agenda); the extra votes always.
  - Trilossa Aun Mirik for any player's production.
  - Mirik Aun Sissiri: ships take what they carry along; purged at the end.
  - Wing Transfer: right when you activate; another player's planet with
    nothing on it doesn't stop it.

NEW IN 0.59.05 - the faction debug pass, part 2: the Firmament / the Obsidian and the Sardakk N'orr
  Every card of these factions checked against its wording, one at a time
  (the game's texts now follow the cards). Games started before 0.59.05
  keep the old rules, so their saves replay the same.
  The Firmament / the Obsidian:
  - Plots Within Plots also works for the agenda-phase secrets (Drive the
    Debate, Dictate Policy), and never for an eliminated player's secret.
  - Puppets of the Blade: the Obsidian take control of Cronos Hollow and
    Tallin Hollow; anyone else's units there coexist.
  - Heaven's Eye is repaired after ground combat rounds too.
  - Viper EX-23 (and the Deepwrought's Research Team): "coexist?" is asked
    right after you commit ground forces, before space cannon defense;
    the Viper may coexist with neutral units.
  - Neural Parasite (Obsidian side) can destroy neutral infantry;
    Planesplitter (Obsidian side) keeps the ingress token on the board.
  - Myru Vos is offered only when it matters (a space cannon could fire,
    or it opens the way through); Solar Flare also stops Experimental
    Battlestation.
  - Captain Aroz counts for Occupy the Seat of the Empire and Drive the
    Debate. Space stations no longer count as planets for Establish
    Hegemony, Hoard Raw Materials and Stake Your Claim (for everyone).
  - Nocturne: the Firmament and the Obsidian are one faction for Yin
    Ascendant and the Mercenaries for Hire deck.
  - Sharsiss: offered only with a free plot, purged at the end; secrets
    scored through Plots Within Plots count for hero unlocks. Sharsiss
    Hollow readies space stations too.
  - Viper Hollow keeps the old owner's structures (coexisting); coexisting
    structures are always blockaded. A PDS or space dock left on a planet
    with none of its owner's ground forces, and another player's units
    there, is destroyed (LRR 63.4 / 79.4).
  - The Reaping only on a real combat win (not a Skilled Retreat draw).
    Vos Hollow is also offered after start-of-combat losses and the
    barrage. Malevolency is also asked when a tactical action ends early.
  - Enervate's free secondary only for the puppet's own strategy cards;
    Siphon counts every commodity gain; Seethe doesn't offer space
    stations; Assail also applies to Experimental Battlestation.
  - Smarter bots: Captain Aroz in their secret planning, Sharsiss Hollow
    only with a tactic token left, the coup timed so the readied Hollows
    get used; Puppet Master courts its neighbours early; Coup Clock now
    flips at 2 plots or round 3 at the latest.
  The Sardakk N'orr:
  - Exotrireme II: each one can be sacrificed after the same round, now
    after the Retreat step; you choose damaged or undamaged targets.
  - Valkyrie Particle Weave: a Nekro's copy and the Sardakk's no longer
    trigger each other.
  - T'ro is also offered when a tactical action ends early.
  - G'hom Sek'kus: a damaged mech stays damaged, and units it brought that
    you didn't land go back to their planet.
  - Sh'val is offered only after ships moved in, and with G'hom Sek'kus
    able to bring the ground forces.
  - Smarter bots: they count Unrelenting and C'morran N'orr in their fight
    odds, play Tekklar Legion in close invasions (the Sardakk sell it to
    friends), and choose Exotrireme, T'ro, G'hom and Sh'val better.
  Also:
  - Picking up ground forces from the active system's planets works (it
    was always refused).
  - The Creuss bots build a forward dock, stop parking in their empty
    Gate, and value influence and Mecatol Rex more.

NEW IN 0.59.0 - the faction debug pass, part 1: Crimson Rebellion and Ghosts of Creuss
  Every card of both factions checked against its wording, one at a time
  (the game's texts now follow the cards). Games started before 0.59.0
  keep the old rules, so their saves replay the same.
  Crimson Rebellion:
  - Sundered destroys other players' units however they reach your home
    (moved or placed). 7 breach tokens; an inactive one moves at the limit.
  - The Revenant: in the Commit Ground Forces step (after bombardment),
    onto your own planets too; it goes back to reinforcements if it
    doesn't land. Subatomic Splicer: you choose how many fighters.
  - Ahk Ravin: you may decline, fighters go too, cargo is carried along
    (not out of a system with your command token - the game warns you).
    Ahk Siever only after combats between players. Homesick Phantom:
    All / Some / None.
  - Sever: on any system with your units; every link through its
    wormholes is cut, board links (hyperlanes) stay.
  - Ships lost to a gravity rift are removed, not destroyed (everyone):
    nothing that answers to a destroyed unit fires.
  - The Crimson bots expand into their slice and build a forward dock.
  Ghosts of Creuss:
  - Quantum Entanglement makes you neighbours through it and can't be
    stopped (Sever, Nexus Sovereignty).
  - Hil Colish may move first: ships that can only reach the active
    system through its delta wormhole come along.
  - Icarus Drive: after ANY activation, any of your mechs on the board can
    be removed to bring a Creuss token to the MECH's system ("don't ask
    again this round" is offered).
  - Wormhole Generator (original card, no Codex / Thunder's Edge): a
    token must be placed or moved each status phase.
  - Dimensional Splicer can hit units fighting as ships (The Alastor,
    Z-Grav Eidolon); bots pick the better order with Assault Cannon.
  - Emissary Taivra: epsilon wormholes count; usable on other players'
    activations; its adjacency counts for everyone (retreats, PDS II,
    neighbours).
  - Sai Seravus: choose how many fighters; the unlock counts Mallice
    under Nexus Sovereignty. Riftwalker Meian can't swap the Fracture.
  - Particle Synthesis counts each wormhole. Smarter bots for Creuss Iff,
    Icarus Drive, Taivra and the hero; the Wormhole Weavers trait now
    strikes through wormholes and opens doors behind enemy lines.

NEW IN 0.58.51 - the fleet pool, as the rules say
  - Moving more ships into a system than your fleet pool allows is
    still allowed, but you now choose and remove the extra ships right
    after the move - before any combat there (LRR 37.3). (Games started
    in 0.58.5 keep that version's timing.)

NEW IN 0.58.5 - your tester's two bugs
  - You can move more ships into a system than your fleet pool allows.
    (0.58.51: the extra ships are removed right after the move.)
  - Faunus (Maxis Central Control) can no longer take a planet that has
    neutral units on it (the Fracture, minor factions).

NEW IN 0.58.4 - your 0.58.3 feedback
  - Production is a wheel: every unit you can build has its slice with
    its picture in your colour, the number and up / down arrows beside
    it; Confirm in the middle. Left / right turn the wheel, up / down
    (or the arrows, or the mouse wheel) change the number.
  - Choosing a strategy card is a wheel too: point at a card, A (or a
    click) chooses it and Confirm in the middle lights up; A again or
    Confirm takes it.
  - Zoomed out, the planets you hold show your control token; zoomed in,
    your flag.
  - A promise broken between two computer players opens the betrayal
    codec too.
  - When a bot talks on a deal card, the game waits until you can read
    it (hold A to hurry as before).
  - New lines for rivals, allies and old grudges between factions.
  - A click on the map no longer answers the production window or a
    list by accident (only the window's own buttons and rows do).
  - The title screen's stars fill the whole width of a widescreen.
  - The start flood's Lazaxian letters come in blue or red, at random.
  - Fixed: the Screens buttons stayed over the codecs and the Mecatol
    Rex custodians scene.

NEW IN 0.58.3 - two looks you asked for
  - Planet values on the map: at the closest zoom, each planet shows its
    resources (yellow) and influence (blue) beside it, like the printed
    tiles - in all three tilesets, including attachments that changed
    them. (In a three-planet system the right-hand planet has them on
    its right.)
  - The game-start flood now mixes Lazaxian letters in with the 0s and
    1s.

NEW IN 0.58.2 - your tester's reports (Windows, Steam Deck and Miyoo)
  - Sarween Tools with Sling Relay or an exploration card (Freelancers):
    checked, not a bug - both already pay the full price (Sarween Tools
    only lowers what you pay through the PRODUCTION ability, since
    0.44.5). Checked again on the production screen: with Sarween Tools,
    one dreadnought through Sling Relay costs 4. The same slip was found
    in three Discordant Stars abilities that "produce" units: Maximus
    (Dih-Mohn flagship), Rally to the Cause (Free Systems) and Broadcast
    Teams (their note) - fixed, no Sarween Tools discount there now.
  - Fixed: the Crimson Rebellion's commander, Ahk Siever, only worked for
    the Crimson themselves. Anyone who can use it - through the Crimson's
    Alliance or the Yin breakthrough - now gets it, and after every combat
    chooses: gain 1 commodity, turn 1 commodity into a trade good, or
    neither.
  - Fixed: Brother Milor (the Yin agent). In your own combat you were
    also asked about your opponent's losses, and that question came
    first - saying yes gave the units to your opponent. Now you are only
    asked about your own losses in your combats (other players' combats
    still ask, for deals), and the question says plainly who gets them.
  - Indoctrination (Yin): checked, it works - in test games it was used
    30 times in 6 games, also with the Yin played by a person, and with
    every expansion on. It comes up at the start of a ground combat when
    your opponent has infantry on that planet, you can spend 2 influence
    (3 for a mech with Moyin's Ashes) and you have an infantry left in
    your reinforcements. If it doesn't come up when all three are true,
    please send a bug report from that game (Options > Make a bug
    report).
  - Computer players: in the first two rounds a carrier one infantry
    short of taking every free planet of a system now takes the infantry
    guarding home along (home is safe that early). 40 test games, before
    -> after: round-1 expansions into two-planet systems that left one
    planet free 26 of 224 -> 1 of 242; planets next to home still free
    after round 1 38% -> 33%, after round 2 17% -> 14%. In head-to-head
    games the bots that do this won 69 games to 51.
  - Fixed: a crash in the computer players' Field Marshal Mercer (Nomad
    agent) choice when only one ground force could move.
  - The Ahk Siever choice, the Brother Milor question and the three
    Discordant Stars fixes apply to games started with 0.58.2; older
    saves play on exactly as before.

NEW IN 0.58.1 - the Miyoo Mini Plus version is back
  - The Miyoo build catches up with the PC edition: everything from
    0.46.0 to 0.58.0 below is in it, except the parts made for a PC
    screen and mouse (widescreen, the mouse's SCREENS panel and pop-up
    windows, the Galactic Events button, the twice-as-fine Retrowave
    art). That means all the bug fixes and rule fixes since 0.45.0, the
    stronger computer players (planning ahead, Mecatol Rex as king of the
    hill, learning your habits, the final bot pass), the comms codec with
    every faction's portrait and voice, Waypoint Mode (press X when
    moving ships), the Ghemina Lady and Lord as separate units, ships
    drawn on the map, pixel-art battles and faction troops, painted
    Voidfall troops, Mecatol Rex Contested / Calm, Hyperlanes On / Off,
    and Retrowave as the starting tileset.
  - Your 0.45.0 saves carry on: every save we have plays back exactly
    as before.
  - Measured on the PC at the Miyoo's 640x480: battles draw a little
    faster than in 0.45.0, the map a little slower (it now draws flags
    and mechs on the planets), the computer players think about as long;
    the game needs ~6 MB more memory (the codec
    portraits are read one faction at a time). Not yet tried on a real
    Miyoo - please tell me how it runs.
  - PC: nothing changes from 0.58.0.

NEW IN 0.58.0 - Hyperlanes: On / Off
  - New Game has a new row, "Hyperlanes". On (as before): the usual maps,
    with hyperlanes at 3, 4, 5, 7 and 8 players. Off: the board the
    rulebook prints for that many players, with no hyperlanes at all:
      3 players - the 28-system board (8 tiles each: 6 blue, 2 red);
      4 players - the full 37-system board (8 tiles each: 5 blue, 3 red);
      5 players - the full 37-system board (6 tiles each, plus a red tile
                  next to Mecatol Rex); the three seats whose homes sit
                  worse start with 2, 4 and 2 trade goods, as printed;
      7 players - the 61-system board with its hyperlane gap filled with
                  ordinary systems (the rulebook has no 7-player board
                  without hyperlanes; 7 tiles each, plus 4 next to
                  Mecatol Rex);
      8 players - the full 61-system board (6 tiles each, plus 4 next to
                  Mecatol Rex).
    Six players never use hyperlanes, so the row changes nothing there.
  - Works with every Galaxy choice: Draft (everyone places the tiles in
    turn, ring by ring), Random and Seeded (the slices window shows each
    seat's share). Your seat stays the one at the bottom of the map.
  - The choice is remembered for your next game and saved with each game;
    older saves play on exactly as before.

NEW IN 0.57.2
  - Retrowave (the animated pixel art) is now the tileset a new install
    starts in. Tilesets on the title screen goes round in the order
    Retrowave, Voidfall, Simplistic. (A tileset you chose before is kept.)
  - With Cards set to timed, the betrayal codec stays up until both
    lines have typed out.

NEW IN 0.57.1 - your tester's reports
  - Fixed: the Xxcha's Peace Accords offered Thunder's Edge space stations
    as if they were empty planets (checked over 40 games: 15 of 31 Peace
    Accords choices included a station; now none). A station is only
    taken by being the one player with ships in its system. The Ghemina
    Lord's hero (Kantrus) had the same slip and is fixed too.
  - Fixed: with Thunder's Edge on, the Xxcha hero was still the Codex
    version (every planet the Xxcha spend paying its resources AND its
    influence - what your tester saw; it wasn't the breakthrough).
    Thunder's Edge gives the Xxcha a new hero: Xxekir Grom, ACTION: place
    up to 4 PDS or mechs, in any mix, on planets you control, ready each
    planet you put one on, then purge him. That is the hero now in
    Thunder's Edge games (the Codex one stays for games without it). The
    breakthrough, Archon's Gift, is unchanged: each planet you spend counts
    its resources or its influence, whichever you need.
  - The map: a flag in its holder's colour stands on every controlled
    planet (from the second zoom level), and mechs are drawn standing on
    their planets (from the third zoom level; the number badge then counts
    the infantry and structures).
  - Both fixes apply to games started with 0.57.1; older saves play on
    exactly as before.

NEW IN 0.57.0 - the comms codec: every faction talks
  - When a computer player offers you a deal, the offer arrives over a
    Metal Gear-style comms codec in front of a space backdrop: their
    animated portrait on the left (breathing, swaying, glowing - the 65
    pictures you approved), yours on the right, the subspace signal
    jumping while they talk, and their words typing out in their own
    voice. The deal itself (what each side gives, the promises, a
    threat) sits underneath with Accept / Counter / Decline as before.
  - Every faction has its own voice, from your gist notes: offers, an
    offer to a friend, threats, vote deals, accepting, refusing,
    counter-offers, and the betrayal exchange (the betrayer's words, then
    the victim's answer, naming each other). About 900 lines, plus lines
    one faction says only to another (Sol and the Barony, the Hacan and
    the Mentak, the Ral Nel and the Hacan, the Jol-Nar and their
    Deepwrought cousins, the Creuss and the Crimson, the Keleres and the
    pirates and the Syndicate, the Mahact and the heirs of the Lazax...),
    used first, with the faction's usual lines as the second choice.
  - Ways of speaking: the L1Z1X's words come wrapped in machine junk
    with Lazaxian glyphs at both ends; the Nekro say only two readable
    words buried in junk; the Obsidian speak entirely in the Lazaxian
    alphabet (your font); the Glimmer of Mortheus fades in and out; the
    Ghemina's Lord starts a sentence and the Lady finishes it; the
    Arborec's words sway like leaves; the Creuss and the Crimson whisper;
    the Zelian's growl grinds before the [translation].
  - Deal banners (right of the map) became a comms strip: the speaking
    faction's portrait and line - an offer, accepting, refusing, a
    counter-offer - over the deal's summary.
  - Betrayals: when a computer player turns on someone, the red betrayal
    codec opens - "BETRAYAL!", the channel lost, both portraits, the
    betrayer's words and then the victim's answer. A promise broken to
    you (or by you) now opens it too, and waits for A like a betrayal
    (at Instant speed you get the short banner as before).
  - Display only: the lines are chosen from the game's seed, never from
    the dice, so games and older saves play on exactly as before.

NEW IN 0.56.0 - Waypoint Mode: choose your ships' route
  - When you move ships, a crosshair button sits at the bottom right of
    the map, just above the game log (pointing at it says "Waypoint
    Mode"). Click it, or press X, to plot the route on the map yourself
    instead of letting the game choose it:
      1. If ships move from more than one system, first pick the system
         whose ships you are routing (highlighted).
      2. The systems the ships can step into next are highlighted: click
         them (or move the cursor and press A) one by one. A numbered line
         shows the route; a dashed red ring marks a gravity rift.
      3. Click the system you are moving into to finish (or press
         START). B takes the last stop back; X goes back to the automatic
         route.
    The move list comes back with the route listed under it. Ground
    forces and fighters waiting at a stop can now be picked up there -
    including inside a gravity rift (your RULES-CHECK M2 question).
  - A route can go through a gravity rift on purpose: each rift gives
    +1 move, and each ship rolls a die for every rift it leaves (1-3 and
    it is lost, with what it carries). The game shows how many rolls the
    route needs before you confirm.
  - Without Waypoint Mode nothing changes: the game picks the route as
    before (rift-free whenever it can). The computer players keep using
    the automatic routes. Older saves play on exactly as before.
  - Tested: thousands of computer moves given explicit routes (through
    rifts too), each checked, played and replayed from the save.

NEW IN 0.55.0 - the final bot pass
  - Stop the winner: every bot works out, from what anyone at the table
    can see (points, the public objectives each player meets right now,
    Imperial in hand with Mecatol Rex, unscored secrets), who could reach
    the winning score at the coming status phase. It then tries taking
    each of that player's planets and fleets away and sees which ones
    would break the win - those become worth a great deal to attack, and
    Imperial is taken just to keep it from them.
  - The last round: when someone will very likely win at this round's
    scoring, nothing is kept for later - the bots fight at shorter odds,
    play the cards they were saving, use every tactical action and stop
    gathering for next round.
  - Cards and abilities the bots never used (found by a report over 140
    games with everything on): the Dominus Orb is now used when it opens
    a real move, the Crimson Rebellion's hero (Homesick Phantom) stores
    new ships, the Mahact breakthrough is played more readily, and The
    Silver Flame is gambled on when a bot can't otherwise win. Many other
    "never" answers are deliberate (bad trades) and stay.
  - Fixed: the Nomad's agent Field Marshal Mercer was never used by the
    bots (they looked for the system after the tactical action had
    ended). Now they use him to defend a planet or to bring spare troops
    to the front for free.
  - Fixed: in rare votes with no "abstain" choice (Special Session and
    similar) a bot gave an answer the game refused; it now always picks
    one of the outcomes on offer.
  - The Creuss and the Crimson Rebellion (homes beside the board): the
    bots now treat the systems round their gate / the Sorrow as their
    home slice, as players do (before, they saw those planets as far
    away and valued them at a quarter).
  - Rules fixes found by the big test run (only in new games): a ship the
    Vuil'raith capture can no longer also be rebuilt at home by the
    Crimson's Subatomic Splicer (the same carrier ended up in two
    places), and ships waiting on the Homesick Phantom card count toward
    the Crimson's unit limits. See RULES-CHECK N1-N2.
  - Tested: over two thousand computer games over every player count, module
    mix, difficulty and galactic event; scripted "human habit" players
    (a promise breaker, a Mecatol camper, a deal spammer, a turtle, an
    all-out attacker) - none of them could farm the bots: the breaker's
    promises are discounted once it is known for breaking them and it won
    no more than anyone else, the turtle lost ground. Older saves play
    on exactly as before.

NEW IN 0.54.0 - Mecatol Rex as king of the hill, bots that learn your habits
  - New Game has a "Mecatol Rex" row: Contested (the default) or Calm.
    Contested: the computer players fight over Mecatol Rex once the
    custodians are gone. They value it by Imperial's points - this
    round's point if its holder has Imperial and hasn't played it yet,
    the leader on it, their own Imperial in hand - not for the planet
    itself. They only attack with a clear win in sight (warlike
    personalities go in sooner, cautious ones later), first check
    whether a third player could take it from their battered fleet,
    and send only spare ships (home guards and the guards of Styx and
    floating factories stay). In the test games Mecatol Rex changed
    hands more often and the fights there went up by about half,
    without the bots getting weaker. Calm: they only take it when its
    holder leaves it open (as in 0.53.0).
  - Planning ahead, continued: bots gather before fighting a big fleet
    (4 or more ships) next to their home, and build what their goal
    still lacks at docks near it (warships for the fight, infantry and a
    carrier for Styx's landing) - after the ships and troops their
    expansion needs.
  - Bots learn your habits: from your earlier games they remember how
    often you attack, raid home systems, sit on Mecatol Rex and break or
    keep promises. A known promise breaker gets fewer deals, a raider's
    neighbours keep a ship more at home, someone who sits on Mecatol Rex
    is contested harder. The profile is fixed when a game starts (saved
    with it). Options > "Bots learn your habits" switches it on or off
    and shows how many games they remember.
  - Fixed (tester): retreating ships may now take ground forces from
    your planets in the system along (the rules' FAQ), as many as they
    have room for - you choose how many.
  - Fixed (tester): a Vuil'raith carrier passing through its own home
    (a Dimensional Tear - a gravity rift they don't roll for) can now pick
    up units there on the way.
  - Checked (tester): the Dimensional Tears' production is fixed - 5,
    and 7 with Dimensional Tear II - whatever planet they are on; the
    game already works that way (at the Vuil'raith home it is 5, not
    5 + Acheron's resources).

NEW IN 0.53.0 - bots that plan ahead (first step)
  - The computer players can now work toward a goal over several turns
    and rounds instead of looking at one turn only: they pick a target out
    of this turn's reach, gather their fleet (and carriers with ground
    forces) closer to it turn by turn, and strike when the gathered fleet
    is strong enough. Ships already gathered make the bot stick to the
    same goal, and moving them away for something else has to be worth it.
  - Targets: Styx (Thunder's Edge) - before this no bot ever attacked its
    neutral dreadnoughts; in 40 test games it was attacked 5 times and
    taken and held in about 1 of 9 games where it was on the board - and
    another player's home system when a bot has a reason (Kingslay, a
    secret objective won there, an objective that wants a planet there).
  - Retaking Mecatol Rex from a player's fleet was tried as well and made
    the bots weaker in the test games (both fleets wear down and a third
    player takes the prize), so that one stays off; bots still take Mecatol
    Rex when its holder leaves it open, as before.
  - Easy bots don't do this; Normal ones less than Hard and Competitive.

NEW IN 0.52.2
  - Campaigns: Trade Wars has a new picture (a ground war seen from the mouth
    of a cave).

NEW IN 0.52.1 - the Celagrom
  - The Celdauri's second flagship from their Trade Protectorate
    breakthrough, the Celagrom, is its own unit now with its own card:
    cost 5, move 1, capacity 2, combat 5, Bombardment 5, Sustain Damage.
    At the start of a space combat it may produce 1 hit on one of the
    opponent's ships (you pick the type); it rolls 1 more die while the
    Supremacy is on the board. It was a copy of the Supremacy before. If
    it is destroyed it can be built again. Games saved before 0.52.1 keep
    the old way.

NEW IN 0.52.0 - the Lady and the Lord, ships on the map
  - The Ghemina Raiders' two flagships are two separate units now: The Lord
    (capacity 7; explorers in its system gain an infantry) and The Lady
    (capacity 3, Bombardment 5 x4; a trade good when someone else's
    structure in her system is destroyed). You build, move and lose each
    one by name - no more "which flagship moved / was built / was
    destroyed?" questions. Both count as flagships for everything that
    looks for one (objectives, secrets, the heroes, Rapid Mobilization).
    Games saved before 0.52.0 keep playing the old way.
  - Fixed: the Ghemina heroes Korela and Kantrus were offered even when
    there was no planet they could act on (picking one then did nothing).
  - Ships are drawn on the map tiles from the second zoom level: a small
    picture of each ship along the bottom of its tile (biggest first),
    fighters as one with their count, "+N" for ground forces carried and
    for ships that don't fit. The farthest zoom keeps the numbers.

NEW IN 0.51.1 - painted Voidfall troops, bigger armies
  - Voidfall ground combat: every unit on the ground is painted the way the
    Voidfall tiles are lit - a warm light from the upper left, the lower
    right in violet shadow, a thin edge of violet light along the outline
    (the void glowing behind them) and soft violet shadows under their feet.
    The default soldier has a glossy shaded helmet, a glowing visor (a small
    helmet light from behind), a glowing power cell on his rifle and a soft
    flash when he fires; the default mech gets a glowing visor and chest
    core. Every faction's own troops, mechs, PDS, space docks, fighters and
    the fallen get the same light. Team colours are a little brighter.
  - Voidfall only: each infantry is 10 soldiers instead of 6, and they are
    spread over their side of the battlefield instead of standing in knots.
    (Mortheus stays one nebula per infantry.)
  - Simplistic and Retrowave battles are unchanged.

NEW IN 0.50.0 - pixel-art faction troops
  - In Retrowave ground combat every faction's own troops are proper pixel
    art now: the Arborec plants and their tree mech, the Sardakk bugs and
    beetle, the Florzen jellyfish, the Ghoti fish, the Vuil'raith horrors,
    the Nekro drones, Mortheus nebulae, Zelian rocks, Cheiran crabs, Khrask
    golems, Titans and Roh'Dhna robots and the rest - crisp outlines,
    posterised colours, see-through glows and shadows, animated in eight
    frames a second (stride, wings, tentacles, pulsing lights), and their
    fallen too. Creuss / Mahact seams and the Vuil'raith growths on the
    mechs, and the Naalu crystal fighters, are on the same pixel grid.

NEW IN 0.49.0 - full-detail Retrowave battles
  - Every ship in a Retrowave battle is real pixel art, made from the unit
    designs: a crisp outline, the hull shaded in six tones of the player's
    colour, a stripe of the full colour along its spine, lit windows that
    blink and engine flames that flicker.
  - Damage you can see: a hit a ship can take makes its shield flare and
    leaves a burning breach; explosions boil out as fireballs that break up
    into smoke, sparks fly, big ships go with a shock ring, and a war sun's
    end is a blinding flash that hollows out into a ring.
  - Ground combat: mechs, PDS and space docks are pixel art too, with the
    same explosions, sparks and smoke. The expanded tile shows the same
    pixel-art ships.
  - Simplistic and Voidfall battles are unchanged.

NEW IN 0.48.0 - sharper Retrowave
  - On the PC and the Steam Deck every Retrowave tile, planet, wormhole and
    token is drawn on a pixel grid twice as fine: the same designs and
    colours, still pixel art, but planets, rocks, wormholes and their
    letters are much more defined (Mecatol Rex shows its ruined avenues,
    stars come in two sizes). Options > Picture > Original 640x480 keeps
    the old art.
  - The expanded tile, its ships and the battles use the finer pixels too
    (the full-detail pixel-art battles are the next build).
  - The map's tiles take turns animating, so the closest zoom no longer
    hitches every tenth of a second.

NEW IN 0.47.0 - the SCREENS panel on the map
  - Once you use the mouse, a small SCREENS panel sits on the map with
    buttons for Objectives, Laws, Your cards, Faction sheet, Units,
    Technology, Planets, Players and the Game log. Each one opens that
    screen as a window over the map, so the galaxy stays in view.
  - Drag the panel by its top strip; "-" folds it to a small tab and "+"
    opens it again (it starts folded on a 4:3 picture). Where it sits and
    whether it is folded is remembered.
  - Drag a window by its title strip. Close it with its x, its button
    again, B / Esc or a right click; another button swaps the screen in
    it. Beside the window the wheel still zooms the map and a right-button
    drag moves it; the keys go to the window.
  - With a controller only nothing changes: MENU has the same screens.

NEW IN 0.46.2
  - Galactic Events button on the top bar (when events are in play): click
    it for the list, point at an event to read what it does.
  - Retrowave New Game screen: more rifts, and far off on the right a war
    sun firing missiles at a Vuil'raith void dragon that rises from below
    and sinks back.
  - The 1s-and-0s game start covers the whole widescreen.
  - Simplistic draws its own Fracture and Thunder's Edge tiles again (the
    painted skies stay in Voidfall and Retrowave).

NEW IN 0.46.1
  - The fleet pool and ship capacity are checked at all times: whenever a
    system holds more ships than your fleet pool allows, or more fighters /
    ground forces than your ships can carry, you choose what to remove -
    whatever caused it (the Roh'Dhna turning a space dock into a war sun,
    a hero or agent placing ships, a fleet token lost, a space dock
    destroyed by a card...). Not while ships are moving, during an
    invasion's landing or in a space combat (checked when those end).
  - Industrious (Roh'Dhna) warns when the fleet pool is already full.
  - An extra action (Fleet Logistics, Thunder's Edge, Master Plan, Minister
    of War) can be used to Pass - shown apart from End turn.
  - Proxima Targeting VI says its dice are the technology's own (no X-89
    doubling, no Plasma Scoring die).

NEW IN 0.46.0 - widescreen (Windows / Steam Deck; the Miyoo stays at 0.45.0)
  - On a PC or the Steam Deck the picture takes the screen's shape (16:9 or
    16:10): the galaxy map gets the extra room and the side panel sits at
    the right edge. Menus and other screens not widened yet stay centred,
    their backgrounds carried out to the edges.
  - Options > Picture: Sharp widescreen, Sharp 4:3 or Original 640x480.

NEW IN 0.45.0 - the last Miyoo Mini build (for now), with your 0.44.9 bug
list. From here on the work continues on the Windows / Steam Deck edition;
the Miyoo version is kept as it is, to be revisited later as its own project.
Rule fixes apply to games started in 0.45.0.
  Fixed:
  - Completing the expedition no longer gives a relic: the relic icons are the
    Fracture's planets, not the Thunder's Edge planet.
  - Capacity follows the Living Rules (16.3): during a combat, fighters and
    ground forces don't count against capacity - Brother Milor's fighters
    fight on and any excess goes at the end of the combat; outside a combat,
    fighters a move or Avernus (with its space dock) leaves without capacity
    are removed at once, for every player.
  - You may produce ships beyond your fleet pool (LRR 37.3): you then choose
    which ships go - e.g. build a dreadnought and scrap a destroyer. The
    production screen says so. (The computer players keep within it.)
  - X-1 trades and the Trade card refill to each player's real commodity
    value (space stations, relics and abilities included), not the printed
    one.
  - Awaken (Titans) only wakes the sleeper tokens that were in the system
    when it was activated - not one placed a moment later by a Scanlink
    exploration.
  - The side panel now lists neutral units (the Fracture's guards) on
    planets and in space.
  - Retrowave: the Thunder's Edge planet has its own look - the grey storm
    giant of the expedition side, with lighter clouds, two storm eyes and
    flickering lightning - so you can spot it on the map.
  Checked, not bugs:
  - The decks (relics, action cards, agendas, objectives, exploration) are
    shuffled with a new random seed every game. Across about 200 test games the
    first relic gained was spread over all of them (The Crown of Emphidia and
    the Dominus Orb about as often as any other).
  - The Fracture: a ship can go in at one ingress system, through an egress,
    and out to another ingress system - 2 moves - unless ships in the egress
    system block it.

NEW IN 0.44.9 - your rules-check answers (the W, P, G, C, B and R lists).
They apply to games started in 0.44.9; older saves keep playing as before.
RULES-CHECK.txt says what was done with each answer and asks 8 new
questions (Q1-Q8).
  Combat: Assault Cannon counts the Nekro's Alastor infantry and Naaz-Rokha
  Z-Grav mechs (Living Rules FAQ); each player resolves their start-of-combat
  effects in turn, the active player first (a Creuss picks the order of
  Dimensional Splicer and Assault Cannon); you choose the planet for the
  extra bombardment die and the unit Duranium Armor repairs; Proxima
  Targeting VI is stopped by Planetary Shield and Conventions of War; a
  space combat nobody can win (Duranium Armor + Non-Euclidean Shielding)
  ends with the attacker retreating or destroyed.
  Movement: boosts stack on one ship (Gravity Drive + Ionian Fuel Refinery +
  Lightning Drives = +2 or more); a pick-up detour that needs the +1 uses a
  boost. Without the Codex / Thunder's Edge, Wormhole Generator is the
  original card (start of the status phase); Creuss tokens may go into an
  inactive Wormhole Nexus and come back when it opens.
  Technologies: Radical Advancement may swap faction technologies (itself
  too); Parallel Production may use the producing system; Contractual
  Obligations on yourself, with a notice when someone else picks you;
  Hegemonic Trade Policy says what it does to the dock; Transit Diodes moves
  Hel-Titans; Inheritance Systems is offered for every research (and with
  Reveal Prototype); Recursive Worm can pick a player whose reinforcements
  are empty; AI Development Algorithm before a one-shot waiver.
  Breakthroughs: infantry "into coexistence" on an empty enemy planet take
  it; Eye of the Curator fighters take half a capacity slot; Bannerhalls
  vote; the Titans may ask another player for a sleeper on their planet
  (Slumberstate Computing - from the action menu); the Yssaril may let
  others use Scheming (Deepgloom Executable); Omni-Forgeworlds are space
  stations; a Nekro with Valefar Assimilator Z gets Hil Colish, The Terror
  Between, The Inferno, the Artemiris and Dynamo.

NEW IN 0.44.8 - warfare (red) technology checked - the last colour. All 25
red technologies - the 6 generic ones with the Codex Magen Defense Grid, the
base game's / Prophecy of Kings' faction ones, the 2 Thunder's Edge ones and
the 11 Discordant Stars ones - were compared with their cards and with how
each faction (and a Nekro copy) uses them, then tested in games where every
faction owns its red technologies. Rule fixes apply to games started in
0.44.8.
  Your report: Avernus (Muaat breakthrough planet) - The Nucleus is the
  planet's ability, so whoever controls Avernus can now use it (with a war
  sun of theirs on the board); before, only the Muaat with their breakthrough
  could. And Ember Colossus now answers to it: every Muaat mech on a planet
  in or next to that system places its infantry.
  Rules fixed:
  - Plasma Scoring (and Trrakan Aun Zulok, Starfall Array, Strike Wing
    Ambuscade) adds its extra die once per bombardment, not once per planet
    bombarded; Experimental Battlestation, Coil Overcharge, SEIDR Project and
    Wrath Machina now get it too.
  - Self-Assembly Routines: no trade good for mechs that are only removed,
    no mech after an ability's own production or on a Demilitarized Zone.
  - Magen Defense Grid (Codex): structures in space (Saar floating
    factories) get their infantry too, Cheiran Byssus mechs count, the free
    hit can hit any unit that fights there, and the infantry arrive before
    Minister of Peace can end the turn. The original card can't be used
    with only disabled PDS (Disable).
  - Duranium Armor repairs the most valuable damaged unit and says so.
  - Proxima Targeting VI (Last Bastion): galvanized units now also cancel
    hits from the card's own backlash roll, an opponent's Proxima and
    Dhor's Hammer.
  - Vortex can't be spent on a player who blockades your dock (the capture
    always failed). A Nekro may give captured units back in a deal.
  - Magmus Reactor: ships move into a supernova, not through it (only the
    Muaat pass through); Skilled Retreat and Domna can now use a supernova
    you may enter.
  - Sanctification Field now also silences a Nekro's copied technology.
  - Dimensional Splicer needs Creuss ships still in the combat; Nanomachines
    can't put a PDS on a Demilitarized Zone; the Li-Zho flagship can't be
    taken by Assault Cannon (another ship goes).
  - Discordant Stars: ATS Armaments (Lanefir) rerolls in ground combat too;
    Scavenger Exos (Vaylerian) has its own once-per-action; Orbital Defense
    Grid (Mirveda) shields before units are removed and stops Harrow;
    Brood Pod (Cheiran) can pick Byssus mechs; Deliverance Engine (Kortali)
    lets the Kortali choose the ship; SEIDR Project (Veldyr) doesn't work
    in an entropic scar or under the Quietus; Fractal Plating (Mortheus)
    only puts ground forces / fighters where there is room for them;
    Emergency Mobilization (Celdauri) wording.
  Bots use them better: Assault Cannon - bots no longer throw away their
  first ship in the list (usually a carrier with its cargo): they lose the
  cheapest (carriers 38% of the losses before, 24% now); Vortex captures
  ships rather than worthless infantry tokens; bots plan for the Codex Magen
  Defense Grid's extra infantry when they invade; Proxima Targeting VI,
  Supercharge (now also against neutral fleets, not against 1 infantry),
  Dimensional Splicer (no longer aims at ships that just sustain the hit),
  Nanomachines (the PDS where it shields or fires, not always at home), the
  Self-Assembly mech and AI Development Algorithm are used with more sense;
  Magmus Reactor is researched only with a supernova in reach; AI
  Development Algorithm, Self-Assembly Routines and the Codex Magen Defense
  Grid are valued properly; combat estimates count Non-Euclidean Shielding
  and Valkyrie Particle Weave.
  Texts: Assault Cannon, Non-Euclidean Shielding, Magmus Reactor,
  Supercharge, Nanomachines, Proxima Targeting VI and the Codex Magen
  Defense Grid reworded; research shows when AI Development Algorithm will
  be exhausted.
  With this, every technology colour has been checked: RULES-CHECK.txt
  holds the questions of all four passes (W, P, G and C) for your rules
  check.

NEW IN 0.44.7 - propulsion (blue) technology checked. All 19 blue
technologies - the 6 generic ones, the base game's / Prophecy of Kings' faction
ones (with Codex's Wormhole Generator) and the 8 Discordant Stars ones - were
compared with their cards and with how each faction (and a Nekro copy) uses
them, then tested in games where every faction owns its blue technologies.
(Thunder's Edge factions have no blue technology.) Rule fixes apply to games
started in 0.44.7.
  Rules fixed:
  - Sling Relay is offered only when a ship can really be built there (the
    Ghoti All Mother counts as a dock); if nothing is built it is ready
    again and the action isn't used.
  - Aetherstream (Empyrean): the Empyrean may also give a neighbour's ships
    the +1, and the anomalies the rules create (Dimensional Tear, the Wound,
    the Veldyr home nebula) count.
  - Lazax Gate Folding (Winnu) now counts while you choose what to activate
    (the "can't reach" warning and the bots missed it), not under Enforced
    Travel Ban, and Sever cuts it. Spatial Conduit Cylinder (Jol-Nar) is a
    real adjacency: ships leaving a gravity rift through it roll, retreats
    can use it, and it is only asked about when a ship gains from it.
  - Gravity Drive can be silenced by Sanctification Field. Dark Energy Tap:
    neutral units make a system non-empty for its retreats.
  - Discordant Stars: Pilgrimage Beacons (Rhodun) now triggers whenever you
    exhaust specialty planets on your turn - paying, Psychoarchaeology,
    abilities - with its ship built after the action, and is only used up
    when a ship is made. Shrouded Skirmishers (Kollecc) and Geosympathic
    Impeller (Olradin) no longer exhaust themselves (the cards don't).
    Lightning Drives (Gledge) leaves Gravity Drive for the ship that carries
    something. Spark Thrusters can't move a ship into a supernova or an
    asteroid field it can't enter. Moult, Brood Pod and the other "produce
    1 ship" abilities no longer get Sarween Tools. Several abilities that
    exhaust your planets (Bishop Ulin, Stone's Embrace, Udosh B'rtul, Solis
    Morden, Impressment Programs, Incite Revolution) now trigger what
    exhausting a planet triggers (Arcane Citadel, Olradin policies...).
  Bots use them better: Sling Relay only with money and fleet room, where the
  ship helps (28% of their Sling Relays used to build nothing); Gravity Drive
  plans no longer fall apart when two ships needed the +1; Rift Engines /
  Wraith Engine move the one ship they boost instead of cancelling the move,
  and Rift Engines is used only when the plan needs it (it cost them 10
  ships in the tests); Midas Turbine and Geosympathic Impeller are used when
  they help; Wormhole Generator no longer stacks tokens or drops them into
  supernovas and moves a badly placed one; Chaos Mapping builds where the
  floating factories face enemies and is researched early by the Saar;
  Spatial Conduit also for landing on planets; Pilgrimage Beacons picks the
  threatened system.
  Screens: the move screen shows every +1 effect (Lightning Drives, Ionian
  Fuel Refinery...), not only Gravity Drive; the "only 1 ship can move
  further" message gives the real number; summaries for Antimass
  Deflectors, Light/Wave Deflector, Dark Energy Tap, Sling Relay, Aetherstream,
  Shrouded Skirmishers and Geosympathic Impeller follow their cards.

NEW IN 0.44.6 - biotic (green) technology checked. Every green technology -
the 6 generic ones with the Codex versions of X-89 Bacterial Weapon, and the
27 faction ones (base game, Prophecy of Kings, Codex's Yin Spinner, Thunder's
Edge, Discordant Stars) - was compared with its card and with how each
faction (and a Nekro copy) uses it, then tested in games where every faction
owns its green technologies. Rule fixes apply to games started in 0.44.6.
  Rules fixed:
  - Rin (Jol-Nar hero): each technology may be replaced once - a new one
    can't be swapped again (the bots swapped X-89 and Hyper Metabolism back
    and forth up to 20 times).
  - L1Z1X Harrow is a bombardment: X-89 Bacterial Weapon (doubled hits and
    the planet exhausted, or "destroy all their infantry" without the
    Codex) and Proxima Targeting VI now apply to it.
  - Dacxive Animators also after a Kyro Subversive win. Bio-Stims comes last
    at the end of your turn (it can ready Predictive Intelligence) and says
    what it readied.
  - Bioplasmosis (Arborec): infantry move once - ones that just arrived
    can't move on. Neuroglaive (Naalu): resolved before Minister of Peace,
    Nullification Field or Starlancer can end the turn. Hydrothermal Mining
    (Deepwrought) counts every ocean card in play (a Nekro copy gains too).
    Radical Advancement: the new technology is gained, not researched (no
    Anti-Intellectual Revolution). Yin Spinner without the Codex: only after
    the PRODUCTION ability. Instinct Training (Xxcha) can't cancel Black
    Market Dealings. Genetic Recombination (Mahact) works under
    Representative Government.
  - Discordant Stars: Networked Command (Ghoti) and Unity Algorithm (Edyn)
    work for a Nekro copy; Zhrgar Stimulants (Kjalengard) can let any player
    reroll after their combat roll, and you are asked with a single miss;
    Stone's Embrace (Khrask) now also covers the strategy tokens spent at an
    entropic scar and on Personnel Writ; Conventions of War Abandoned's
    X-89 action counts every unit with bombardment.
  Bots use them better: no more Bioplasmosis ping-pong (75% of their moves
  used to go straight back); Bio-Stims readies what is worth it (a
  technology with another use this round, or the best planet) and not after
  passing; Production Biomes is used (its strategy token isn't spent on a
  lesser secondary); Instinct Training protects their own action cards from
  Sabotage and stops strong cards with a single token; the Edyn vote for the
  outcome they predicted; Envoy Network adds the missing trait planets for
  its 4 votes; Networked Command waits for a contested or the last agenda;
  Indoctrination Teams, Yin Spinner and Voidwatch choose sensibly;
  Psychoactive Armaments at 2 misses; Neural Motivator, Bio-Stims,
  Psychoarchaeology and Applied Biothermics are researched more often.
  Texts: X-89 / Magen are named "ΩΩ" in Codex IV games; Yin Spinner shows its
  plain name without the Codex; Dacxive Animators, Hydrothermal Mining,
  Envoy Network and Zhrgar Stimulants summaries follow their cards.

NEW IN 0.44.5 - cybernetic (yellow) technology checked. Every yellow
technology - the 6 generic ones and the 34 faction ones (base game, Prophecy
of Kings, Codex, Thunder's Edge, Discordant Stars) - was compared with its
card, and with how each faction (and a Nekro copy) uses it; then test games
were played with and without every faction owning its yellow technologies.
(Codex has no yellow technology of its own - the Codex Omega cards come with
their colours' checks.) Rule fixes apply to games started in 0.44.5 (older
saves play on as before).
  Rules fixed:
  - Sarween Tools and AI Development Algorithm work only with the PRODUCTION
    ability (Living Rules FAQ): not with Sling Relay, Integrated Economy,
    Contractual Obligations, Parallel Production, Saar Chaos Mapping, Dirzuga
    Rophal, Duha Menaimon, Letani Miasmiala or Umbat. Agency Supply Network
    (Keleres) doesn't follow those productions either.
  - Graviton Laser System: hits the non-fighter ships can't take go to the
    fighters (they used to be lost). Graviton and Antimass Deflectors now work
    with every space cannon shot - Experimental Battlestation, Coil
    Overcharge, SEIDR Project and Wrath Machina too.
  - Transit Diodes: ground forces from space areas too, onto 1 or more of
    your planets; it works when you control a single planet.
  - Integrated Economy: comes after the planet is explored (an attachment
    can raise what you may build). Predictive Intelligence: the 3 extra votes
    in the agenda phase only (not on an Executive Order agenda).
  - Agency Supply Network (Keleres): the second Production must be in
    another system. Hegemonic Trade Policy (Winnu): a space dock on the
    swapped planet produces by its new value, and an exhausted planet with a
    dock can be swapped for that. Mirror Computing (Mentak) and Transparasteel
    Plating (Yssaril) work for a Nekro copy. Planesplitter / Neural Parasite
    (Obsidian side) can't be researched in any way, and a Nekro copy flips
    with the Firmament. Subatomic Splicer (Crimson): fighters too, and not
    while the home system is blockaded. Salvage Operations (Mentak): no trade
    good for a draw. Temporal Command Suite (Nomad) is offered after Thunder's
    Paradox exhausts an agent. E-Res Siphons (Jol-Nar) pays before Minister
    of Peace can end the turn. I.I.H.Q. Modernization no longer shows in the
    Ta Zern or UNIT.DSGN.FLAYESH lists.
  - Discordant Stars: Parallel Production (Ghoti) makes any unit and works
    for a Nekro copy. Encrypted Trade Hub (Edyn) works for a Nekro copy,
    counts rider predictions, and its owner can exhaust it to let 1 relic
    change hands in a transaction. Contractual Obligations (Roh'Dhna): the
    player picks the system and must build if they can. Daedalon Flight
    System (Tnelis): the Tnelis choose which ship takes the hit. Local
    Contracts (Nokar): the Production of 1 unit, also in a system holding
    your token, and a token from a pool when reinforcements are empty.
    Emergency Deployment (Axis): fighters a moved dock held are checked.
  Bots use them better: Graviton only when the target has fighters to hide
  behind; Transit Diodes reinforce a threatened valuable planet;
  Predictive Intelligence rearranges when tactic tokens run out; Scanlink
  explores their own planets; Integrated Economy builds what the planet
  allows; Quantum Datahub (Hacan) weighs the cards as the bot values them;
  Hegemonic Trade Policy takes the biggest gain; Emergency Deployment
  places new docks on good planets (no more moving the home dock around);
  Local Contracts and Sanctification Field (Rhodun) pick what matters in
  that system; Sentient Datapool keeps trade goods for spending objectives;
  Daedalon picks the ship it destroys; Scanlink, Transit Diodes,
  Integrated Economy, Predictive Intelligence, Agency Supply Network and
  Executive Order are researched more often.
  Texts: Merged Replicators says "match" (nothing is swapped); Transit
  Diodes, Predictive Intelligence, Local Contracts, Parallel Production,
  Vector Programs and Encrypted Trade Hub summaries follow their cards; the
  Integrated Economy production screen shows the cost limit.

NEW IN 0.44.4 - every breakthrough checked (Thunder's Edge and Discordant
Stars). Each card was compared with its printed text, and 132 test games were
played where every faction had its breakthrough. Rule fixes apply to games
started in 0.44.4 (older saves play on as before).
  Rules fixed:
  - Creuss: Particle Synthesis did nothing at all (the game never found the
    card). It works now, and the "1 cheaper per wormhole" part no longer
    needs your ships in the system.
  - Mentak: Corsairs move through systems with other players' ships when
    the active system holds another player's non-fighter ships.
  - Naaz-Rokha: Eidolon Maximum moves on its own as a ship (Move 3, no
    capacity needed) and no more mechs can be placed while it is out.
  - Nekro: Valefar Assimilator Z now gives Hylarim, Fourth Moon, Y'sia,
    Memoria, Arc Secundus, Van Hauge and the Deepwrought / Firmament
    flagship abilities.
  - Argent: Wing Transfer moves ships among the active system and every
    neighbouring system with your command token; a carrier takes its cargo.
  - Empyrean: Void Tethers go only on real borders (not across wormholes or
    hyperlanes).
  - Letnev: Gravleash uses the fastest ship actually moving with them; the
    +X goes to the ship that gains most from it.
  - Vuil'raith: the ingress tokens move into rifts even if the Fracture was
    already in play. Hacan: the Auto-Factories token comes before the fleet
    pool check. Arborec: Psychospore works with infantry in space too.
  - Nomad: Thunder's Paradox can ready another player's agent, and has
    "don't ask again this round". Jol-Nar: Specialist Compounds counts your
    synergy colour. Yssaril: the trade after sharing Stall Tactics doesn't
    count against the once-per-turn limit.
  - Saar: Deorbit Barrage is only offered with a planet in reach.
  - Last Bastion: The Icon checks the fleet pool where the ships go (ground
    forces aboard ships count). Ral Nel: Data Skimmer keeps one copy of the
    card. Deepwrought: Visionaria Select excludes unit upgrades, and only
    asks players who can buy. Crimson: no new breach in a home system.
  - Discordant Stars: Celdauri get the Celagrom as a real second flagship;
    Cymiae purge only their own notes; Dih-Mohn's card readies only if
    ships were built; Axis trade goods only after a real replenish; Bentor
    players may decline the explore; Li-Zho / Olradin coexist only beside
    other units; Khrask's Grove infantry can't be committed the same action;
    Erasure Corps (Lanefir) sees every purge; Cryptic Insights still counts
    as exploring; the Collector's Museum handles duplicate cards; Tribunes
    reroll and repair per ship; Ghoti retreats respect anomalies; Dhonraz
    stations fire at invaders; Mirveda / Roh'Dhna / Kortali flip cards flip
    when the upgrade comes later; Nokar get paid when their hired ships win;
    the Vaden vault also stops Seize Artifact, Queen Lucreia, Seeker Drones,
    Account Siphon and Extreme Duress; the Nivyn ignore scars when they
    fire; the Veldyr home nebula gives the defender +1; Synchronicity VI and
    Rhodun's Reliquary research is free and offered only when possible;
    Mortheus can swap fighters; Dreamwalkers rolls are shown; Raiding
    Parties says what it rolled; Hidden Hardpoints closes the combat screen.
  Bots now use them better: Mahact keeps the technologies its objectives
  need; Saar spends dice by the defenders; Keleres keeps Custodia Vigilia
  for real payments; Kolume / Rhodun take the free technology; Augurs only
  swap weak exploration cards; Bentor take the frontier deck for the unknown
  fragment; Ghoti and Vaylerian use their cards; Nokar place the neutral
  fleet in the leader's way; Olradin rise up only when they would win;
  Titans fight instead of coexisting when the planet is theirs for the
  taking; Naalu and Jol-Nar follow secondaries their card makes cheap;
  Florzen bid sensibly; Edyn's targets show a secret instead of hosting a
  guest; Xxcha count Archon's Gift when planning spending.
  Sol: the production screen no longer caps ground forces / fighters at the
  production limit (Bellum Gloriosum).

NEW IN 0.44.3
  - Breakthrough cards (Thunder's Edge): every faction's breakthrough is now
    drawn as a card in the layout of the printed ones - emblem and name in
    the dark band, the ability in the light panel, the frame shading between
    its two synergy colours, the colours with the exchange arrows at the
    foot, and the exhaust mark when using it exhausts the card. Where:
    * Technology - now "Technology & Breakthroughs" in the game menu: yours
      is the first card of "Yours" and "All", and a new "Breakthroughs" tab
      shows every player's. A opens it large, with whether you have it, how
      to get it, its synergy and how to use it.
    * Faction sheet, secrets and technology page (X): under the technology
      list. Click it or press Y for the large view (L1/R1: other players).
    * Your cards > Faction: the same card.
    The band across a card says NOT GAINED YET or EXHAUSTED.
  - Retrowave: the Fracture's systems showed the Voidfall paintings. They are
    now Retrowave pixel art of the new design (the Simplistic tileset keeps
    the painting). Thunder's Edge, before the expedition turns it over, has
    its Retrowave storm-cloud look of 0.28.1 back (you preferred it).
  - Map side panel: Thunder's Edge and the Fracture no longer say
    "placeholder". The Fracture says INACTIVE (not in play yet) and how it
    comes in; once it is in play its systems say "The Fracture (active - in
    play)". Thunder's Edge shows how many expedition slices are claimed and
    how the expedition works. In games without the Thunder's Edge module
    both say so.

NEW IN 0.44.2 (your tester's reports)
  - Fighter II: fighters that could only reach the active system with
    Gravity Drive's +1 each tried to use the +1 themselves ("Gravity Drive
    can only boost one ship"), so a carrier couldn't take them along. Now
    they ride in a moving ship with room, and only fly on their own (with the
    +1) when there is none.
  - G'hom Sek'kus (Sardakk commander): a planet with both infantry and a mech
    always sent the infantry. It now asks which one.
  - Coexisting units (Thunder's Edge): at the landing step of a tactical
    action you are asked whether to attack another player's units coexisting
    on a planet of that system - also when no new ground forces land (your
    units already there fight). If your own units coexist, you may end the
    coexistence the same way and take the planet if you win.
  - Moving ships: ships near the active system that can't reach it are now
    listed at the end of the move screen, with why (too far, starts in a
    nebula, your command token is there, or blocked on the way). The
    Exotrireme II report: their reach checked out in ~5000 test cases with
    nothing in the way - please send a bug report if it happens again.
  - Bots and Mecatol Rex: they set up for the custodians (a ship with spare
    ground forces next to or in Mecatol Rex, the 6 influence kept), keep a
    ship on Mecatol Rex (and Styx) once they hold it, land spare ground
    forces there, and go for it when its holder leaves it open (no ships,
    one ground force or none) - "an attack of opportunity". Styx is valued
    as the victory point it is.
  - Bots and the Saar: the factory that moves is the one whose fleet goes
    along (the Saarball), its own warships come with it, it gets 2 escorts
    with an enemy next door, and the bots work toward Floating Factory II.
  - The G'hom Sek'kus, Fighter II and coexistence changes apply to games
    started in 0.44.2; saved games from before carry on as they were.

NEW IN 0.44.1 (your 0.44.0 list)
  - Galaxy setup: "Place the tile here?" has real Yes and No buttons now
    (and a click anywhere else on the map no longer counts as "yes"). The
    box sits above or below the space, so the tile stays in view.
  - Galaxy setup with the mouse: a click chooses a tile in your hand
    (pointing at the tiles no longer changes them), and pointing at a marked
    space always shows the chosen tile there - also after switching tiles.
    A click on an unmarked space does nothing.
  - The new Fracture and Thunder's Edge tiles (the shattered crimson glass,
    the storm) now show in Simplistic and Retrowave too, on the map, in the
    expanded tile and on the waiting placeholders - not only in Voidfall.
  - Before the game started (during galaxy setup) the Fracture was drawn in
    its old order (egress points at the ends); it now matches the game.
  - Your cards has a fifth tab, "Faction": plot cards (the Firmament / the
    Obsidian - played or still in hand, with whose tokens), Axis Orders
    (where each one is), Olradin policies, Li-Zho traps, Deepwrought ocean
    cards and your Thunder's Edge breakthrough. A to read each one.
  - Faction picker: the mouse wheel scrolls the grid freely; the arrow keys
    still jump from faction to faction.
  - Faction sheet: a "pieces" tray in the bottom right with the faction's
    own tokens drawn as pieces - Vaden debt (the other players' control
    tokens), Firmament / Obsidian plots with their control tokens,
    Vuil'raith captured units, Edyn Sigils (active / inactive), Myko-Mentori
    Omen dice, Creuss wormhole tokens, Empyrean Void Tethers, the Naalu "0"
    token, Nekro assimilator tokens on the technologies they copied, Titans
    sleepers, Last Bastion galvanize tokens, Crimson breaches (active /
    inactive), Kjalengard Glory tokens and Veldyr Branch Offices (open / to
    place). Click it (or Y) to open them large, each with what it means now;
    L1 / R1 there steps to the next faction with pieces.
  - Fixed: the Veldyr never received their first Branch Office (Tax Haven) -
    it had no name, so it was never dealt. New games deal all four; games
    started earlier carry on as they were.

NEW IN 0.44.0 (the ground combat overhaul - the last Miyoo version)
  - Ground combat: only the invaders make planetfall - they drop from the
    sky onto the planet (a fiery trail, dust when they land); the defenders
    stand on the field from the start.
  - 21 factions fight with their own units on the ground (only there - not
    in space combat or on the map). Options > Ground combat switches every
    faction back to the "Default ground animations":
    Arborec - plant soldiers spitting spore clouds that hang over the enemy,
      a plant behemoth lobbing seed bombs; thick overgrowth under all their
      units (half the field when they defend; it spreads when they invade).
    Creuss (blue) and Mahact / Crimson Rebellion (red) - glowing seams,
      units that phase out and back in every second, neon blood.
    Muaat - metal eggs on four spider legs with orange plasma; the giant one
      has two flamethrowers.
    Naalu - snake-bodied soldiers; crystal fighters.
    Nekro - one-eyed robots with red pulse lasers, a giant drone with a red
      gatling laser, and swarms of drones over the field.
    Sardakk N'orr - war bugs; a giant beetle firing blue plasma balls.
    Vuil'raith - eldritch horrors with green flames and slime; mechs grown
      over with bloody flesh.
    Empyrean - bat wings. Shipwrights of Axis - an ant's body. Myko-Mentori -
      mushroom caps. Kyro - a sickly miasma over the whole field.
    Titans of Ul - purple lasers, a robot mech with a long purple beam, and
      a giant robot for a PDS that fires rockets.
    Florzen - jellyfish with purple lightning; a mechanical jellyfish with a
      hyper beam.
    L'tokk Khrask - rock golems with grass on their backs firing crystal
      shards, a crystal golem mech, patches of overgrowth on the field.
    Glimmer of Mortheus - one nebula for each infantry, mech and structure;
      their slow stars go supernova, the mechs' collapse into black holes.
    Roh'Dhna - soldiers and battle droids mixed; a crystal-plated robot mech.
    Zelian Purifier - floating rocks hurling slow rocks (bigger ones for the
      mechs and structures), and a meteor shower leaving craters.
    Cheiran - crabs with slimethrowers. Ghoti - fish monsters breathing
      superheated gas; a giant angler fish.
  - Each tileset has its own variant: Retrowave in neon pixels, Voidfall
    painted with glowing light and luminous overgrowth.
  - Every one of those weapons has its own sound (31 new ones, all made by
    the game itself): spore puffs, seed pods, flamethrowers, pulse lasers,
    bone darts, plasma balls, slime, humming beams, rockets, lightning, the
    hyper beam, crystal chimes and shattering, stars, supernovae, black
    holes, rocks, meteors, slimethrowers, steam, droid blasters and more.

NEW IN 0.43.4 (your rules-check answers, the tester's reports, play areas)
  - Play areas open up: point at a player's play-area tile beside their
    faction tiles (the D-pad stops on it now, or click it) and press A -
    their cards in play open large with the full text: promissory notes in
    front of them, relics, laws they were elected to, a hero beside the
    board, Saint Binal's technologies, policies, Axis Orders, Omen dice,
    The Sowing. Left / right turns the cards, L1 / R1 goes to the next
    player who has something in play, B closes. Cards you may not see
    (the Oracle AI) stay face down.
  - B is one button for "back" and "undo" and never answers a question:
    "No", "Skip", "Don't use it" and the like are chosen with A (or X on
    the payment and expedition screens: "Don't pay", "Not now"). After you
    press Pass, B goes back to the action list.
  - Entropic scar: at the start of the status phase, a player with ships
    in a scar may spend a strategy token to gain one of their faction
    technologies (it was missing).
  - N'orr Supremacy (Sardakk breakthrough) now offers a real research:
    specialty planets, AI Development Algorithm and the like count for
    the prerequisites (it only listed unit upgrades you already met).
  - G'hom Sek'kus (Sardakk commander) can bring ground forces to Mecatol
    Rex without ships there, and the custodians can be taken that way.
  - Codex + Thunder's Edge: the Thunder's Edge versions of the Omega cards
    are used whenever the Codex or Thunder's Edge is ticked.
  - Pyndil Gonsuul (Vaylerian commander) gives +2 capacity to one ship of
    your choice, as the card says. Bishop Ulin and Pre-Fab Arcologies say
    more clearly what they do. The Florzen ability is "Shadow Markets"
    (the latest printing).
  - Kingslay: the bots push harder against a Mecatol Rex holder who leads
    by a point or more.
  - Galactic events: a red warning when more than 2 are ticked.
  (Games started before 0.43.4 keep the old rules so their saves load the
  same way.)

NEW IN 0.43.3 (your tester's bug reports)
  - Fixed: gaining a command token during your tactical action (N'orr
    Supremacy after winning a combat, an exploration card...) gave you
    another action straight after it. The computer players had the same
    free action. (Games started before 0.43.3 keep the old behaviour so
    their saves still load the same way.)
  - Fixed: a crash when zooming the map with the mouse wheel in the
    Retrowave tileset.
  - With Thunder's Edge, Warfare and Construction show Thunder's Edge's
    revised wording (the rules already used it).
  - Codex (Omega) cards carry the Omega sign after their names while the
    Codex is ticked, with the current wording: Magen Defense Grid, X-89
    Bacterial Weapon, Wormhole Generator, Yin Spinner, Magmus Reactor,
    Iconoclast, Z'eu, M'aban, Brother Milor, Brother Omar, Dannel of the
    Tenth, Xxekir Grom, War Funding, Greyfire Mutagen, Stymie,
    Acquiescence, Cybernetic Enhancements, Make an Example of Their World,
    Turn Their Fleets to Dust and Fight with Precision. X-89 is now the
    version printed in Thunder's Edge: your bombardment and ground combat
    rolls make twice the hits, and each planet you bombard is exhausted
    (new games).
  - If the game crashes, the next start makes a bug report by itself
    (a "bug-report-...-crash" folder next to the game, with the crash's
    details) and the title screen tells you where it is.

NEW IN 0.43.2
  - Battles in the Fracture have their own backgrounds in every tileset:
    space fights happen in shattered crimson space with light running
    down the cracks (at an egress, a white tear in space draws motes of
    light into it); ground fights on Cocytus (frozen sea), Styx (black
    basalt and dark water in the rain), Lethe (pale ash, a milky river,
    drifting mist) and Phlegethon (black glass and a river of fire), the
    ground split from an impact with shards of broken sky hanging over it.
  - Thunder's Edge has its own: in space the planet sits in the calm eye
    of a turning storm with lightning in the clouds; on the ground, a
    rain-lashed plateau with lightning striking its spires.
  - The Fracture's order is back to planets at the ends: Cocytus, egress,
    empty, Styx, empty, egress, Lethe / Phlegethon. Games started before
    this version keep the order they began with.

NEW IN 0.43.1
  - Voidfall tileset: the Fracture and Thunder's Edge have their own art
    instead of the Retrowave pictures. The Fracture is shattered space -
    crimson shards with molten light running down the cracks (each of its
    seven systems is different; the egresses are white tears in it) - and
    Thunder's Edge is a storm turning round a calm eye with the planet
    waiting in it. Cocytus, Styx, Lethe, Phlegethon and Thunder's Edge
    have their own planet pictures. Once the Fracture comes into play its
    systems keep the same look, and Thunder's Edge keeps its storm when it
    lands in an empty system.

NEW IN 0.43.0 (your 0.42 feedback, the strategy guide, and a debugging
pass over every faction)
  - Your bug list: hint bars say Space (not A) for passing on a PC; undo
    goes back past the computer players' answers; the Yssaril agent can
    copy the Saar agent; you may leave units behind on purpose (with a
    warning); Nekro Valefar Assimilator and their breakthrough steal
    technologies; Artuno only counts trade goods from the supply; AI
    Development Algorithm no longer shows techs as locked; the vote panel
    shows every vote cast before yours; backing out of a spend objective
    no longer pays it; the Last Bastion's starting technology; ingress
    tokens are drawn on the map (a pulsing arrow into a vortex).
  - Strategy Core rebuilt from your 64-faction strategy guide: each
    faction's opening, cards, technology path, leaders and Thunder's Edge
    plan. The faction picker shows the guide's difficulty, tags and
    summary.
  - Most of your RULES-CHECK answers (D1-D135, T1-T33, U, V, C, P1-P16)
    are in - see RULES-CHECK.txt for the few I still need your word on.
  - Discordant Stars factions get their breakthroughs with Thunder's Edge
    (all 34, in our own words).
  - Play areas: the cards a player has in play (other players' notes,
    relics, laws, a hero placed this round, Axis Orders, Omen dice, the
    Sowing's trade goods...) sit in a hex beside their faction tiles; the
    side panel lists them. The objectives board shows the Oracle AI card,
    Turra Sveyar's contracts, and (Y) the secrets others have scored.
  - New tiles: Nova Seed (Ba'al) and the Zelian asteroid field (Cataclysm)
    in every tileset; the Ghoti Void tile shows their emblem; mech wrecks
    stay on the field; Fracture voids are warp storms; Voidfall nebulae
    have orange tendrils.
  - New Game: Galaxy Random / Draft / Seeded - a seeded galaxy is balanced
    and the same for everyone with the same seed; Y shows each seat's
    slice (resources, influence, wormholes, anomalies).
  - The Thunder's Edge expedition has a rotary menu (turn the shrouded
    tile, join a winglet); anomaly rules show in red in the side panel;
    arrows in editors are clickable and WASD steps through them.
  - Computer players: smarter Diplomacy; Gauss Cannons placed and moved;
    and after the debugging pass they use many abilities they used to
    ignore - Black Market Dealings, Lost Star Chart, Nav Suite, Scuttle,
    Spark Thrusters, Nanomachines, Wing Transfer, Miniaturization
    carrying, Ahk Ravin, Sever, Mirik Aun Sissiri, Ahk-Syl Siven, Disciple
    Fran, Operator Kkavras, Udosh B'rtul, Autofabricator, the Olradin
    policies; they spread mechs for Mechanize the Military, play Thunder's
    Edge Warfare only when it does something, stop activating Fracture
    egresses for nothing, and Kingslay bots gather a fleet next to
    Mecatol Rex and go for the holder's home too.
  - Fixed (debugging pass): Bounty Contracts paid before the points;
    Hired Guns retreating past the fleet limit; Biophobic votes;
    coexisting units that beat off an invader; a Daedalon mech left on a
    planet beside its owner's dock; Integrated Economy's limit; a crash
    risk when a new planet appeared mid-turn (Mirage, Avernus); and more
    (see RULES-CHECK.txt, E1-E8).

NEW IN 0.42.2 (bot testing, parts 2 and 3)
  - Computer players send an escort with carriers that have to pass
    enemy space cannon (the escort takes the hits).
  - Ships handed out by an effect go where the fleet pool has room: the
    Axis agent Shipmonger Zsknck, Axis Orders, War Effort, Warfare Rider
    and Freelancers lost a ship to the fleet limit about 1 time in 3
    (60 test games: 203 ships lost over the fleet pool before, 90 now).
  - Cards the bots never played now get played: Diplomacy Rider,
    Sanction, Divert Funding (an entry technology for a better one) and
    Tactical Bombardment (before an agenda phase). Cards they still don't
    use are the first they discard when their hand is full.
  - Fixed: Colonial Redistribution on a planet where a Cheiran mech died
    left two players' armies on the same planet (RULES-CHECK D135).

NEW IN 0.42.1 (bot testing, part 1)
  - Computer players take along fighters and ground forces that would
    otherwise be stranded when their ships leave a system. The Ghoti never
    left home because of this.
  - They now count enemy space cannon (PDS) and the gravity-rift loss roll
    before moving, instead of sending lone ships to die round after round.
  - Factions whose starting infantry stand on two or three home planets
    (Hacan, Li-Zho, Naalu, Xxcha and many Discordant Stars factions) no
    longer keep a guard on every one in the first rounds, so their
    carriers leave full.
  - Mirveda bots use their fighters as invaders (Combat Drones) and build
    fighters instead of infantry; Ghoti bots buy carriers so the flagship
    isn't their only transport; nobody takes Construction with no planet
    to build on.
  - Bots stop piling infantry at home when they have nothing better to buy
    (an Arborec bot built 18 in one go and lost them all to Plague).
  - Fixed: Titans of Ul bots couldn't assign bombardment hits when their
    PDS had to sustain damage (could stop a game).
  - Logs name a moving Ghoti home "<system> (Ghoti Wayfarers home)".

NEW IN 0.42.0
  - The last four Discordant Stars factions are playable - all 34 now:
      * Veldyr Sovereignty: four Branch Office notes that attach to other
        players' planets and pay the Veldyr every status phase, Lancer
        dreadnoughts with bombardment and space cannon, the SEIDR Project
        firing between combat rounds.
      * Li-Zho Dynasty: Traps hidden face down on their planets -
        Minefields, Account Siphon, Gravitic Inhibitor, Interference Grid
        and a Feint; Heavy Bomber fighters; a hero that rearranges every
        Trap.
      * Mirveda Protectorate: Gauss Cannons - PDS that sit in space, move
        like ships, fire space cannon and bombard; fighters that land as
        infantry (Combat Drones); Orbital Defense Grid.
      * Ghoti Wayfarers: a home system that moves with their flagship, the
        All Mother building ships wherever she is, a planet card that isn't
        on the board, Parallel Production and Networked Command.
  - The system panel shows Branch Offices and Traps (face down unless you
    are the Li-Zho); the faction sheet shows them too, plus the Gauss
    Cannons and the Ghoti planet card.
  - Your RULES-CHECK questions for these four: D119-D134.

NEW IN 0.41.0
  - Six more Discordant Stars factions are playable (30 of 34):
      * Free Systems Compact: ships rallied into the free worlds (Rally to
        the Cause), planets nobody controls spent by their Diplomats, the
        Vox flagship, Envoy Network votes, a hero that makes a planet
        untouchable (the Heart of Rebellion).
      * Edyn Mandate: a free secondary after each primary (Grace), mechs
        that turn systems into Sigils, no passing through anomalies they
        hold (Decree), predictions on every agenda (Radiance), Allant's
        extra action, Midir's agendas by decree.
      * Nokar Sellships: 12 destroyers (Private Fleet), Sabre destroyers
        that hit back when they die, ships hired out to the active player
        (Hired Guns), escape routes for their retreats.
      * Shipwrights of Axis: commodities turned into Axis Order cards that
        other players buy in deals and use for free ships; Industry
        Secrets, docks with Production 5 under their mechs.
      * Myko-Mentori: four Omen dice to replace their rolls (Divination),
        infantry that grow into space docks (Mycelium Ring), commodities
        from every dock and every battle (Necrophage), a hero that binds
        other players' heroes.
      * Ghemina Raiders: two flagships - the Lady (Bombardment) and the
        Lord (capacity 7) - two heroes, +2 for a pair of identical ships
        (Rule of Two), Combat Transport carriers.
  - Deals can include Axis Order cards.
  - The faction sheet shows the Omen dice, the Axis Orders, where the Lady
    is, the Edyn Sigils, the Heart of Rebellion and the Nokar destroyers.
  - Your RULES-CHECK questions for these six: D99-D118.

NEW IN 0.40.0
  - Six more Discordant Stars factions are playable (24 of 34):
      * Kollecc Society: new ships can vanish onto their faction sheet
        (Cloaked Fleets) and reappear wherever their fleet moves (Shroud of
        Lith), a peek at the exploration and relic decks (Treasure Hunters),
        a flagship that takes the whole retreating fleet into hiding.
      * Glimmer of Mortheus: when attacked in space they copy one of the
        attacker's ships (Facsimile), they can add votes to another
        player's vote (Illusory Presence), production in empty space
        (Fabrication Grid), lost units that come back next door.
      * Vaden Banking Clans: players who follow their strategy card put a
        control token on the Vaden's sheet (Fine Print); the Vaden cash
        tokens in for ships (Collateralized Loans), infantry and trade
        goods; neighbours can buy tokens back. Tokens can also be part of
        any deal with them.
      * Savages of Cymiae: they draw one action card less to take one from
        the discard pile or place an infantry (Autonetic Memory), their
        played cards are purged (Cybernetic Madness), infantry that come
        back after dying, a flagship that steals action cards.
      * Nivyn Star Kings: gravity rifts never destroy their ships, anomalies
        near their structures don't slow them (Celestial Guides), the Wound
        (a nebula and gravity rift their mech moves around), a flagship
        that removes enemy units instead of destroying them.
      * Olradin League: three Policies, each chosen + or - at the start
        (The People, The Environment, The Economy), a flagship that speeds
        up the whole fleet, technologies that ready planets.
  - The faction sheet shows the Kollecc's cloaked units, the tokens on the
    Vaden's sheet, the Olradin policies and where the Wound is.
  - Your RULES-CHECK questions for these six: D85-D98.

NEW IN 0.39.0
  - Six more Discordant Stars factions are playable (18 of 34):
      * Bentor Conglomerate: explorers - a commodity per exploration, a
        second exploration at the end of their tactical actions (Secret
        Maps), Fragment tokens that power their flagship and commander,
        planets with specialties that produce (Broker Network).
      * Dih-Mohn Flotilla: destroyers at half a fleet token, Aegis
        dreadnoughts that take the hit for another ship, ships built where
        they explore (Impressment Programs), no more infantry than ships in
        space (Flotilla).
      * Florzen Profiteers: Corsair fighters that fly on their own and are
        sold into other fights (Mercenaries), two relics to choose from
        (Data Leak), Blackmail Programs, no action cards against their
        flagship.
      * Gledge Union: Mantle Cracking (4 trade goods, the planet becomes
        2/0), mechs that dig influence into resources, Orion Platforms that
        explore when they fire, Lightning Drives.
      * Augurs of Ilyxum: they always know the next public objective
        (Oracle AI), a second public objective instead of a secret
        (Psychographics), technology for trade goods, a hero that rewrites
        the next objective.
      * Berserkers of Kjalengard: Glory tokens where they win (natural 10s
        there make an extra hit), their fallen captured and turned into
        command tokens (Heroism), Star Dragon carriers through anomalies.
  - Glory tokens and Core tokens are shown on the map and in the system
    panel; the faction sheet shows Fragment tokens, Glory and Core tokens
    and (to the Augurs player) the objective on their sheet.
  - Fixed: Industrious (Roh'Dhna) now really turns a new space dock into a
    war sun.
  - The bots' Kjalengard no longer take War Sun as their starting unit
    upgrade (they couldn't afford one for rounds).
  - Your RULES-CHECK questions for these six: D57-D84.

NEW IN 0.38.0
  - Six more Discordant Stars factions are playable (12 of 34):
      * L'tokk Khrask: planets vote with their resources (Lithoids), +1
        resource on planets without ground forces, bombardment hits that
        become landing infantry (Meteor Slings), the Splintering Gale.
      * Zealots of Rhodun: every technology specialty covers 2
        prerequisites, voting after the speaker (Conspirators),
        Sanctification Field silences a rival's technology.
      * Zelian Purifier: Impactor infantry that bombard, Shard Volley,
        build a new design at once (Obsessive Designs), a hero that wrecks
        a system's planets.
      * Roh'Dhna Mechatronics: new space docks become war suns
        (Industrious), ships recycled for trade goods, war suns count as
        structures for objectives, Contractual Obligations.
      * Tnelis Syndicate: an extra secret objective draw and one more held,
        Blockade Runner destroyers that slip through enemy fleets, a hero
        that copies another player's scored secret.
      * Monks of Kolume: their ships get Space Cannon 8 on their own
        actions, Meditation readies technologies, Omniscience Field, the
        Rook mech.
  - Your RULES-CHECK questions for these six: D30-D56.

NEW IN 0.37.0
  - Discordant Stars (fan-made, by the Discordant Stars team) can be ticked
    on the Modules screen, with or without Thunder's Edge (with it on, the
    faction breakthroughs are off). Its 34 factions come in batches; the
    first six are playable now and have their own group in the faction
    picker (the rest still say "coming soon"):
      * Kortali Tribunal: Zealous (Warfare's secondary works as its
        primary), Ruthless (a free hit when invading a planet its owner has
        exhausted), Deliverance Engine, Tempest Drive, the Justicar mech
        whose shield can't be taken away.
      * Vaylerian Scourge: Raider cruisers, Cargo Raiders (no retreat in
        the first round without paying a trade good), Scour (an action card
        readies a planet you just took), Raze.
      * Lanefir Remnants: no technology specialties - Iconoclasm spends
        relic fragments instead; relics become 3 explorations; War Stories
        (explore after every win), ATS Armaments rerolls.
      * Kyro Sodality: Contagion (Politics sends an infantry to invade a
        nearby planet), Subversive (draws count as wins), Vector Programs,
        the Kyro Rider, Brikk Strain.
      * Cheiran Hordes: two more dreadnoughts and a mech, Moult (a free
        ship after defending), mechs that count as structures, Brood Pod,
        Chitin Hulk dreadnoughts that leave fighters behind.
      * Celdauri Trade Confederation: an extra space dock, Trade Port docks
        (production from resources or influence, anti-fighter barrage),
        George Nobin docks, Henry Storcher's dock network.
    Each has its leaders, faction technologies, units and promissory note,
    a Strategy Core plan for the bots and two faction traits.
  - The Discordant Stars planets now have Retrowave and Voidfall art.
  - Your RULES-CHECK questions for Discordant Stars: D1-D29.

NEW IN 0.36.0
  - Galactic events: Thunder's Edge's optional rules that change the whole
    game. Tick Thunder's Edge on the Modules screen, then open "Galactic
    events" (the last row) and tick any of them for your next new game:
    Age of Commerce, Call of the Void, Dangerous Wilds, Hidden Agenda, Age
    of Exploration, Civilized Society, Minor Factions, Stellar Atomics, Age
    of Fighters, Total War, Wild Wild Galaxy, Weird Wormholes, Monuments to
    the Ages, Cosmic Phenomenae, Mercenaries for Hire, Rapid Mobilization,
    Zealous Orthodoxy, Advent of the War Sun and Conventions of War
    Abandoned. Each one's rules are shown under the list. (Cultural Exchange
    Program comes later.)
  - With them: technologies can be shared in deals (Age of Commerce),
    monuments and Total War's commodities are drawn on the map, and the
    faction sheet shows what each player holds from the events (atomics
    token, Alliances won or hired, purged ships, points from monuments).
  - The bots play with every event (atomics, hiring mercenaries, buying
    shared technologies, raising monuments...).
  - Thunder's Edge is no longer a preview. The last round of its rules
    questions is in RULES-CHECK.txt (T34-T51, with the open T1-T33).

NEW IN 0.35.0
  - Thunder's Edge's five factions are playable (tick Thunder's Edge on the
    Modules screen; they have their own group in the faction picker):
      * The Last Bastion: Liberate (new planets ready up, or get an
        infantry), galvanize tokens (a galvanized unit rolls 1 more die in
        combat and for unit abilities, and is the last of its group to
        die), Phoenix Standard, the Helios docks, Proxima Targeting VI.
      * The Ral Nel Consortium: Survival Instinct (ships rush to a system
        someone activates), Miniaturization (any ship carries your PDS and
        space docks; Linkships fire their space cannon), Nanomachines, the
        hero's last-passer turn, Data Skimmer.
      * The Crimson Rebellion: home beside the board, the Sorrow and its
        breaches (active breaches are adjacent to each other), only
        epsilon wormholes, Exile destroyers that open breaches, the
        Quietus (other players' units in active breaches lose their unit
        abilities), the Homesick Phantom, Sever.
      * The Deepwrought Scholarate: coexistence (their units share planets
        instead of fighting), ocean cards (1 resource or 1 influence each),
        Doctor Carrina and Aello helping others research, Ta Zern, Share
        Knowledge, Visionaria Select; their flagship slips through crowded
        systems of theirs.
      * The Firmament / The Obsidian: they score other players' secret
        objectives (no point - a facedown plot card with that player's
        control token instead), then one day turn into the Obsidian for
        good: the home system, leaders, techs, units and note turn over and
        the plots are revealed - Enervate, Siphon, Seethe, Assail, Extract
        work against their puppets. Black Ops is a gift (2 command tokens
        and 2 trade goods - and a plot on you); Malevolency is a curse that
        gets passed from neighbour to neighbour. The faction sheet shows
        the plots (yours named; the Obsidian's for everyone).
  - Every faction's breakthrough works now, the five new ones included.
  - The bots play all five: each has a Strategy Core guide (card picks,
    technology paths, units, deals - from the Space Cats Peace Turtles and
    Cardboard Crash Course faction guides, in our own words) and two
    faction traits of its own (shown with the bot's personality), e.g. the
    Firmament's "Puppet Master" and "Coup Clock".
  - The rules questions are in RULES-CHECK.txt (T19-T33).

NEW IN 0.34.0
  - Thunder's Edge can be ticked on the Modules screen (title screen) as a
    PREVIEW: everything but its 5 new factions and the galactic events,
    which come in the next updates. With it on:
      * Its systems and planets join the tile pools in all three tilesets:
        planets with two traits or two technology specialties, space
        stations (the only player with ships in the system takes them; each
        one adds 1 to your commodity value; spend one to turn commodities
        into trade goods), the entropic scar (no unit abilities in it or
        against it), the epsilon wormhole, new legendary planets.
      * Neutral units (grey): the Fracture's guards and some cards place
        them. They fight back but never decide anything - their hits go to
        units in the order on the reference card, and they always use
        Sustain Damage, space cannon and anti-fighter barrage.
      * The expedition: at the end of each of your turns you may claim one
        of Thunder's Edge's six slices by paying its cost (5 resources, 5
        influence, 2 action cards, a secret objective, a specialty planet
        or 3 trade goods). Your first slice gives you your faction's
        breakthrough. When the sixth is claimed, Thunder's Edge (a
        legendary planet) is placed on the board and whoever holds most
        slices puts that many infantry on it.
      * Breakthroughs for all 25 factions you can play: each links two
        technology colours (synergy - their technologies and specialty
        planets count for each other) and has its own ability. Every
        breakthrough works, and the bots use them.
      * The Fracture: whenever someone gains a breakthrough, a 1 or a 10
        brings it into play beside the board - seven red systems, guarded
        by neutral ships, rich in relics. Ingress tokens on the board lead
        into its two egress systems.
      * 20 new action cards (incl. Black Market Dealings: trade relics,
        action cards and secret objectives) and 10 new relics (The Triad,
        The Quantumcore, The Silver Flame...).
      * Construction and Warfare are the revised Thunder's Edge cards:
        Construction places a structure or uses one space dock's
        Production, then places a structure (its secondary places no
        command token on the board); Warfare's primary is a tactical
        action that needs no command token (even into a system that has
        one), and its secondary uses all of your home system's Production.
  - The rules questions for all of this are in RULES-CHECK.txt (T1-T18).

NEW IN 0.33.1
  - Fixed: with the mouse, pointing at a tile at the edge of the screen
    could throw the camera to the edge of the board. Pointing never moves
    the camera now (the D-pad and WASD still do).
  - Voidfall has its own battles and New Game screen, after the box art.
    Space battles are fought in front of the system's own painted sky,
    with the void's tendrils reaching in and long engine flames. Ground
    battles are fought under the void's violet dusk. Both get the
    painting's print lines. The New Game screen has a painted backdrop:
    tendrils sweeping in from the upper right, clouds and a sea of light,
    with embers drifting and a ship crossing now and then.
  - Action cards: when one is played, its back (your picture) comes up
    first and flips over to show the card, as exploration cards do.
  - Uncharted Space art: Asteroid Rift and Asteroid Nebula now show both
    of their anomalies in Retrowave and Voidfall (rocks round the rift,
    rocks in the nebula), and the wormholes on Alpha Beta Nova are easy to
    see in Voidfall.

NEW IN 0.33.0
  - Uncharted Space is ready (title screen: Modules - tick it for your next
    new game; a game keeps the modules it started with). The fan-made
    add-on by the Discordant Stars team:
      * 24 new systems and their planets in the tile pools, in all three
        tilesets. Five legendary planets with abilities: Silence (Imperial
        Salvage Yard: a cruiser where your ships are), Echo (Bi-Phasic
        Generators: a frontier token), Tarrock (Council Black Site: predict
        an agenda for a secret objective), Prism (Mystic Library: swap a
        technology for another with as many prerequisites) and Domna
        (Fractal Gate: move a ship next door).
      * 30 action cards, shuffled in only with the module - Special
        Session, Abyssal Starpaths, Confused Sage, Classified Weapons,
        Bounty Contracts, Forbidden Knowledge and the rest. The game asks
        when one can be played, as with the others.
      * 16 exploration cards. Star Charts stay in front of you (they can be
        traded in a deal); purge 2 of them as an action to draw a new
        system and put it at the edge of the board. Council Preserve (5
        more votes), Arcane Citadel (an infantry each time you exhaust it,
        +1 in ground combat there) and Orbital Foundries (Production 2)
        attach to planets. Dark Visions, Folded Space, Suspicious Wreckage,
        Hidden Laboratory and the others resolve at once.
      * 7 relics: Accretion Engine, Azdel's Key (choose 1 of 3 new systems
        for the edge of the board), E6-G0 Network (2 more action cards, and
        one more whenever you exhaust it - from your action menu, without
        using your action), Eye of Vogul (2 ships count as next to the
        system you activate), Starfall Array, Forgotten Throne (a relic, or
        score a secret objective you meet now) and Twilight Mirror (an
        extra action at the start of the agenda phase).
    The bots play all of it: when to play each card, where to put a new
    system, which tile to keep, which ships to bring with the Eye of Vogul.
  - Fixed: Lucky Shot sometimes destroyed nothing (or the wrong ship) when
    the system was one of the odd-numbered ones (new games; saved games
    play on as they were).

NEW IN 0.32.1
  - Dark Pact (Empyrean's note) is now played as an ACTION too (Component
    Actions: "Play Dark Pact"; new games). Bots buy it from the Empyrean
    when they can trade with them, play it, and then send the Empyrean full
    loads of commodities for the extra trade good each; the Empyrean sells
    it cheaply and asks its holders for those loads.
  - Modules: Thunder's Edge now sits right under the base game.
  - Voidfall runs smoother: after a zoom the tiles are rebuilt a few at a
    time (they used to all rebuild in one frame, a visible hitch), moving
    layers and planets are only redrawn when they have actually moved, and
    the copy to the screen is faster.
  - Less screen tearing: the picture now waits for the screen - the Steam
    Deck uses vsync, Windows waits for the desktop's compositor, and the
    Miyoo draws into a hidden page and then shows it (if its screen driver
    doesn't support that, it carries on as before).
  - Fixed: in the game menu, moving the mouse over a faction on the
    Negotiations web took you out of the menu list. Now only a click does;
    once the web has the focus, pointing picks a faction and a click makes
    the offer.

NEW IN 0.32.0
  - Voidfall, a third tileset (title screen: Tilesets, left / right go
    round Simplistic, Retrowave and Voidfall). Painted in the colours of the
    Voidfall box art and drawn at your screen's full resolution, not in
    pixels: nebulae that drift, stars that twinkle, light sweeping over each
    tile's fine lattice, planets turning with lights and glowing cracks on
    their night side, spinning wormholes, a supernova's turning corona, a
    gravity rift's spiral, asteroids sliding past, glowing hyperlanes. The
    Vuil'raith home has pale tentacles wrapped round Acheron in a crimson
    storm, with red lightning. Battles and units look as in Simplistic.
  - Trade Convoys (Hacan's note) is now played as an ACTION (Component
    Actions: "Play Trade Convoys") instead of being placed face up as soon
    as you get it (new games). Bots buy it from the Hacan when there are
    players out of their reach worth trading with, and play it on a quiet
    turn; the Hacan sells it.
  - Campaigns: Twilight's Fall has its picture. Every campaign is greyed
    out until it can be played.
  - Fixed: the rolling stars behind Credits and New Game disappeared once
    the computer had been on for a while (the game's clock counts from when
    the computer started). Some battle animations were also jerky then.

NEW IN 0.31.0
  - Modules (title screen): tick what goes into your next new game. The
    base game and Prophecy of Kings are always in. Ready now: "Codex
    updates (Omega cards)" (on by default). Uncharted Space, Thunder's Edge
    and Discordant Stars are listed and arrive in coming updates. A game
    keeps the modules it started with (older saves have none).
  - Codex Omega cards (with the Codex module): War Funding (reroll all of
    your opponent's dice and your misses), Stymie (works against any
    player moving in), Yin Spinner (up to 2 infantry, anywhere you have
    planets or ships), Magen Defense Grid (infantry with your structures
    when their system is activated; a free hit when a ground combat starts
    there), Iconoclast (no anti-fighter barrage against the Naalu where it
    stands), Brother Milor (fighters or infantry after any unit is lost in
    a combat), Brother Omar (an infantry goes back to ignore the
    prerequisites of a technology another player owns), Z'eu (an extra
    tactical action without a command token, for you or another player),
    Xxekir Grom (once unlocked, your planets pay resources and influence
    together). Their cards show the Omega wording during such a game. The
    bots use all of them.

NEW IN 0.30.0
  - Music: the title plays "The Council Keleres" (Embers of the
    Imperium). Starting a game, it fades out with the 1s and 0s, and at
    GAME START one of the two game tracks begins at random - "Action" or
    "Infiltration" - then they follow each other. Each track remembers
    where it stopped.
  - Fixed: your drawn action cards and public objectives scored were meant
    to open large (0.29.0) but were skipped and the game carried on. They
    now wait for A.
  - Fixed: questions answered on the map during a battle (Skilled Retreat:
    "pick a system") now put the battle away so you can see the map.
  - Moving into a system, your ships can pick up infantry / mechs from
    that system's own planets and land them on another planet there.
  - Negotiations: the promissory note or action card you highlight is shown
    in full on the right.
  - Your Cards: a Discards window (the action card discard pile), and the
    window titles at the top can be clicked.
  - Pass asks "are you sure" first.
  - AI Development Algorithm: when you research a unit upgrade, you can use
    it instead of exhausting a specialty planet (new games).
  - X-1 debts and loans are paid back in the agenda phase instead of the
    status phase (new games).
  - Bots: Political Censure goes to the player they dislike most (never to
    someone one point from winning); bots sitting on a pile of trade goods
    now turn them into command tokens with Leadership.
  - Assault Cannon: when the other side's fires first and leaves yours
    short of 3 ships, the feed says why yours didn't fire.
  - Trade Convoys (Hacan's note) works the moment you receive it - the feed
    now says so.
  - Campaigns: Eve of the Fall, Fated Expedition and Trade Wars each show
    their backdrop, fading into the next as you move; Twilight's Fall is
    listed (not available yet). None are playable yet.
  - Credits: darker, with a starscape rolling by and ships in hyperspace.
  - Retrowave: the New Game screen has its own backdrop (a bleeding tear,
    a tentacle, a distant cruiser); the Fracture's empty systems are warp
    storms; the Vuil'raith home is redone after your picture.
  - If the game crashes, ti4.log now ends with what it was doing, and the
    log of the run before is kept (ti4.prev.log) - "Make a bug report"
    copies both.

NEW IN 0.29.1
  - The 34 Discordant Stars faction emblems in the faction picker are
    redone from the Discordant Stars tech card backs: clean, sharp and
    upright (the card backs print them a quarter turn sideways). The 5
    Thunder's Edge emblems are unchanged for now.

NEW IN 0.29.0
  - Your new action cards open large so you can read them (only on your
    own screen), and so does every new public objective when it is
    revealed. MENU > Cards: "timed" shows them without waiting.
  - Questions about using a leader (agent, commander, hero) show that
    leader's card beside the question, so you can read it before you
    answer.
  - Construction: B no longer quietly skips the second structure - it goes
    back a step instead (choose "Nothing" if you really want none).
  - Trade: players the Trade card already refreshed (X-1 trades included)
    aren't offered the secondary again - in the rules they have used it
    (new games).
  - The Nekro: "prediction right, but nobody voted that way" is now said
    in the feed (the speaker breaking a tie doesn't vote, so there is no
    technology to take); the Warfare Rider's dreadnought placement shows in
    the feed too. Valefar Assimilator X / Y show as red tokens on the
    copied technology cards (the Nekro's and the owner's).
  - A card or combat result waiting for A that wasn't on screen (the game
    looked stuck until you pressed A) now carries on by itself.
  - Backing out of a screen opened from the game menu returns to the game
    menu.
  - Thunder's Edge and Discordant Stars emblems in the faction picker are
    now clean emblems (no round background), like the other factions.
  - Windows / Steam Deck: see their README (mouse wheel in more lists,
    Space confirms every editor, clicking deal buttons, key names).

NEW IN 0.28.4
  - Fixed: choosing a faction in the faction picker with the mouse gave it
    to the seat under the pointer (e.g. seat 2) instead of yours.

NEW IN 0.28.3
  - The title screen shows the music playing at the top right.

NEW IN 0.28.2
  - The faction picker: in New game > Factions & seats, A on a seat's
    faction opens a screen with every faction's emblem and name; the one
    you point at shows a line about how it plays. A takes it, B goes back,
    L1/R1 jump a page; with the mouse, point and click (the wheel scrolls).
    Random and the four Keleres choices are there too; factions another
    seat has are dimmed. Below them, greyed out as "coming soon": the five
    Thunder's Edge factions and the 34 Discordant Stars factions (fan-made),
    with their emblems taken from your faction label sheet.
  - Windows / Steam Deck: the mouse wheel now scrolls the list on the right
    (choosing a strategy card, and every other list there) instead of doing
    nothing.

NEW IN 0.28.1
  - Starting a game: no more fade to black - the 1s and 0s flood straight
    over the New Game screen, and the music keeps playing all the way
    through.
  - Retrowave: the Fracture and Thunder's Edge are drawn in the pixel style
    too. The Fracture: red-washed pixel space, Cocytus, Styx and Lethe /
    Phlegethon as lit pixel planets, black-hole rifts with pink lightning
    and pink spinning egress vortexes at both ends. Thunder's Edge (its expedition
    side, still face down): a grey giant planet under perpetual storms,
    mostly hidden in turning clouds, on misty grey space crackling with
    electricity. The planet itself will be shown uncovered once Thunder's
    Edge is really in play.

NEW IN 0.28.0
  - The game is now called Fallen Imperium. The app folder and files keep
    their old names (TwilightImperium), so this version installs over the
    old one and your save carries on.
  - Title screen: Campaigns (codex and fan-made scenarios - Eve of the
    Fall, Fated Expedition, Trade Wars, greyed out: coming soon) and
    Modules (expansions and add-ons - coming soon); the stars drift
    slowly across the background; the music playing is shown at the
    top right; the black hole in the top-left corner is "Credits" (for
    the mouse on Windows / Steam Deck).
  - The music file is now "Action - Twilight Symposium.mp3" (Michael
    Keane). An old music.mp3 is still played if the new file is missing.
  - Starting a game: a flood of blue 1s and 0s pours in from both sides,
    the game comes through and "GAME START!" appears with its own sound.
  - Research: instead of a list, the technologies you can research are
    shown as cards. A opens a card with its full text, A again researches
    it (B goes back to the cards; X = don't research, when that is allowed).
  - Leaders: when an agent or hero is used, its card opens large with its
    text, like action cards (A to go on; MENU > Cards: timed = no waiting).
  - Public objectives scored now open large too, like secret ones.
  - Minister of Peace: "No, and don't ask again this round", like Law's
    Order.
  - The negotiations web shows the speaker token under the speaker.
  - Galaxy setup: a soft thud as each tile is laid.
  - Ground combat: the fallen stay on the field with their blood until the
    fight is over; mechs, PDS and space docks stand on the ground.
  - Retrowave: units on the large tile view are drawn with finer pixels and
    a dark rim, and ships in battles have a dark rim too, so they stand out
    from the art.
  - The Fracture: the egress points are now at both ends of the chain.
  - Windows / Steam Deck: see their README (mouse on the objectives board
    and the negotiations web, Space moves ships, Options > Control layout
    and Make a bug report, the camera no longer jumps when the mouse is over
    the side panel or the log).

NEW IN 0.27.0
  - Sound: "tech" blips when you confirm (A) and go back (B), and every
    weapon in the battles has its own sound, as if heard from across the
    room - fighters' little lasers, destroyers' flak, cruisers' railguns,
    carriers' missiles, flagships' rockets, torpedoes and gold beam,
    dreadnoughts' red bolts and big laser, war suns charging up and firing,
    PDS plasma, slug rifles and laser carbines on the ground, mech
    gatlings, and explosions. All made by the game itself.
  - Music: your placeholder track plays in the background and carries on
    where it stopped last time.
  - Volumes: Options on the title screen (Music, Sounds: 0-10, 0 = off),
    and Music / Sounds in the game menu (MENU).
  - The Saar build more floating factories and move them along with their
    fleets to build where the fighting and the free planets are (the
    "Saarball") - before, they built a PDS every time and never moved
    their only factory.
  - A Competitive computer player whose personality is left on Random is
    never a Rusher or Chaotic (you can still choose them for it).
  - The Fracture (Thunder's Edge placeholder) is now a red chain of seven
    systems bent round a corner of the board, as in the Thunder's Edge
    setup picture: Cocytus, an egress, an empty system, Styx at the bend,
    an empty system, an egress, Lethe / Phlegethon.
  - The title screen says "Stage 7: Polish - Pre-Beta" and has a new
    Options item.
  - Windows and Steam Deck versions: a sharp picture at the screen's own
    resolution, mouse and keyboard controls (WASD camera, pointing, right
    drag, smooth zoom; Esc = menu, Backspace = back, Tab = map) and
    controllers - see their own README.

NEW IN 0.26.0
  - Tilesets: on the title screen, under New game, "Tilesets" switches
    between Simplistic (the drawn shapes the game has had so far - still
    the default) and Retrowave (new: animated pixel art). Left/Right or A
    changes it, small sample tiles beside the menu show the look, and the
    choice is remembered for the next start.
  - Retrowave: every system tile is pixel art - twinkling starfields with
    faint nebula, drifting nebulae, a pulsing supernova, tumbling asteroid
    fields, a gravity rift pulling in debris, swirling wormholes, the ion
    storm, the Creuss gate, Mallice's warp and neon hyperlanes. Every planet
    is a small turning globe lit from one side with its own surface:
    oceans, green and jungle worlds, deserts, rust and lava worlds, ice, gas
    giants, toxic worlds, steel worlds with lights on the night side, and
    Mecatol Rex as a golden ruined city. Exhausted planets turn darker; the
    backgrounds stay dark so units, tokens and labels stand out.
  - The large tile view (A on a tile) shows the same art enlarged in whole
    pixel steps, and the units there are drawn in chunky pixels to match.
  - Space and ground battles get a chunkier pixel look in Retrowave (drawn
    at a lower resolution, enlarged, colours snapped to the Retrowave
    palette). Simplistic battles look as before.
  - The in-game MENU is reordered: under Resume come Negotiations,
    Objectives, Laws, Your cards, Faction sheet, Units, Technology, Planets
    and Players; the rest of the menu is unchanged.

NEW IN 0.25.0
  - Smarter computer players underneath their personalities: every bot
    now does what good players do whatever their style - takes the
    planets in its own slice first and leaves a neighbour's slice alone
    while its own is still open, races for the systems halfway between
    two homes (or offers to split them: "you stay out of this one, I stay
    out of that one"), moves its ships out before it builds at home so
    nothing gets stuck, lets carriers pick up infantry on their way past
    home, and only the bot that can actually land on Mecatol Rex holds
    back 6 influence for the custodians - the others spend theirs.
    Personalities, the faction plans and betrayals work as before on top.
    In test games bots with this beat bots without it about 55 to 45.
  - Betrayals: below Competitive a bot now acts on its betrayal at once -
    a Betrayer or Warlord eagerly, a Peacekeeper or Turtler half-heartedly.
    A Competitive bot waits for a moment that doesn't hurt its own
    economy (its slice taken, a tactical action to spare, home safe,
    resources to rebuild) and won't gamble a fight on it.
  - Fixed: with the Fleet Regulations law in play a computer player could
    get stuck arranging its command tokens.

NEW IN 0.24.0
  - Mecatol Rex planetfall: when anyone takes the custodians token, a band
    of light falls onto Mecatol City and "The Council Has Been Summoned!"
    appears (A to continue).
  - Mallice sits away from the homes, so every player's info tiles wrap
    round their home. In the large tile view it is now an animated warp.
  - Thunder's Edge placeholders beside the board: the Fracture (seven
    animated systems) and the Thunder's Edge tile, expedition side up.
    No rules yet - look at them with the cursor, A opens them large.
  - Fixed: after a Political Secret a player couldn't play action cards
    for the rest of the round; Psychoarchaeology could hide a technology
    you could research.

NEW IN 0.23.0
  - Ground combat is now a show too, on the planet's surface: ruined
    cities on cultural planets, refineries and glowing plants on
    industrial ones, a sandstorm desert, a volcanic waste with lava
    geysers or a tundra in a blizzard on hazardous ones, golden ruins on
    Mecatol Rex, green fields with purple trees on home worlds.
  - Every infantry is a squad of six soldiers firing bullets and lasers;
    when it is destroyed its men fall one by one. Mechs stride about with
    gatling lasers; PDS and space docks tower in the corners. The
    invaders come from the top, the defenders from the bottom.
  - The same dice, START to skip, and A to continue at the end.

NEW IN 0.22.0
  - Space combat is now a show on the system's tile: the two fleets fly
    in from the left and right and fight - fighters darting about,
    carriers hanging back with missiles, cruisers in rhythm with
    railguns, dreadnoughts stopping for barrages, destroyers dashing in
    with flak, flagships holding their ground, war suns looming in the
    background like moons with rainbow beams. Hits smoke, wrecks break
    apart and stay; a war sun goes like the first Death Star. The
    backdrop is the tile: a planet's horizon, the planets, a red giant, a
    black hole, the Nexus. PDS fire up from the planets.
  - Health bars and faction badges under the ships, the flagship's name.
  - New dice: black-grey ten-sided dice with the roller's emblem; they
    tumble for about a second, hits turn green, then they fade - and only
    then do the ships blow up.
  - START skips the rest of a combat. When it is over the screen waits
    for A (MENU > Cards: every combat, only yours, or timed).
  - (The animation is only for show: the dice decide everything, as before.)

NEW IN 0.21.1
  - Every action card and agenda was checked against its card text.
    Fixed:
      Minister of Peace: computer players no longer throw it away on the
        first activation they see - they keep it for when they're attacked
        (or to stop a player about to win).
      Hack Election now really makes you vote last.
      Articles of War ("For") now takes the mechs' abilities away (only
        Sustain Damage is left).
      Publicize Weapon Schematics ("For") now lets everyone skip the war
        sun prerequisites once someone owns one.
      Unstable Planet no longer destroys your own infantry.
      Terraformed planets count as all three traits for the cards that
        look at traits.
      Reactor Meltdown can hit a floating factory; Decoy Operation and
        Refit Troops can use ground forces in space; Harness Energy counts
        as refilling commodities (Minister of Commerce).
      Wormhole Research: stranded ground forces are removed; you choose
        the pool on "Against". Search Warrant shows the holder's secrets.
      Computer players only Sabotage cards that would hurt them.
      I.I.H.Q. Modernization is no longer offered as a technology.
  - The war sun stands upright in the tile view.

NEW IN 0.21.0
  - A 25th faction: the Council Keleres, in the Thunder's Edge version you
    chose (without I.I.H.Q. Modernization, which is a breakthrough there).
      The Tribunii: they take the home system of the Mentak, the Xxcha or
        the Argent Flight (one not in the game) and the hero that goes
        with it. In Factions & seats pick "Keleres (Mentak home)", "(Xxcha
        home)", "(Argent home)" or "(random home)". They start with 2
        technologies of their choice from those the other players start
        with.
      Council Patronage: at the start of every strategy phase they refill
        their commodities and gain 1 trade good.
      Law's Order: at the start of any player's turn they may pay 1 trade
        good or commodity to blank every law for that turn. (Playing them,
        you're asked while a law is in play; "No, and don't ask again this
        round" keeps it quiet.)
      Executive Order (technology): draw the top or bottom agenda and have
        it voted on right away with you as the speaker - your trade goods
        and resources count as votes.
      Agency Supply Network (technology): after one Production, produce
        once more in another system.
      Artemiris (flagship): others pay 2 influence to activate its system.
      Omniopiares (mech): others pay 1 influence to land on its planet.
      Leaders: Xander Alexin Victori III (commodities as trade goods for a
        payment), Suffi An (another action after a component action), and
        one of Harka Leeds / Odlynn Myrr / Kuuasi Aun Jalatai.
      Keleres Rider (promissory note): skip your vote, predict the outcome,
        and if you're right draw an action card and gain 2 trade goods.
  - Computer players can play the Keleres too (it can also be dealt as a
    random faction), with a Strategy Core entry from your guide and two
    new faction traits: "Internal Affairs" (hunts promise breakers and
    aggressors) and "Gavel of the Council" (blanks laws, votes hard, holds
    Mecatol Rex's neighbourhood).
  - Games saved in 0.20.1 and earlier can be continued (they never deal the
    Keleres at random).

NEW IN 0.20.1
  - The units in the tile view and in space combat on the tile are now the
    pictures from your Neutral Unit Reference card, painted in each
    player's colour (light and dark parts kept); ships face their enemy.
  - Infantry, mechs, PDS and space docks stand on their planet in the tile
    view (with the count at their feet), so everything under the planets
    is in space.

NEW IN 0.20.0
  - The side panel on the right is see-through: the map carries on under
    it (and under the message feed), so you see more of the galaxy. Its
    text has a dark outline so it stays readable over the map.
  - Tile view: in the map view (R2 - now also while the computer players
    act) press A on a system and it opens large in the middle of the
    screen: planets with resources / influence, trait, technology
    specialty, legendary mark, attachments and exhausted state; anomalies
    and wormholes; every ship drawn on its own; infantry, mechs, PDS and
    fighters as one picture each with the number (x4); space docks,
    command tokens and other tokens. D-pad: the next tile; B: back to the
    map.
  - Space combat on the tile: a space combat now plays out on that large
    tile in the middle of the map - attacker's ships on the left, the
    defender's on the right, shots, the dice and hits under each side,
    ships exploding as they're destroyed, then the result. The side panel
    still has the details.
  - Faction info tiles: three joined tiles beside each home system, on
    the far side from Mecatol Rex:
      top:    command tokens (tactic / fleet / strategy)
      middle: the faction, its victory points, its strategy cards and how
              many secret objectives it holds (a card with a number)
      bottom: trade goods, commodities and action cards
    Zoom in for the full picture, zoom out for a short version. Move the
    cursor onto them (D-pad from that home) and the side panel sums the
    faction up; A opens its faction sheet, and X there switches to a second
    page: secret objectives (yours in full, scored ones in full, the
    others' unscored ones only as a count), public objectives scored and
    technology by colour. MENU > Info tiles turns them off and on.
    A fourth tile beside them, the play area, shows the cards that player
    has in play; the cursor stops on it too, and A (or a click) opens the
    cards large with their full text.
  - Games saved in 0.19.0 and earlier can be continued.

NEW IN 0.19.0
  - New game > "Factions & seats" (A): a table with every seat. For each
    seat choose who plays it (you, another person at the same device, or
    the computer), its faction (or Random - a faction can only be taken
    once), its colour (or Auto), and for computer players their difficulty
    (Competitive by default) and personality (or Random). D-pad: move
    between seats and columns; A: next choice, Y: previous, X: back to
    Random / Auto; B: done. With nobody at the device you watch the
    computer play every seat. The old "Your faction / colour / Difficulty /
    Your seat / Personalities" rows are all in there now.
  - Hot-seat: with more than one person, the game shows "Pass to <faction>"
    before each of their decisions and covers the screen until they press
    A, so cards and secrets stay private.
  - B is now Back and Undo in one: it backs out of the question in front of
    you (clear, skip, "No", back to the list); when there's nothing left to
    back out of it takes back your last step ("Went back"). SELECT always
    opens the players overview.
  - Kingslay: when a player has held Mecatol Rex for more than 5 of their
    turns, the computer player with the most units on the board gets the
    betrayal objective "Kingslay" - take Mecatol Rex from them - with a
    banner for everyone to see. No more sitting on the throne unopposed.
  - Negotiations (the faction web): each faction's strategy cards for the
    round are shown above its circle - the card's shape, colour and
    number; played ones are dimmed.
  - Legendary planets carry the legendary icon on the map.
  - Games saved in 0.18.0 and earlier can be continued (without Kingslay).

NEW IN 0.18.0
  - Computer players now have a Strategy Core next to their personality:
    how their faction is best played, from your strategy guide. It suggests
    and the personality mostly follows - but now and then it goes its own
    way, like a person would (a Chaotic more often, Competitive bots rarely).
    What the core brings:
      - Round 1 strategy cards: each faction's priorities from the guide
        (the Hacan go for Trade, the Xxcha for Diplomacy, the L1Z1X for
        Warfare...) and the cards to leave early (Trade for most factions
        with few commodities); this fades out in round 2.
      - Technology paths: the faction's core path first (e.g. Muaat:
        Prototype War Sun II, Gravity Drive, Magmus Reactor, Fleet
        Logistics), then the military path for Warlords, Betrayers,
        Opportunists and Rushers, or the control / economy path for the
        others. Generic upgrades become the faction's own (the L1Z1X's
        Super-Dreadnought II, Sardakk's Exotrireme II). When a step needs
        prerequisites they work toward that colour first.
      - Technology that answers the neighbours: X-89 Bacterial Weapon when
        big infantry stacks sit next door, Destroyer II against fighter
        swarms, Antimass Deflectors against PDS walls, Assault Cannon and
        Duranium Armor against dreadnought / war sun fleets, PDS II and
        Magen Defense Grid when a fleet is at the door.
      - Units and style: the units each faction is built around (L1Z1X,
        Sardakk and Letnev dreadnoughts, Mentak cruisers, Argent destroyers,
        Naalu fighters, Arborec infantry and mechs...), how aggressive it is,
        how much it trades (the Hacan most) and whether it backs deals with
        threats.
      - War suns: Muaat builds them now (about 1-2 a game in tests, instead
        of rarely), and bots on the military path research War Sun and
        build one when they can afford it.
    Breakthroughs and codex material are left out, as you asked; the table
    has room for Keleres and Thunder's Edge later.
  - Games saved in 0.17.0 and earlier can be continued.

NEW IN 0.17.0
  - X-1 trades, the way the community plays them (your Trading doc). When
    you play Trade (from round 2) you pick who gets an offer:
      "X-1" (players you may trade with now): they refresh for free, then
        send you their X new commodities and you pay them X-1 trade goods
        back. They end up with X-1 trade goods, you with 1 more for each
        player. It isn't binding: after the refresh they may keep the
        commodities - that breaks their word (red line, and bots remember).
      "Buy their Trade Agreement" (binding): you pay X-1 trade goods for
        their Trade Agreement first; their refresh then sends you the
        commodities by itself and the note goes back to them.
      "Refresh for 1 owed" (players you can't trade with now - the "debt
        meta"): they refresh and owe you 1 trade good, paid at the start of
        the status phase like a loan.
    When a computer player offers you one: Accept, "Pay 1 trade good now"
    (keep all your commodities) or Decline; after an X-1 refresh you choose
    "Send them" (the deal) or "Keep them".
    Computer players give credit only to players whose word holds, buy the
    Trade Agreement from players who broke a promise, decline when the deal
    would put the Trade holder within reach of a 2-point spend objective or
    of winning, keep a trade good back to pay what they owe, and late in the
    game some cut the holder out.
  - Computer players no longer play Construction on their first turn just to
    put a PDS at home: they expand and score first and build once a planet
    outside home can take it (or an objective needs it).
  - Computer players take Warfare much more often from the middle of the
    game (a fleet next to enemies, Mecatol Rex held by someone else nearby,
    enemies at their door, a big dock to produce at twice).
  - Fixed: Swindlers, Rushers, Turtlers and other personalities that guard
    their home kept their starting carrier at home whenever any ship was 2
    systems away, so they didn't take the planets around their home (in your
    game the Arborec built at home and passed in round 1). Carriers now go
    out unless an enemy is right next door. The Rusher takes the planets
    around home in round 1 and starts its Mecatol Rex rush in round 2, and
    likes cruisers and Gravity Drive (fast enough to reach Mecatol Rex).
  - Checked, no bug found: Mentak's Pillage (computer Mentak players pillage
    about 11 times a game in tests - it needs a neighbour with 3 or more
    trade goods right after they gain some or trade) and the Creuss command
    tokens (every token gain in tests came from Leadership, Warfare, Rally,
    Counterstroke, Summit, Fleet Regulations, Armed Forces Standardization or
    Volatile Fuel Source - none from a Creuss ability). If your tester sees
    it again, the savegame.ti4 from that moment lets me find it.
  - Games saved in 0.16.0 and earlier can be continued (they keep the old
    X-1 trades).

NEW IN 0.16.0
  - Cards shown large: whenever anyone plays an action card, scores a
    secret objective, uses or purges a relic, or uses a component action
    (a technology, relic fragments, the Enigmatic Device, a faction's
    component action), the card opens in the middle of the screen with
    what it does and who used it, and waits until you press A.
  - Agendas: each agenda opens large when it is revealed, and after the
    vote a ruling card shows what passed (For / Against / who or what was
    elected) and what it does - also until you press A.
  - MENU > "Cards" decides what waits for A: "wait for A" (every card, the
    default), "yours wait for A" (the others show for a few seconds) or
    "timed" (nothing waits).
    Agendas and rulings wait unless it is set to timed. At the "Instant"
    AI speed nothing waits.
  - The Wormhole Nexus sits on a swirling purple warp (faster and brighter
    once the nexus is active).
  - Games saved in 0.15.0 and earlier can be continued.

NEW IN 0.15.0
  - Galaxy setup: the players build the galaxy, as in the rulebook. Everyone
    is dealt 3 blue and 2 red system tiles; starting with the speaker and
    going clockwise, each places one tile in the ring around Mecatol Rex
    being built, the last player places two in a row and the order snakes
    back. Each ring is finished before the next; anomalies may not touch,
    nor systems with the same wormhole, unless there is no other way.
    Your turn: choose a tile along the bottom (LEFT / RIGHT), press A, move
    between the marked spaces with the D-pad (X: next space) - the tile is
    shown there - and A again: "Place the tile here?" (A yes, B no). The
    panel on the right explains the tile. L1 / R1 zoom.
    Computer players keep good planets (legendary ones above all) next to
    their home and send asteroid fields, gravity rifts, supernovas, empty
    space and wormholes away from it, toward their rivals and onto their
    road to Mecatol Rex. Exceptions: factions starting with Antimass
    Deflectors don't mind asteroid fields, the Embers of Muaat like
    supernovas, the Empyrean like nebulas, the Creuss like wormholes, and
    defensive personalities don't mind a nebula next door. How hard each
    one works at hurting the others depends on its personality.
    New game > "Galaxy": Draft (new) or Random (the balanced random map).
  - Wireframes on the cards: unit upgrade technologies and the Units screen
    show each unit's outline from the board game's unit cards (your
    template). The other technologies have wireframe drawings of my own of
    what each technology might look like.
  - Round 1 trade (your RULES-CHECK answer): when you play Trade in round 1
    you choose who refills, as on the printed card. The free refills for
    everyone happen when a computer player plays it.
  - Games saved in 0.14.x and 0.13.0 can be continued (they keep the random
    map they were started with).

NEW IN 0.14.1
  - Fixed: on the Objectives screen (X) you can now move onto your secret
    objectives (held and scored) and read them: D-pad right past the last
    public objective. A no longer closes the screen (B does).
  - Games saved in 0.14.0 and 0.13.0 can be continued.

NEW IN 0.14.0
  - Round 1 trade (house rule, on by default - New game > "Round 1 trade"):
    when the Trade card is played in round 1, everyone else refills their
    commodities for free, so everybody starts even and can trade at once.
  - X-1 trades (from round 2): when you play Trade you can offer an X-1
    trade to the players you may trade with: they refill for free and send
    you all their new commodities but one (those become your trade goods).
    You can still give free refills to anyone after that. When a computer
    player offers you an X-1 trade you choose Accept or Decline.
  - Computer players trade commodities like people do: they swap them with
    their neighbours, sell spare commodities for trade goods (about 3 for 2)
    and buy yours the same way, use the Trade card's secondary when they have
    a partner to trade with, and offer X-1 trades depending on their
    personality and how they feel about you (they won't feed the leader).
  - Computer players build their economy early: in rounds 1-3 they go for
    the planets next to their home first and grow their territory outward in
    one piece, alongside their objectives. A home fleet without warships
    (Muaat's war sun) no longer stays home in round 1, and Construction's
    token is no longer placed at home when that would lock it for the round.
  - Fixed: a rare crash when the L1Z1X hero could gather only one ship.
  - Games saved in 0.13.0 can be continued (with the old Trade card rules).

NEW IN 0.13.0
  - Faction borders on the map: each player's territory is outlined with a
    bright edge in a lighter tone of their colour and a soft glow inside,
    like the borders in Stellaris. A system belongs to the player who
    controls most of its planets; an empty system belongs to you when 3 or
    more of the systems around it are yours and nobody else's touch it.
    Borders grow and shrink as planets change hands. Turn them off in the
    MENU ("Borders: On/Off").
  - Command tokens have the board game's shape (a triangle with clipped
    corners) with your faction's symbol: on the map, on the faction sheet,
    on the "tactical action" banner and when you arrange your tokens. Fleet
    pool tokens show the ship side, as on the table.
  - Games saved in 0.12.1 can be continued.

NEW IN 0.12.1
  - Fixed: Floating Factories (Clan of Saar) can move. They move and carry
    units as if they were ships: move 1 (Floating Factory II: 2), capacity
    4 (5), and they appear in the move screen as "Floating factories".
  - BETRAYAL! When a computer player turns on someone, a banner shows who
    was offended, by whom, and what it is plotting (waits for A).
  - New difficulty: Competitive (New game > Difficulty). The sharpest
    computer players: they expand before they build at home, keep loaded
    carriers out of gravity rifts, use their command tokens, finish
    objectives that are nearly done, go for Mecatol Rex and Imperial, draw
    more secret objectives and think a move ahead about objectives. Their
    personalities still show in deals, grudges and betrayals, but much less
    in how they play the board. Hard computer players also stopped wasting
    turns (activating a system and then building nothing) and grow their
    fleet pool for Raise a Fleet.
  - Card designs drawn by the game: objective cards (orange stage I, blue
    stage II, red secret, face down until revealed), technology cards,
    strategy cards, control tokens, exploration card backs, and each
    faction's label on the "turn begins / turn ends" banners.
  - The Objectives screen (X) is now a card board: stage I and stage II
    rows, your secrets held and scored, and the chosen card in full below
    (D-pad to choose a card).
  - Control tokens: on your planet cards, next to the owner in the side
    panel, and on the map (two closest zooms) on planets held without units.
  - Choosing a strategy card shows the highlighted card and both its
    abilities on the right. An exploration card shows its deck's back first
    and flips over.
  - Games saved in 0.12.0 can usually be continued.

NEW IN 0.12.0
  - Every computer player now has a personality: one of 10 archetypes
    (Politician, Peacekeeper, Warlord, Betrayer, Swindler, Merchant,
    Opportunist, Rusher, Turtler, Chaotic), a hidden evolution path, one
    hidden generic trait and one hidden trait of its faction. They change
    how it fights, expands, trades, keeps (or breaks) promises and votes.
    See PERSONALITIES below.
  - Each bot keeps a hidden grudge (the B-Factor) toward every other
    player. Grudges can turn into betrayals: a bot may attack you, shake
    you down, vote you down, refuse to deal with you or break its word.
  - End of round 3: "Our Enemies' Ambitions have been Revealed!" - every
    bot's archetype is shown (waits for A). From then on the faction web
    and the Players screen show the archetypes, and the web shows how each
    bot feels about you: Friendly, Wary or Hostile.
  - New game > Personalities: choose each opponent's archetype, or leave
    them random.
  - Before a vote, the faction web shows how many votes each player has,
    and a new offer starts as "vote for the outcome you want".
  - Still the same pace: in test games on Hard a player reaches 10 points
    by round 8 in about 80% of 6-player games, as in 0.11.

NEW IN 0.11.0
  - Negotiations: deals with the computer players (trade goods,
    commodities, promissory notes, relic fragments, promises, threats),
    the faction web in MENU, deal announcements, the trade-based faction
    abilities, vote and promise reminders.

NEW IN 0.10.0
  - Icons from your files across the screens; much stronger computer
    players; Difficulty (Easy / Normal / Hard / Competitive since 0.12.1) and watching an all-computer
    game (New game > Your seat > Computer).

INSTALL
  Windows: unzip the folder anywhere and start TwilightImperium.exe (see
  README.txt next to it). Steam Deck / Linux: unpack the folder and start
  TwilightImperium.sh (README.txt there says how to add it to Steam).
  Miyoo Mini Plus (OnionOS): copy the "TwilightImperium" folder into the
  "App" folder on the SD card, over the old one (your saves are kept in that
  folder - don't delete it first). Open Apps > Twilight Imperium.

STARTING A GAME
  New game has five rows; A (or a click) on a row opens its window:
  - Players: 3-8 players, with an example map for that count. Tick or
    untick Hyperlanes (off = the printed board without hyperlanes).
  - Factions & seats: for every seat, who plays it (you, another person at
    the same device, or the computer), its faction (or random) and colour
    (16 of them; "Auto" gives one of the classic eight), and for computer
    seats the difficulty and personality. Confirm at the bottom.
  - Victory points: 10 or 14.
  - Galaxy: Draft (everyone places tiles in turn), Random, or Seed (a
    number that always makes the same map - type it on a keyboard).
    "Fair slices" evens out the slices or the draft hands; untick it for an
    unbalanced galaxy. The window shows the map and what each seat's slice
    holds.
  - Game options: Mecatol Rex (contested / calm), Round 1 trade (as
    printed / free refills) and how fast the computer players act.
  Your home system is at the bottom of the map (with 3 or 4 players, where
  there's no single bottom spot: the lower right one).
  The game saves itself constantly - choose "Continue game" on the title
  screen to pick up where you left off.

WATCHING THE COMPUTER PLAYERS
  Each thing a computer player does is shown for a moment before the next:
  - "Sol's turn" / "Sol ends turn" / "Sol passes" / "Round 3 ends" banners.
  - Lower right: the strategy card being taken or played (flashing), or a
    command token for a tactical action.
  - The activated system flashes in the player's colour - bright RED and
    blinking when enemy forces are there (a fight is coming). The ships
    moving in fly there along their route (0.91.7).
  - Combat panel on the right: both sides' units, every dice roll (green =
    hit) and who wins.
  - Top bar: whose turn it is and who plays next.
  - Action cards played by anyone appear in the lower right (red card).
  - Exploration cards (blue cultural, red hazardous, green industrial,
    purple frontier) and relics (gold) open in the middle of the map with
    their full text and wait until you press A. To have them show briefly
    instead (like action cards), change MENU > "Cards": wait for A /
    yours wait for A (only your own cards stop the game) / timed.
  - During the agenda phase the right-hand panel shows the agenda, what
    For / Against (or the election) does, and the votes as they come in.
  Hold A to fast-forward. Change the pace in MENU > AI speed
  (Slow / Normal / Fast / Instant).

CONTROLS
  D-pad        move the map cursor / move through a list
  A            choose / confirm. Hold A while the computer plays to speed up.
  B            back or clear - and when there is nothing left to back out
               of in the question, go back one step (undo, see below). B
               never answers a question: "No" / "Skip" are chosen with A
  START        confirm in editors (moving, producing, paying, hits, tokens)
  SELECT       players overview
  R2           the map view (R2 again to return); A there opens the tile
               under the cursor, a faction's sheet on its info tiles, or
               the cards on a play-area tile
  L2           side panel: system details or players
  Y            in editors: fill in a suggestion; on map choices: list view;
               otherwise: game log
  X            on map choices: jump to the next system you can pick;
               otherwise: objectives
  L1 / R1      zoom the map (in lists and cards: switch page / list)
  MENU         the faction web (Negotiations) and the game menu:
               negotiations, objectives, laws, your cards, faction sheet,
               units, technology, planets, players, game log, AI speed,
               card pop-ups, borders, info tiles, music and sound volume,
               save and quit

SOUND (0.27.0)
  Music and sound effects play through the Miyoo's speaker (the volume
  buttons work as usual). Options on the title screen and the game menu set
  the music and the effects separately (0 = off). If there is no sound at
  all: System info (Device tests) shows what the game found - please send
  launch_log.txt and ti4.log from the game's folder. If the game won't start
  since 0.27.0, put an empty file called "nosound" in its folder (the game
  then starts without the firmware's sound helper; it also does this by
  itself if it stops straight away). music.mp3 in the game's folder is the
  music - you can replace it with any MP3.

GOING BACK (B)
  B first backs out of the question in front of you: it clears what you
  set in an editor, skips an optional choice, answers "No", or returns from
  the list to the map. When there's nothing left to back out of, B takes
  back your last choice ("Went back") as long as nothing final has happened
  since: no dice were rolled, no hidden card was drawn or revealed, and no
  other player has acted. Example: you can go back from "move ships" to
  "activate which system?" and to "choose your action", but not after a
  combat has been rolled. (Before 0.19.0 this was on SELECT.)

ACTIVATING A SYSTEM WHERE NOTHING CAN HAPPEN
  If none of your ships can reach the system and you can't produce there,
  the game warns you first ("Back" / "Activate it anyway").

ACTION CARDS
  You draw 1 action card in each status phase (more with Politics and
  Neural Motivator); you can hold 7. When a card's moment comes - the start
  of a combat round, after you activate a system, when an agenda is
  revealed... - the game asks "Play an action card?" and lists only the
  cards you can play right then. B = don't play. You can play several cards
  at the same moment ("Play another action card?"); then the next player
  gets to respond.
  Cards marked "Action" are played as your whole turn: they appear in the
  "Choose your action" list, together with technologies that are used as an
  action (such as Sling Relay).
  Sabotage: when someone plays a card and you hold Sabotage, you're asked
  whether to cancel it.

AGENDA PHASE
  Once someone removes the custodians token from Mecatol Rex, every round
  ends with an agenda phase: two agendas are revealed and voted on.
  - Choose an outcome (For / Against, or who/what is elected) or Abstain,
    then choose which ready planets to exhaust: each gives votes equal to its
    influence. The speaker votes last and breaks ties.
  - Laws stay in play (MENU > Laws); directives happen once.
  - Riders (Imperial Rider, Trade Rider...) let you bet on an outcome
    instead of voting.
  - All planets are readied at the end of the agenda phase.

EXPLORATION AND RELICS (Prophecy of Kings)
  - When you take a planet nobody controlled, you explore it: a card from
    the deck matching its trait (cultural / hazardous / industrial) is
    resolved. Home planets and Mecatol Rex have no trait.
  - Some cards stay on the planet (attachments: more resources or influence,
    a technology specialty, or the Demilitarized Zone). They are shown as a
    small diamond on the planet; the side panel and the Planets screen list
    them. A DMZ planet (white diamond) can't receive units.
  - Relic fragments go to your play area. With 3 of one type (unknown
    fragments count as any type), choose "Relic fragments" in the action
    list to purge them and gain a relic. MENU > Your cards > Relics shows
    your relics, fragments and Enigmatic Devices; press A to read one.
  - Frontier tokens (small star) sit in empty systems. They are explored
    with Dark Energy Tap or the Exploration Probe card.
  - Gamma wormholes (pink) and the ion storm can appear from frontier cards.
    The ion storm flips (alpha <-> beta) after any move or retreat that
    goes through its wormhole.
  - The Wormhole Nexus waits beside the board (top left of the map). It
    only has its gamma wormhole until ships enter it or someone takes
    Mallice; then it opens its alpha and beta wormholes too.
  - Legendary planets (Hope's End, Primor, Mirage, Mallice) have an ability
    the game offers at the end of your turn.

FACTION ABILITIES AND LEADERS (Stage 5)
  All 24 factions work now: Federation of Sol, Barony of Letnev, Emirates
  of Hacan, Universities of Jol-Nar, Sardakk N'orr, the Xxcha Kingdom
  (0.6.0), the Arborec, the L1Z1X Mindnet, the Mentak Coalition, the Naalu
  Collective, the Yin Brotherhood, the Yssaril Tribes (0.7.0), the Ghosts
  of Creuss, the Embers of Muaat, the Clan of Saar, the Winnu, the Nekro
  Virus, the Empyrean (0.8.0) and NEW: the Argent Flight, the Mahact
  Gene-Sorcerers, the Naaz-Rokha Alliance, the Nomad, the Titans of Ul and
  the Vuil'raith Cabal.
  - Faction abilities, faction technologies, flagship and mech abilities and
    faction promissory notes work as on the cards. The game asks you when
    you can use one ("Munitions Reserves: pay 2 trade goods...?").
  - Abilities that are an action (Orbital Drop, Production Biomes, heroes,
    some agents) appear in your "Choose your action" list.
  - Leaders: your agent is ready from the start, used once per round
    (ready again in the status phase). Your commander and hero unlock when
    you meet their condition (heroes: 3 scored objectives) - a purple
    LEADER card announces it. A hero is used once, then purged.
  - Alliance: if another player's Alliance note reaches you, you can use
    their commander's ability.
  - MENU > Faction sheet shows your leaders' state; press A there to read
    every ability, leader, note and special unit card in full (L1/R1 on the
    sheet shows other players).
  - Hacan's trading abilities (Guild Ships, Arbiters, Trade Convoys, the
    Pride of Kenara mech) work through Negotiations (0.11.0).
  - Infantry II (and Sol's Spec Ops II) now come back: when one is
    destroyed it rolls, and on a hit returns to your home system at the
    start of your next turn.
  - A few batch-2 notes:
    Naalu: the "0" token shows you first in the action phase (Telepathic).
      With the Matriarch (flagship) in the system, your fighters can land
      in an invasion like ground forces and come back to space afterwards.
    Mentak: Pillage is offered whenever a neighbour gains trade goods and
      has 3 or more.
    Yssaril: Ssruu (agent) is offered wherever another faction's agent
      could be used. Your hand has no limit (Crafty).
    L1Z1X: Harrow is offered after each round of ground combat in the
      active system.
    Information-only abilities (Z'eu and M'aban's agenda peeks, So Ata
      looking at action cards) are offered only to you - the computer
      players don't use hidden information.
  - A few batch-3 notes:
    Creuss: the alpha, beta and gamma Creuss wormhole tokens show on the
      map like other wormholes; the flagship's system shows a delta symbol
      (it links to the Creuss home system).
    Nekro: you never vote; the game asks for your Galactic Threat
      prediction right after the agenda is revealed. "Research" gives you
      3 command tokens instead. MENU > Faction sheet > A shows which
      technology each Valefar Assimilator token is on.
    Muaat: Star Forge and the Inferno are in your action list.
    Saar: you get 1 trade good for every planet you gain (Scavenge).
    Winnu: removing the custodians token costs you nothing.
    Empyrean: other players' activations may ask you about Aetherpassage
      when your ships block their way.
  - A few batch-4 notes:
    Mahact: tokens you take with Edict show in your fleet pool on the
      faction sheet, in their owners' colours. With Il Na Viroset unlocked
      you can activate a system that already holds your command token.
    Nomad: your three agents are listed separately on the faction sheet;
      "On Artuno" shows the trade goods waiting on Artuno the Betrayer.
    Titans of Ul: sleeper tokens are small teal rings on planets. Your PDS
      (Hel-Titans) also count as ground forces and defend their planet.
    Vuil'raith: "Captured units" on your faction sheet lists what you hold;
      systems with your space docks are gravity rifts (shown like one).
    Naaz-Rokha: Fabrication and the heroes are in your action list; with a
      mech on a planet you explore, you choose between 2 cards.
    Argent Flight: you always vote first and get extra votes (Zeal).

PROMISSORY NOTES
  Everyone starts with their own Ceasefire, Trade Agreement, Political Secret
  and Support for the Throne (plus faction notes and the Alliance). They
  change hands in deals (Negotiations) and through game effects
  (Diplomatic Pressure); MENU > Your cards shows yours.

NEGOTIATIONS
  Open MENU: the left side shows the faction web. Each faction's emblem
  sits where its home system is around Mecatol Rex (MR), you at the bottom.
  The lines between two factions mean:
    grey    nothing agreed (brighter grey = neighbours, who can trade)
    cyan    a promise in force
    green   a deal in force (a promissory note handed over, or promises
            that came with a trade)
    red     clashed: they fought, or one broke a promise to the other
            (until their next trade)
  Choose "Negotiations" in the menu and move between factions with the
  D-pad. The right side shows that faction's trade goods and commodities,
  whether you can trade with them now, the promises between you and your
  past deals. Press A to make them an offer - possible when you are
  choosing your action, or before a vote. You can also pick "Negotiate"
  in your action list. Negotiating never uses up your action.

  Making an offer (or a counter-offer):
    You give / You ask for   trade goods, commodities (they turn into trade
                             goods for whoever receives them), one
                             promissory note, relic fragments. With the
                             Hacan also action cards (yours) and a Pride
                             of Kenara planet; with the Vuil'raith,
                             captured units back.
    Promises (up to 3)       who promises, what, where and for how many
                             rounds: no attacks, stay out of a system,
                             leave Mecatol Rex / the Wormhole Nexus, let
                             ships stay in a system, attack a system, pay
                             back a loan, use the agent for the other
                             player, vote for an outcome (before a vote).
    If they refuse           a threat: attack one of their systems.
  Up/Down choose a row, Left/Right (or A) change it, Y fills in a
  suggested deal, START sends it, B cancels. On the right you see the deal
  in words and how the other player is likely to take it. Systems named in
  the deal light up on the map (R2 to look).

  Answering an offer: Accept, Decline or Counter (Left/Right, then A).
  A counter-offer is final: the other side accepts or declines it.

  The rules (Living Rules Reference 94): on a player's turn in the action
  phase, that player can trade components with neighbours (the Hacan, and
  holders of their Trade Convoys, with anyone) - once per pair of players
  per turn. Before each vote, everyone can trade with everyone, once per
  pair. Each side gives at most one promissory note per trade. You can make
  at most 2 offers to each player per turn (declined ones count).
  Promises are never forced: the game only records whether they were kept.
  A broken promise turns the line red and is remembered by everyone
  ("Has broken 2 promises" on the panel). Loans fall due in the status
  phase: you're asked whether to pay back.
  Refusing to leave Mecatol Rex may make the asker attack you (anywhere
  from 0 to 100% likely; for the Wormhole Nexus, up to 25%).

PERSONALITIES
  Every computer player plays to win, but in its own way. Its archetype is
  secret until the end of round 3, then shown to everyone. Its evolution
  path, its two traits, its grudges and any betrayal it is planning stay
  secret all game.

  Archetypes
    Politician   balanced; strong in agendas; fair deals, and it keeps
                 asking until it gets one
    Peacekeeper  avoids first strikes, guards home, offers no-attack pacts
                 and ceasefires to its neighbours
    Warlord      attacks often, keeps big fleets (5 fleet tokens), demands
                 tribute from weaker players (only when it could win the
                 fight), takes only about 1 in 3 merely fair deals
    Betrayer     offers alliances and no-attack pacts - and is the most
                 likely to turn on its partners
    Swindler     careful in fights; sells promises for trade goods and
                 keeps only some of them
    Merchant     trades every chance it gets, lends trade goods, likes the
                 Trade card, leans on players now and then
    Opportunist  easy on players who leave it alone, hard on whoever
                 crowds its systems
    Rusher       races for Mecatol Rex and the Imperial card, holds them,
                 makes pacts with its neighbours
    Turtler      fills its own slice, guards it with big fleets and PDS,
                 rarely goes far - but hits back hard when attacked
    Chaotic      plays as a different archetype every round
  Each archetype values promissory notes, commodities and agents
  differently (the price lists you designed).

  Evolution paths (hidden; one per bot): Late Bloomer, Vengeful, Mirror,
  Kingslayer, Ambitious, Learner, Rising Diplomat, Border Watch, Scavenger,
  Three Acts - how the bot changes as the game goes on and as players
  treat it.
  Traits (hidden): one of 13 generic traits (Reckless, Holy Diver, Chess
  Master, Kneecapper, Tech Hoarder, Collector, Grudge Keeper, Bargain
  Hunter, Showboat, Cautious Admiral, Spoiler, Homebody, Gambler) and one
  of its faction's two traits. Traits only shift priorities - they never
  give a bot anything.

  Grudges and betrayals: each bot keeps a B-Factor toward each player. It
  grows when you refuse its deals, move next to its home or planets,
  take Mecatol Rex or a planet of its, enter the Wormhole Nexus, attack it
  or break a promise to it; fair deals, gifts and kept promises lower it.
  Every 8 of the bot's turns a d100 is rolled against its biggest grudge.
  If it comes up, the bot will soon take on a secret betrayal objective
  against that player: break a deal, pass their promissory note on, shake
  them down, hit their weakest system, park ships in their system, vote
  them down, refuse their offers for 2 rounds, take one of their planets,
  borrow and not repay, or turn another bot against them. When it's done
  (or after 3 rounds) the grudge goes back to its starting level.

  Attitude (after round 3): the faction web and the Negotiations panel
  show how each bot feels about you - Friendly, Wary or Hostile - judged
  from its grudge, your deals, your fights and your promises.

REFERENCE SCREENS (MENU, in the menu's order below Negotiations and
Objectives: Laws, Your cards, Faction sheet, Units, Technology, Planets)
  Faction sheet   your command sheet: tactic / fleet / strategy tokens,
                  reinforcements, trade goods, commodities, strategy cards,
                  your abilities, leaders (and whether they're ready), notes
                  and faction technologies. A: read them all in full.
                  L1/R1: other players.
  Technology      cards for your technology, what you can research now, and
                  everything; press A to read a card.
  Planets         your planet cards (resources, influence, traits, tech
                  specialties, attachments, legendary abilities) - press A
                  for details.
  Units           unit cards with cost, combat, move, capacity and every
                  ability explained, plus the upgrade (L1/R1: other players).
  Your cards      your action cards, promissory notes and relics (A to read
                  one; L1/R1 switch between them).
  Laws            laws in play, and every agenda card in the deck.

WHAT'S IN THIS VERSION
  - Real map tiles (base game + Prophecy of Kings) and the standard map
    layouts for 3-8 players, including hyperlanes; the players build the
    galaxy from dealt tiles (or a balanced random map).
  - All 24 factions' home systems, starting units, starting technologies and
    unit stats (flagships, mechs and special unit versions included).
  - Full round structure: strategy, action and status phases; all 8
    strategy cards; tactical actions with movement (including picking up
    units on the way), anomalies, wormholes, space cannon, anti-fighter
    barrage, space combat with retreats, bombardment, invasion, ground
    combat and production.
  - Technology research with prerequisites and tech-specialty skips; unit
    upgrades and most generic technologies work.
  - Public and secret objectives, the custodians token on Mecatol Rex,
    elimination, victory at 10 (or 14) points.
  - The action card deck (base + Prophecy of Kings), played in their
    timing windows, including Sabotage; component actions; the full
    Politics card; the agenda phase with voting, ties, laws, directives,
    elections and riders; the 4 generic promissory notes.
  - Exploration: all 4 exploration decks, attachments, frontier tokens,
    gamma wormholes, the ion storm, Mirage and the Wormhole Nexus; relic
    fragments and all 10 relics; legendary planet abilities.
  - Leaders (agents, commanders, heroes) for every faction, the Alliance
    note, faction promissory notes, faction technologies, flagship and mech
    abilities - working for all 24 factions (NEW: Argent, Mahact,
    Naaz-Rokha, Nomad, Titans of Ul, Vuil'raith).
  - Infantry II comes back after being destroyed (roll 6+).
  - Fixed: ground forces carried in a space area no longer roll dice in
    space combat.
  - Computer players for every seat, at three difficulty levels, each with
    a personality; you can also watch an all-computer game.
  - Negotiations: trades, promises, loans, threats and vote deals with
    the computer players, on the faction web.

NOT YET (coming in later stages)
  - NEXT (rest of Stage 7, Polish): cards shown large when played, Mecatol
    Rex planetfall, bigger dice, animated space and ground combat screens,
    the pixel-art anomaly tiles.
  - Stage 8: fixing the bugs you and your testers report.
  - Stage 9 (Final Polish): a check of everything, music and sound
    effects, and a guided 3-player tutorial game.
  - Then (Stage 10): Thunder's Edge, Discordant Stars and Uncharted Space.
  - Some technologies are marked "!" (effect not active yet) on the
    Technology screen.

Please check RULES-CHECK.txt - a few questions about the personalities.

IF SOMETHING GOES WRONG
  Send ti4.log, launch_log.txt and savegame.ti4 from this folder, with a
  description or photo. If the screen stays black or scrambled on the title
  screen, hold SELECT for 3 seconds to switch the drawing method.
