# Fallen Imperium

An unofficial fan-made digital version of **Twilight Imperium 4th Edition** for Windows, the Steam Deck
(Linux) and macOS, played against computer opponents (3 to 8 players, or hot-seat with friends). It began on
the Miyoo Mini Plus handheld, whose last version is 0.91.11.

**Current version: 0.91.11 (Pre-Beta).** Downloads are on the [Releases](../../releases) page.

> Unofficial fan project. Twilight Imperium is a trademark of Fantasy Flight Games; this project is not
> affiliated with or endorsed by Fantasy Flight Games or Asmodee. It is free and not for sale.

## What's in it
- The base game and **Prophecy of Kings**, with **Codex**, **Uncharted Space**, **Thunder's Edge** (incl. the
  Fracture, breakthroughs and galactic events) and **Discordant Stars** as modules you switch on - and three
  fan-made ones: **Absol's Agendas**, **Monuments+** and **Blue Reverie**.
- **Twilight's Fall** (title screen > Campaigns): play one of the eight Mahact kings - the starting draft,
  Determine King, splicing abilities, unit upgrades, genomes and paradigms with the eight Twilight's Fall strategy
  cards, edicts in place of agendas and 50 new action cards; the Veiled Heart variant; Monuments+ kings' monuments.
- All factions: the 24 of the base game and Prophecy of Kings, the Council Keleres, the Thunder's Edge factions
  and the 34 Discordant Stars factions, with their abilities, leaders, technologies, units and promissory notes -
  plus the five Blue Reverie factions (the Atokera, the Belkosea, the Pharad'n, the Qhet and the Uydai), secret
  factions you unlock in the Career.
- Computer players with personalities (archetypes, grudges, betrayals), a strategy core per faction, plans over
  several turns, a sense of when a rival is really coming for what they hold, and five difficulty levels - the
  top one, A.I., thinks ahead by playing its options out.
- **The Career:** a ladder of 20 leagues, each a season of games against named rival commanders who remember
  you, with a faction draft, league points and bonuses, emblems, faction colours and secret factions to earn;
  beaten rivals can join your Casual games. Your progress lives in a profile folder that every new version
  finds.
- Negotiations: trades, promises, loans, threats and vote deals - offered over a Metal Gear-style comms codec,
  with an animated portrait and a voice for every faction.
- Five tilesets: **Retrowave** (animated pixel art, the default), **Voidfall** (painted, high definition),
  **Simplistic** (clean drawn shapes), **Cosmic Hatred** (a blood-red engraving) and **Artificial** (the galaxy as a
  machine maps it, in vector light); animated space and ground battles; galaxy drafting; mouse, keyboard and
  controller support.
- **Fog of war** (Game options): a handicap for the people at the table - you see only what your units can see.
- Animated pixel cards for every public objective and relic, by Mobiusuchronic.
- An animated opening: the name written in the Lazaxian alphabet, then a living world behind the title
  (Retrowave) or a battlefield at twilight (Voidfall).
- Sound: the soundtrack, synthesised battle and map sounds, a voice for every faction over the comms, and a music
  player for your own MP3s.

## What's new since 0.86.0
The full list, version by version, is in `GUIDE.txt` (in the download, and `package/README.txt` here). Games
started with an older version keep their own rules, so old saves replay exactly as before.

- **0.91.11 - the GitHub issues and the testers' bugs, and the Miyoo Mini build is back.** Issues #4, #6, #7, #9, #10, #11 and #12 answered or fixed for every game mode (Thunder's Edge's Warfare named as such, Experimental Battlestation only after ships move in, scoring dots under leaked secrets, Transit Diodes kept off Demilitarized Zones, a choice of relic fragments to purge); the end-of-turn question no longer flashes when the step is off; the Scepter of Emelpar pays a secondary with an empty strategy pool (the Uydai's Starlit Path too); legendary planet cards in the play areas; loans paid back with commodities. A new Miyoo Mini Plus build carries every fix since 0.91.6 (the PC's glow-and-light pass stays off on the handheld).
- **0.91.10 - the Twilight's Fall strategy cards, checked one by one.** Calamitas' secondary follows the card's current wording (producing at home costs only the strategy token; the 4 resources pay for the splice), splices short of cards give back everything paid, Magus' extra ability is paid in one go, Aeterna draws the paradigm when you don't score, and Civitas' secondary is only offered when a planet can take a structure.
- **0.91.9 - sharper art for 4K screens, and a Twilight's Fall fix.** The painted tilesets (Voidfall, Cosmic Hatred, Artificial) are painted at twice the size, so skies and planets keep their detail at 1440p and 4K (halved copies keep small tiles clean); sharper faction emblems, icons, card back and backdrops. Twilight's Fall: the starting war sun is now "Warsun (TF)" and gets a gravity rift's +1 (and Crucible's), and Crucible stops rolls for printed rifts too.
- **0.91.8 - glow and light, smoother zooming, screen shake.** Lasers, beams and explosions light up the ships and troops
  around them; wormholes and supernovas glow on the map; zooming and the map's camera glide instead of jumping; big hits
  shake the battle a little. Options > Game > Motion: Reduced turns the shake and the gliding off.
