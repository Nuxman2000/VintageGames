# Vintage Games

Six games in an instrument plugin for Akai MPC standalone, by Nuxman.

![Start page](images/start.png)

**Download:** [latest release](https://github.com/Nuxman2000/VintageGames/releases/latest)

**Illustrated manual:** [English (PDF)](Vintage%20Games%20Manual.pdf) · [Deutsch (PDF)](Vintage%20Games%20Anleitung.pdf)

So you've played music all day and made some sick beats, but you need a break? How about a little game from the past?

**Welcome to Vintage Games!** The plugin to get away from your daily grind, to relax and get creative again.

Six games for your MPC, played with the Q-Links, the pads, the touch strip or your finger, even while your own beat is running:

- **Scope Tennis**: two paddles and a ball on the green tube of a 1970s oscilloscope. Alone against the computer or for two.
- **Break Beat Box**: break the coloured blocks with your spaceship paddle. Seven extras, a laser and 8 levels.
- **Break Beat Box Duo**: the same for two players, with the blocks in the middle.
- **Coast Run**: a drive against the clock in an arcade machine of the eighties. Three landscapes and its own soundtrack.
- **Beat Belt**: catch the pads that roll down the conveyor belts and stack the colours. Every colour is an instrument of your band.
- **Pinball**: a table in a 1970s lounge. Your hits build the track, and the record scratches.

Every game has a help card: tap on the **?**.

<img src="images/scope-tennis.png" width="49%" alt="Scope Tennis">
<img src="images/break-beat-box.png" width="49%" alt="Break Beat Box">
<img src="images/break-beat-box-duo.png" width="49%" alt="Break Beat Box Duo">
<img src="images/coast-run.png" width="49%" alt="Coast Run">
<img src="images/beat-belt.png" width="49%" alt="Beat Belt">
<img src="images/pinball.png" width="49%" alt="Pinball">

## Install

1. Unzip the file and copy the folder `Nuxman - VST - Vintage Games` into a folder named `VST2 Plugins` at the top level of a USB drive, an SD card or the internal drive of your MPC.
2. On the MPC: Preferences > Enhancements (Beta) > switch on **Enable Enhancements** and **External Plugin Support**.
3. Restart the MPC. The plugin is listed under External Plugins.

Needs MPC OS 3.10.1 or later. Tested on the MPC Live III and the MPC One+. Not for the MPC Sample.

**Don't panic if it takes a moment:** on the MPC One+ the plugin can need several seconds to open for the first time, because it loads a lot of pictures. That is normal. Once it is loaded, the games run smoothly there, too.

Plugins from third parties are not supported by inMusic or Akai Professional. Save your project before you try it.

# How to play

## Start page

The plugin opens with six pictures: tap on one and its game appears. **MENU** at the bottom left goes back to the pictures and
pauses the game. A pad on the start page goes back into the game that was played last. All games are on this one page (GAMES),
because a plugin cannot open another page; the Q-Links always belong to the game that is visible.

The pads and the touch strip belong to the visible game; the others pause.

**Loudness:** the start page has VOLUME (all games) and MUSIC (the tune of Coast Run, all the way down =
off). Turning them lets you hear the level at once. Volume is also on a Q-Link in every game: the top left one, in Scope Tennis the bottom one of
the second column, in Break Beat Box Duo the same.

**Help:** the **?** on a picture opens the game with a card, HOW TO PLAY in three steps. The first time a game is opened the card comes by itself; the plugin
remembers that in the project. A tap on the card or any pad closes it (this pad does not start the game yet), START closes it and starts.

## Your own music while you play

The games run without the sequencer. Put the plugin on a track of its own in your project, choose this track, press PLAY on the MPC, then
play. The pads must play the plugin's track, so record nothing meanwhile. The track of Pinball follows the tempo and the bar of
your sequence; Beat Volume all the way down silences it, the music of Coast Run is silent while your sequence plays, VOLUME sets the level of the games.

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

The blocks are at the left, your paddle is at the right, extras fall out of broken blocks towards you.

- Turn **Paddle** (bottom Q-Link, as in Coast Run), stroke the touch strip or drag on the field. The first time, tap START or move the
  paddle once, so that the pads belong to Break Beat Box.
- **Any of the 16 pads** starts the game, the next ball and a ball that sticks. START pauses.
- Coloured blocks break at the first hit, silver ones at the second, gold ones never. 8 levels, then they start again;
  the ball gets a little faster with every level. Three lives.

- Every level has its own background.

| Extra | What it does |
| --- | --- |
| red, paddle with arrows | larger paddle, 20 s |
| orange, three arrows | the paddle moves further for the same turn or stroke, 20 s |
| green, drop | the ball sticks to the paddle until you hit a pad (or for 6 s), 15 s |
| blue, three balls | three balls |
| dark blue, snail | slower ball, 15 s |
| pink, heart | one more life (5 at most) |
| violet, paddle with two beams | **laser**, 10 s: every hit on a pad shoots two beams. Each breaks one block; silver needs two hits, gold stays. Three pairs can be in the air at once |

The field EXTRAS shows the extra caught last and its time. Effects = Off leaves out the trail of the ball and the bursting
blocks; try it if anything stutters. Gear, Pictures and Wheels are on the page SCOPE TENNIS and count for both games (Wheels = Off
switches the strip off).

## Break Beat Box Duo

Red plays at the left, blue at the right, the blocks are in the middle and both share one ball.

- **Choosing the controls:** tap the field PLAYER 1 or PLAYER 2, then move what this player wants to use: one of the Q-Links, the
  mod wheel, the touch strip (mode Pitch Bend) or a finger on the left or right half of the field. The first thing that moves is taken; a
  second tap leaves everything as it was. If the other player had it, the two swap. At first: Q-Link 1 and Q-Link 4.
  Q-Links 1 to 4 are the first column from the top; on an MPC with 16 Q-Links 5 to 8 are the last column.
- Any pad or START starts. The ball waits on a paddle for a moment, then it flies by itself.
- A block is a point for whoever hit the ball last (silver: a point for each of the two hits, gold never breaks). A missed ball is
  5 points for the other player, who missed it serves. When all blocks are gone, the next wall appears.
- Extras fly to the player who broke the block: red (larger paddle, 20 s), three balls, snail (slower ball, 12 s), star (5 points).

| Control | Choices |
| --- | --- |
| Ball | Slow, Normal, Fast, Turbo |
| Wins at | 25, 50 or 100 points (counts from the next game) |
| Extras | Off, On |

Gear, Pictures and Strip Feel (in Scope Tennis) and Effects (in Break Beat Box) count here, too.

## Coast Run

A drive along the sea against the clock. Three landscapes in coarse pixels: coast, country and winter night.

- Turn **Steering** (the bottom Q-Link of the first column) or drag sideways on the lower half of the field.
- **Gas:** hold a pad down. The pad that starts the drive is the gas pedal, pads with lower notes brake. Or use pitch bend:
  up is gas, down is the brake, let go and the car rolls out (touch strip in the mode Pitch Bend, or a keyboard).
- A banner spans the road at the start and at every checkpoint. Every 2 km there is a checkpoint with extra time, and behind it
  the next landscape begins. Points for fast driving, 500 for every car overtaken, 5000 for a checkpoint.
- Fast bends push the car outwards: steer against it or lift the gas. Sand and bumps cost speed.

| Control | Choices |
| --- | --- |
| Traffic | None, Few, Normal, Heavy |
| Road | Full: the road moves with every picture. Half: with every second one, the car stays quick; try it if the road stutters |
| Steer Mode | Direct: the knob is the place on the road. Wheel: the knob is a steering wheel, middle = straight on |

## Beat Belt

Coloured pads roll down four conveyor belts, one at a time. You catch them with a sled that carries three stacks.

- **Moving the sled:** the bottom Q-Link of the first column (Sled), the touch strip (mode Pitch Bend), the mod wheel or a finger that drags sideways on the field. The sled has six places: every stack
  can be brought under every belt, and the sled can get out of the way of every pad.
- **NEXT:** the window at the upper left shows the colour of the pad that comes next (not on which belt).
- **Any pad** starts the game. In the game it moves every stack one place to the right; the right one comes in again at the left.
- **These disappear:** four of a colour on top of each other, a square of four, or an X of five (four corners and the middle).
- **Combo:** what lies above falls. If that makes the next figure, it counts 3 times, then 5 and 8 times.
- **The joker** (white, with the four colours) fits to every colour. About every tenth pad is one.
- **Every colour is an instrument:** red = drums, blue = bass, violet = chords, yellow = melody. After a figure it plays for 45 seconds; the lamps at the left show how
  long it still plays. All four together double all points. Violet comes after the first 40 pads.
- **Game over:** you may miss three pads, the fourth ends the game; every figure gives one miss back. It is also over when more than eight pads lie on one stack.
- Points: 10 for a pad, 100 times the level for four, 250 times the level for an X. After every 10 pads the next level is a little faster.

| Control | Choices |
| --- | --- |
| Volume | the sounds of catching (all games) |
| Beat Volume | your band; all the way down = off |
| Style | Boom Bap or Electro |
| Speed | Slow, Normal, Fast |

The band follows the tempo and the bar of your sequence while the MPC plays. The game has its own name, pictures and rules.

## Pinball

The table BEAT MACHINE: a table of the late seventies in dim lamp light, leaned back a little. At the top left lies a record, at the right stand
a tape machine and an ashtray. Three places to play:

- **Main field** at the right: two flippers, two ramps, the tunnel at the left, the LOCK in the middle, the orbit around everything.
- **Upper deck:** the bumpers KICK, CLAP and HAT with two small flippers of their own. The plunger, both ramps and the orbit lead there.
- **Small room** at the left: reached through the tunnel. The ball falls on a slope and rolls slowly to the flipper of the room, so the first shot is easy.
  There are the bumpers TOM and CONGA, the targets B E A T and the buttons V I B E at the wall. A ball that falls down there is not lost: the glass
  tube shoots it up again.

How to play:

- **Three pads:** the first three of the bottom row: left flippers (three of them, also the one in the small room), ball, right flippers.
  The first START asks for them, because a pad sends other notes in another scale or octave: hit the pad that blinks in the picture. After three
  strange notes the plugin asks again by itself; a tap on PADS does it, too.
- **Ball pad:** hold it to pull the plunger, let go to shoot; the power decides into which lane M P C the ball falls. While the ball rolls the same pad
  bumps the table; bumping too often means tilt.
- **Magnets (U):** when the ball rolls into the lane at the very outside, hit the ball pad: the magnet brings it back. Once for each side and ball;
  all four targets B E A T load both again.
- **Your hits play the tune.** Kick and hat run from the start. The tune runs along silently all the time: a target, lane or letter opens it for two beats, a ramp,
  the orbit, the tunnel or the lock for two bars. The bumpers sound on the next sixteenth, so they always fit the beat.
- **The track grows.** The tape machine and a blinking arrow show the next shot; a new layer begins with the next bar:

| Layer | How to win it |
| --- | --- |
| Clap | 6 hits of the bumpers |
| Bass | the tunnel |
| Chords | ramp or orbit, twice |
| Lead | the lock |

- Whoever only hits bumpers gets there as well: every 30 hits count as one shot of any kind.
- **All six layers: three balls**, and every ramp, orbit, lock and tunnel is a jackpot. When only one ball is left the next verse begins. A lost ball costs one layer, kick and hat always stay.
- **V I B E complete:** the beat drops out and the record is scratched for one bar, then the whole tune plays, and for 20 seconds everything counts double. Then the
  letters go out. The scratch is made by the plugin, it is not a recording.
- M P C raises the bonus (2x, 4x, 6x) for this ball, the flippers move the letters. SAVE brings a ball back that is lost in the first 12 seconds.
- The track runs in its own tempo (90 or 118 BPM), and in step with your sequence while the MPC plays. All sounds are made by the plugin.

| Control | Choices |
| --- | --- |
| Volume | the sounds of the table (all games) |
| Beat Volume | the track and the scratch; all the way down = off |
| Style | Boom Bap or Electro, also in the middle of a game. Turned in a pause it lets you hear the whole track for a moment |
| Table | Slow, Normal, Fast |
| Balls | 3 or 5 (counts from the next game); on the top Q-Link of the second column |

## Good to know

- Tested on an MPC Live III and an MPC One+ with MPC OS 3.11. Other models should work (32-bit and 64-bit versions are included), but were not tried. It does not run on the MPC Sample,
  which loads no instruments.
- It needs MPC OS 3.10.1 or later, and external plugins must be switched on: Preferences > Enhancements (Beta) > Enable Enhancements and External Plugin Support.
- **Loading takes a moment:** on the MPC One+ it can take several seconds until the plugin opens for the first time, because it loads many pictures. That is normal, just wait. After that the games run smoothly.
- Best scores are saved with the project, so save it to keep them. A running game is not saved.
- If anything stutters: Effects = Off (Break Beat Box) or fewer Pictures (Scope Tennis).

## Licence and names

MIT licence. All pictures, sounds, music and code of the games are own work; no recordings and no material of other games. The words in the pictures are set in Titillium Web (SIL Open Font License).

An independent hobby project, not made, sponsored or supported by inMusic or Akai Professional. "Akai" and "MPC" are trademarks of inMusic Brands, Inc. and are used here only to say what the plugin runs on.

How to build it from source: [BUILDING.md](BUILDING.md)
