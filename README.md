# Vintage Games

Seven games in an instrument plugin for Akai MPC standalone, by Nuxman.

![Start page](images/start.png)

**Download:** [all versions](https://github.com/Nuxman2000/VintageGames/releases)

**Illustrated manual:** [English (PDF)](Vintage%20Games%20Manual.pdf) · [Deutsch (PDF)](Vintage%20Games%20Anleitung.pdf)

So you've played music all day and made some sick beats, but you need a break? How about a little game from the past?

**Welcome to Vintage Games!** The plugin to get away from your daily grind, to relax and get creative again.

Seven games for your MPC, played with the Q-Links, the pads, the touch strip or your finger, even while your own beat is running:

- **Scope Tennis**: two paddles and a ball on the green tube of a 1970s oscilloscope. Alone against the computer or for two.
- **Break Beat Box**: break the coloured blocks with your spaceship paddle. Seven extras, bombs, a laser and a new wall in every level.
- **Break Beat Box Duo**: the same as a duel, with the blocks in the middle. Against a friend or the computer.
- **Coast Run**: a drive against the clock through eight landscapes, with its own soundtrack.
- **Astro Slay**: a flight over three rolling worlds in time with the music, with a boss at the end of each.
- **Beat Belt**: catch the pads that roll down the conveyor belts and stack the colours. Every colour is an instrument of your band.
- **Pinball**: a table in a 1970s lounge. Your hits build the track.

Every game has a help card: tap on the **?**.

<img src="images/scope-tennis.png" width="49%" alt="Scope Tennis">
<img src="images/astro-slay.png" width="49%" alt="Astro Slay">
<img src="images/break-beat-box.png" width="49%" alt="Break Beat Box">
<img src="images/break-beat-box-duo.png" width="49%" alt="Break Beat Box Duo">
<img src="images/coast-run.png" width="49%" alt="Coast Run">
<img src="images/beat-belt.png" width="49%" alt="Beat Belt">
<img src="images/pinball.png" width="49%" alt="Pinball">

## Install

**Please read this first:** all games but Scope Tennis draw directly on the MPC's screen. There is no official way for that. It runs on the two devices I have, an MPC Live III and an MPC One+ with MPC OS 3.11. Other models were not tried, and a new MPC OS can break it: then the picture stands still or stays dark, and in the worst case the MPC software crashes. **Save your project before you try it.** [Version 3.9.1](https://github.com/Nuxman2000/VintageGames/releases/tag/v3.9.1) does without this.

**Why a pre-release?** I could only test the new way of drawing on my own two MPCs. With this pre-release I want to find out if it runs on other models, too. Please tell me, even if everything works: your MPC model, your version of MPC OS, which games run, and what happens if something goes wrong (black picture, stutter, crash).

- By email: warg.ork@web.de
- On GitHub: [Issues](https://github.com/Nuxman2000/VintageGames/issues) (you need a GitHub account)

1. Unzip the file and copy the folder `Nuxman - VST - Vintage Games` into a folder named `VST2 Plugins` at the top level of a USB drive, an SD card or the internal drive of your MPC. If an older version is there, replace the whole folder.
2. On the MPC: Preferences > Enhancements (Beta) > switch on **Enable Enhancements** and **External Plugin Support**.
3. Restart the MPC. The plugin is listed under External Plugins.

Needs MPC OS 3.10.1 or later. Tested on the MPC Live III and the MPC One+. Not for the MPC Sample.

**Don't panic if it takes a moment:** on the MPC One+ the plugin can need several seconds to open for the first time, because it loads a lot of pictures. That is normal. The One+ has less power, so in some games the music can start a little later there.

Plugins from third parties are not supported by inMusic or Akai Professional.

# How to play

## Start page

The plugin opens with seven pictures: tap on one and its game appears. **MENU** at the bottom left goes back to the pictures and
pauses the game. A pad on the start page goes back into the game that was played last. All games are on this one page (GAMES),
because a plugin cannot open another page; the Q-Links always belong to the game that is visible.

The pads and the touch strip belong to the visible game; the others pause.

**Loudness:** the start page has VOLUME (all games) and MUSIC (the music of all games, all the way down =
off). Five games have a button MUSIC ON / OFF of their own. Turning them lets you hear the level at once. Volume is also on a Q-Link in every game: the top left one, in Scope Tennis the bottom one of
the second column. In Break Beat Box Duo with two players the top left one is the left paddle.

**Settings:** turn a Q-Link, drag a knob in the picture, or tap on it and turn the big data wheel of the MPC.

**Touch strip:** hold its button and choose **Pitch Bend**, or it does not work in the games.

**Help:** the **?** on a picture opens the game with a card, HOW TO PLAY in three steps. The first time a game is opened the card comes by itself; the plugin
remembers that in the project. A tap on the card or any pad closes it (this pad does not start the game yet), START closes it and starts.

## Your own music while you play

The games run without the sequencer. Put the plugin on a track of its own in your project, choose this track, press PLAY on the MPC, then
play. The pads must play the plugin's track, so record nothing meanwhile. The music of Coast Run is silent while your sequence plays; in the other games switch it off with MUSIC. They play in their own tempo. VOLUME sets the level of the games.

## Scope Tennis

- **START** (or any pad) starts a game, START again pauses it. First to 11 points wins.
- The **top Q-Link** of the first column (Left) moves the left paddle, the **bottom one** (Right) the right paddle; with one player both move yours.
  Turn right = up. A finger on the left or right half of the field works too.
- **Touch strip or MIDI keyboard:** mod wheel and pitch bend move the left paddle (change it with Wheels for
  two players on a keyboard; alone, they always move yours). On an MPC with a touch strip choose its mode Pitch Bend: hold
  the Touch Strip button and pick it. The paddle follows the movement of the finger, as on a touchpad; lift it and stroke
  again to go further. With the mod wheel the paddle goes where the wheel is, and the
  field ends a little before the wheel does; Strip Feel = Direct does the same for pitch bend. A green lamp
  in the field Wheels shows what arrives: BEND, MOD, or CC ? for a controller the game does not use. Knob or wheel: whichever moved last leads.
- The ball gets faster with every hit. The edge of a paddle returns it at a steeper angle.

| Control | Choices |
| --- | --- |
| Players | 1 Player (you are left), 2 Players, Demo (the computer plays itself) |
| Ball | Slow, Normal, Fast, Turbo |
| Computer | Easy, Medium, Hard |
| Gear | how far a paddle moves for one turn of the knob |
| Pictures | how often the screen is updated; choose fewer if anything stutters |
| Volume | of the beeps |
| Strip Feel | for pitch bend. Fine or Medium: like a touchpad, slow = precise, fast = far. Direct: the paddle goes where the finger is |
| Wheels | which paddle the mod wheel (CC 1) and pitch bend move |

## Break Beat Box

The blocks are at the left, your paddle is at the right, extras fall out of broken blocks towards you. Every level has a new wall; the CODE at the top is its number.

- Move the paddle with the **bottom Q-Link**, the touch strip (mode Pitch Bend), the mod wheel or a finger on the picture.
- **Any pad** starts the game, the next ball and a ball that sticks. START pauses.
- Coloured blocks break at the first hit, silver ones at the second, gold ones never. **Bombs** take the blocks around them along.
- Three lives; the ball gets a little faster with every level.

| Extra | What it does |
| --- | --- |
| red, paddle with arrows | larger paddle, 20 s |
| orange, three arrows | the paddle moves further for the same turn or stroke, 20 s |
| green, drop | the ball sticks to the paddle until you hit a pad (or for 6 s), 15 s |
| blue, three balls | three balls, they fly back into the field |
| dark blue, snail | slower ball, 15 s |
| pink, heart | one more life (5 at most) |
| violet, paddle with two beams | **laser**, 10 s: every hit on a pad shoots two beams |

Speed: Slow, Normal, Fast.

## Break Beat Box Duo

Red plays at the left, blue at the right, the blocks are in the middle.

- **Players:** alone against the computer (bottom Q-Link) or two players (top left Q-Link = left paddle, bottom left one = right paddle). A finger on your half works, too.
- Any pad or START starts. The ball waits on a paddle for a moment, then it flies by itself.
- A block is a point for whoever hit the ball last, gold never breaks. A missed ball is 5 points for the other player. When all blocks are gone, a new wall appears. The first to reach 50 points wins.
- Extras fly to the player who broke the block: larger paddle, three balls, slower ball (12 s), star (5 points), laser (5 s, shoots by itself).

## Coast Run

A drive against the clock. Eight landscapes in coarse pixels, each with a road of its own: coast, country, desert, city at night, tulip fields, autumn, winter night and jungle.

- Turn **Steering** (the bottom Q-Link of the first column) or drag sideways on the lower half of the field.
- **Gas:** hold a pad down. The pad that starts the drive is the gas pedal, pads with lower notes brake. Or use pitch bend:
  up is gas, down is the brake, let go and the car rolls out (touch strip in the mode Pitch Bend, or a keyboard).
- A banner spans the road at the start and at every checkpoint. Every 2 km there is a checkpoint with extra time, and behind it
  the next landscape begins. Points for fast driving, 500 for every car overtaken, 5000 for a checkpoint.
- Fast bends push the car outwards: steer against it or lift the gas. Sand and bumps cost speed.

| Control | Choices |
| --- | --- |
| Traffic | None, Few, Normal, Heavy. It gets denser with every stage, and from the second one on some cars change the lane |
| Road Pictures | 20, 30, 40 or 60 a second (top Q-Link of the second column); choose fewer if anything stutters or crackles |
| Steer Mode | Direct: the knob is the place on the road. Wheel: the knob is a steering wheel, middle = straight on |

## Beat Belt

Coloured pads roll down four conveyor belts, one at a time. You catch them with a sled that carries four stacks.

- **Moving the sled:** before the first game it asks PADS OR Q-LINK? Hit a pad or turn the bottom Q-Link. With pads you choose the two for left and right (a MIDI keyboard works, too):
  one hit = one place, held = it goes on. The two buttons at the right change it at any time, LEARN PADS asks for the pads again.
- **NEXT** shows the colour of the pad that comes next (not on which belt).
- **These disappear:** four of a colour on top of each other, four side by side, a square of four, or an X of five (four corners and the middle).
- **Combo:** what lies above falls. If that makes the next figure, it counts 3 times, then 5 and 8 times.
- **The joker** (white, with the four colours) fits to every colour.
- **Every colour is an instrument:** drums, bass, chords, melody. After a figure it plays for 45 seconds. All four together double all points.
- **Game over:** you may miss three pads, the fourth ends the game; every figure gives one miss back. It is also over when more than five pads lie on one stack.

Speed: Slow, Normal, Fast. Style: Boom Bap or Electro. The game has its own name, pictures and rules.

## Pinball

The table BEAT MACHINE. The parts: the main field with two ramps, the lock and the orbit, the upper deck with the bumpers KICK, CLAP and HAT, and the small room at the left.

- **Three pads:** left flippers, ball, right flippers. The first START asks for them, LEARN PADS does it again; after three strange notes the plugin asks by itself.
- **Ball pad:** hold it to pull the plunger, let go to shoot; the power decides into which lane M P C the ball falls. While the ball rolls the same pad
  bumps the table; bumping too often means tilt. When the ball rolls into the lane at the very outside, it calls the magnet.
- **The track grows:** kick and hat play from the start; clap, bass, chords and lead are won one after the other. NEXT at the right says what to hit.
  All six: three balls and jackpots. A lost ball costs one layer.
- **Small room:** the left ramp (the ball rides on the record) and the tunnel lead there. A ball that falls down there is not lost, a tube shoots it up again.
- **V I B E complete:** 20 seconds of double points.

Speed: Slow, Normal, Fast.

## Astro Slay

A flight over three rolling worlds, in time with the music.

- Steer with the **bottom Q-Link**, the touch strip (mode Pitch Bend), the mod wheel or a finger on the picture.
- **Two pads:** SHOT (hold it to keep firing) and BOMB (clears what is ahead). The first START asks for them, LEARN PADS does it again.
- Extras: more shots, a shield, a bomb. A hit costs one shield and a part of your shots. Fly around pillars and rocks.
- Hits one after the other raise the factor of your points. At the end of each world waits a boss; after the third world it starts again, but harder.

Speed: Slow, Normal, Fast.

## Good to know

- **All games but Scope Tennis draw directly on the MPC's screen.** There is no official way for that. It runs on an MPC Live III and an MPC One+ with MPC OS 3.11,
  the two devices it was tested on. Other models were not tried, and a new MPC OS can break it: then the picture stands still or stays dark, and in the worst
  case the MPC software crashes. **Save your project before you try it.** [Version 3.9.1](https://github.com/Nuxman2000/VintageGames/releases/tag/v3.9.1) does without this.
- **This is a pre-release** to find out if the new way of drawing runs on other MPCs, too. Please tell me, even if everything works: your MPC model, your version of MPC OS and which games run.
  By email to warg.ork@web.de or on [GitHub](https://github.com/Nuxman2000/VintageGames/issues) (you need an account there).
- 32-bit and 64-bit versions are included. It does not run on the MPC Sample, which loads no instruments.
- It needs MPC OS 3.10.1 or later, and external plugins must be switched on: Preferences > Enhancements (Beta) > Enable Enhancements and External Plugin Support.
- **Loading takes a moment:** on the MPC One+ it can take several seconds until the plugin opens for the first time, because it loads many pictures. That is normal, just wait. After that the games run smoothly. The One+ has less power, so in some games the music can start a little later there.
- Best scores are saved with the project, so save it to keep them. A running game is not saved.
- If anything stutters: fewer Pictures (Scope Tennis) or fewer Road Pictures (Coast Run).

## Licence and names

MIT licence. All pictures, sounds, music and code of the games are own work; no recordings and no material of other games. The words in the pictures are set in Titillium Web (SIL Open Font License).

**Jacob Sabella** found out how a plugin can draw freely on the MPC's screen and shared it as open source in his plugin
[Tuner](https://github.com/jacob-sabella/mpc-vst-tuner). `src/screendraw.*` is from there (MIT, `LICENSE-screendraw.txt`), with changes.

An independent hobby project, not made, sponsored or supported by inMusic or Akai Professional. "Akai" and "MPC" are trademarks of inMusic Brands, Inc. and are used here only to say what the plugin runs on.

How to build it from source: [BUILDING.md](BUILDING.md)