- **0.91.7 - fleets that fly across the map.** Moving ships fly along the route they really took (Waypoint Mode's,
  or the one the rules picked - through gravity rifts and wormholes), with engine trails, and land in the system they
  went to; under the fog of war they show only where you can see. The Miyoo build is retired from the main line
  (commit `adf7642` rebuilds 0.91.6).
- **0.91.6 - three Twilight's Fall fixes, and the last Miyoo Mini build.** The Scepter of Emelpar now works on the Twilight's Fall cards' secondaries;
  the Fracture appears in Twilight's Fall games without Thunder's Edge (Unravel, Planesplitter); the Technology screen
  in that mode shows only Wavelength and Antimatter. Every relic checked in simulations.
- **0.91.5 - the battles and the whole game screen on the graphics card (Windows and Steam Deck).** The space and
  ground battles (every tileset's look: chunky pixels, colour grade, grain, the war sun ripple), the panels, log,
  questions, menus, the expanded tile, the cards shown large and the planetfall are drawn by the graphics card; nothing
  is uploaded per frame. On a big screen the processor's share of a frame went from about 13 ms to under 1 ms.
  `picture_gpu=0` in settings.cfg keeps only the map on the card. No rule changes.
- **0.91.4 - the map on the graphics card (Windows and Steam Deck).** The galaxy map (every tileset, units, tokens,
  borders, routes, the fog of war) is drawn by the graphics card at the screen's own resolution under the panels; the
  processor's work per frame is about halved, and 4K screens get the whole picture at 4K (0.91.3 showed it smaller
  than the screen). `map_gpu=0` in settings.cfg draws the map the old way. No rule changes.
- **0.91.3 - the picture on the graphics card (Windows and Steam Deck).** The finished picture goes to the graphics card
  (OpenGL) and is fitted to the window there: pixel for pixel when it fits, sharp square pixels at a whole-number
  enlargement, a sharp bicubic filter otherwise (4K screens no longer get a blocky enlargement on the processor); the
  first part of drawing with the graphics card. Older drivers keep DirectX / GDI / SDL's renderer by themselves. Also:
  the move question for ships flying out and back always comes up (new games).
- **0.91.2 - out of the active system and back (rule 58.4e).** Ships already in the system you activate may fly out
  and back in if their move is high enough, picking up ground forces next door or from another planet of that system
  to land on a planet there; the move screen lists them and sets a one-stop route by itself (or use Waypoints), and the
  computer players plan it too. New games only. Also: the combat talk box scrolls long lines, tighter button hints, a
  4-line question text, the exhaust mark on every Breakthrough card that exhausts.
- **0.91.1 - every processor core (Windows and Steam Deck).** The computer players think on a core of their own, so
  the map, the battles and the music keep moving while a bot decides (in a six-seat A.I. game the slowest frame went
  from 1.4 seconds to 0.04); the A.I. difficulty plays its look-ahead copies side by side on the spare cores (the same
  choices, in less time); portraits, comms backgrounds and card backs load in the background as the game starts; bigger
  picture caches. No rule changes: saved games replay exactly as before.
- **0.91.0 - an end-of-turn step, card pictures and an interface size (Windows and Steam Deck).** After your action
  the game asks "End your turn?" - end it, or negotiate first (B still takes back your last step until then; an
  Options switch turns it off). Choosing between cards - objectives, action cards, promissory notes, an action card's
  action - shows the highlighted card large beside the question. Options > Picture > Interface size: Auto, Small,
  Normal, Large or Extra large - smaller text and panels give the map and the cards more room (Auto: Extra large on the
  Steam Deck, Normal on a 1080p monitor, Small at 1440p). The move screen now explains what ground forces in the
  activated system can do.
- **0.90.02 - Twilight's Fall fixes (all three platforms).** The eight Mahact kings now have their own lines and voices
  in negotiations and combat; captured units show in the faction sheet's play area; the Ravenous Genome offers only
  units really in the other player's reinforcements; the production screen counts Amalgamation's captured units in the
  price it shows; the Career's league drafts no longer offer the Twilight's Fall kings; Galactic Crisis Pact with
  Construction places the command token from your reinforcements, as the agenda says.
- **0.90.0 - Twilight's Fall complete, and the last Miyoo Mini build.** From here on the game is made for Windows
  and the Steam Deck only; the Miyoo version is complete as it stands. Two more fixes from a tester: the
  Investment Genome (Artuno) readied by Temporal Command Suite now pays out its trade goods, and Twilight's Fall's
  starting war sun (move 0) now moves with +1 move effects such as Command. Updated downloads (same version) also
  bring the Mahact kings' negotiation heads and voices, unit upgrade cards that list their unit abilities, and smooth
  Twilight's Fall strategy cards. Next: faster drawing, a bigger and clearer interface, and sharper pictures on large screens.
- **0.89.96:** fixes from a tester's Twilight's Fall games - no Thunder's Edge expedition in Twilight's Fall; a
  ship sped up by Captain's Genome (or Captain Mendosa) now gets to move; Lakoe's Roots also for a mech made by an
  exploration card; every starting-draft card shows its home's total.
- **0.89.93 - 0.89.95: Mobius's cards** - all 40 public objectives and all 30 relics as animated pixel cards
  (his frames and pictures, the words in English), turned over when an objective is revealed and shown in every
  play area; sharper card text; the Credits screen rearranged, with a Card Art Design section.
- **0.89.88 - 0.89.92: fog of war; Twilight's Fall with Monuments+; a debug pass** - every Twilight's Fall
  ability, genome, paradigm, action card and edict checked against its card; the kings' monuments; many fixes
  from players' reports.
- **0.89.0 - 0.89.2: Twilight's Fall** - the Mahact kings' campaign game (see above), the kings' table view on
  PC and smarter kings.
- **0.88.x: the Uydai Conclave** (Blue Reverie's last faction), two new tilesets (Cosmic Hatred and Artificial),
  the Faction overview on PC (a player's whole table seen at an angle) and redrawn cards.
- **0.87.0: the Qhet Republic** (Blue Reverie 4), with its own Career league.

Before that, 0.80.0 - 0.86.0 brought the Career (20 leagues, rival commanders, secret factions, a profile
folder), Absol's Agendas, Monuments+ and the first three Blue Reverie factions; 0.61 - 0.75 the cards' own words,
24 faction colours, the A.I. difficulty, the War Sun / Fracture / Obsidian scenes, map and comms sounds, combat
reactions, your own key bindings and the music player; 0.59 - 0.60 checked every faction and card against its
printed text.

## Playing
- **Windows:** unzip `TI4-Windows-<version>.zip` and run `TwilightImperium.exe`.
- **macOS (Apple Silicon):** unzip `TI4-macOS-<version>.zip` and open `Fallen Imperium.app` (it is ad-hoc signed, not
  notarized: the first time, allow it in System Settings > Privacy & Security). See `README.txt` inside the download.
- **Steam Deck / Linux:** unpack `TI4-SteamDeck-<version>.tar.gz` and run `TwilightImperium.sh` (on the Deck you
  can add it to Steam as a non-Steam game). See `README.txt` inside the download.
- **Miyoo Mini Plus (OnionOS):** unzip `TI4-Miyoo-0.91.11.zip` onto the SD card (it goes into
  `App/TwilightImperium`, over the old folder - your saves are kept in it) and start it from the Apps list. 0.91.11
  (every fix since 0.91.6) is the last Miyoo build; the handheld version is retired again after it.
- `GUIDE.txt` (in the download, and `package/README.txt` here) explains the controls and lists what is new in
  each version.

The downloads include the soundtrack by **Michael Keane** (see Credits). The music files are not in this source
repository; a build from source plays without music unless you put the MP3s next to the game (any MP3 named
`music.mp3` works too).

## Building from source
Linux (x86-64) with a C++17 compiler and Python 3 (numpy, scipy, Pillow for the art tools):

```sh
make host            # the PC build for testing: build/host/ti4
make test            # automated screen tests and simulated games (screenshots in build/test)
make windows-toolchain && make windows-package   # dist/TI4-Windows-<version>.zip
make linux-package                                 # dist/TI4-SteamDeck-<version>.tar.gz
```

### macOS (Apple Silicon)
A native arm64 build of the Steam Deck's SDL2 version, made with Apple Clang (Xcode or the Command Line Tools). SDL2 is
opened at runtime, so the build itself needs nothing else; running it needs Homebrew's SDL2 (`brew install sdl2`; the
`sdl2-compat` keg works too).

```sh
make macos           # build/macos/ti4 - run it from the source folder (it finds assets/)
make macos-test      # the same tests as `make test`, with the macOS binary (the last step needs Pillow)
make macos-package   # dist/TI4-macOS-<version>.zip: Fallen Imperium.app with its own SDL2, ad-hoc signed
```

- The player's files (profile, settings, saves, `ti4.log`, bug reports, `My Music`) live in
  `~/Library/Application Support/Fallen Imperium` (`TI4_USERDIR` overrides it; a `portable.txt` next to the game keeps
  them in the game's folder). The app itself stays read-only.
- `MACOS_MIN` (default 13.0) sets the oldest macOS for the program; the app's `LSMinimumSystemVersion` is taken from
  the bundled SDL2, as Homebrew builds it for the macOS it runs on (macOS 26 here). An SDL2 built for older systems
  (`SDL2_DYLIB=/path/to/libSDL2-2.0.0.dylib`) makes an app for older Macs.
- `MACOS_ARCH=x86_64` builds for Intel Macs (untested); the package then needs an x86-64 SDL2.
- Not done: Developer ID signing and notarization (needs an Apple developer account), a universal binary, music in
  the package unless `make music` was run (as on the other platforms).

The Miyoo Mini Plus build (0.91.11, the last one): `git checkout a3c5602 && make toolchain && make package`.

`ti4 --simulate N` plays N computer-only games and checks every answer against the rules.

## Credits and licences of included parts
- Music by **Michael Keane** - *The Council Keleres* and *Infiltration* (Embers of the Imperium), *Action*
  (Twilight Symposium). The composer made them for public use and asks only for credit; he is also named on
  the game's Credits screen.
- Game data (tiles, planets, units, factions, objectives) and card wording generated from the
  [AsyncTI4](https://github.com/AsyncTI4/TI4_map_generator_bot) bot's data set.
- Discordant Stars factions: the Discordant Stars fan expansion and its authors.
- Fan-made modules, used with thanks to their makers: **Absol's Agendas** by Absol197, **Monuments+** by
  Cacotopos (after Blarknob's Monuments) and **Blue Reverie** by TacticBlue.
- Card art: the public objective and relic cards by **Mobiusuchronic** (also the project's playtester); card
  design influence by **Cacotopos**.
- DejaVu fonts (Bitstream Vera licence); the Lazaxian font supplied by the project owner.
- [stb](https://github.com/nothings/stb) image / truetype (public domain), [minimp3](https://github.com/lieff/minimp3)
  (CC0), SDL2 headers (zlib licence, `third_party/SDL2`), SDL 1.2 headers (LGPL 2.1, `third_party/SDL12`).
