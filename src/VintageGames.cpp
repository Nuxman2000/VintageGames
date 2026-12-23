// Vintage Games - classic games for the Q-Links, by Nuxman
//
// Game 1: Scope Tennis, game 2: Break Beat Box, game 3: Coast Run, game 5: Break Beat Box Duo ("duel_..."), game 6: Pinball ("pin_..."), game 4: Step Stack ("stack_..."). More games are planned: append their parameters at the END (order and
// ids are permanent), with the game's name in front of the id. Until 2.0.0 game 4 was Pentathlon; it lies in archiv/Pentathlon.
// Its parameters ("deca_...") have to stay, so that saved projects still fit; they do nothing. Step Stack (3.1.0) had its number, Beat Belt has it since 3.2.0;
// the parameters of Step Stack ("stack_...") do nothing either.
// All games lie on one page: "Page" (0 = start page, 1-6 = a game) says which of them is visible, because a plugin cannot
// open another page. The Q-Links turn 16 neutral parameters "Knob 1-16", which followKnobs() hands on to the visible game.
//
// How a game can run inside an MPC plugin: a plugin cannot draw on the screen, but the
// MPC redraws a control whenever the PLUGIN changes one of its parameters. So the game
// runs in process(), and its picture is made of parameters:
//   ball      page SCOPE TENNIS : an XY pad, "Ball X" / "Ball Y" move its puck
//             ("Column 1-40" belonged to the page BLOCK, gone since 1.7.1; the parameters have to stay)
//   paddles   film strips with 123 positions, "Show Left" / "Show Right"
//   scores    film strips with the numbers 0-11
//   message   a film strip with the texts
//
// Signal flow:  knobs -> game (500 steps a second) -> display parameters (25-60 a second)
//                             \-> events -> square wave beeps -> Volume -> limiter -> output
//                                 Content/Coast Run.wav -> Music Volume -------^   (silent while the MPC's sequence plays)
//
// Break Beat Box (breakout_game.h) works the same way. Its picture:
//   balls, extras, trail   pucks of XY pads. The pads reach 100 pixels further to the right than the
//                          field, below the controls: that is where unused pucks are parked.
//   blocks                 80 small film strips, "Block 1-80" say what is in a cell. At most three
//                          of them change in one picture, so a new level builds itself up.
//   paddle                 film strips with 123 positions, one set for each size
// Coast Run (racer_game.h), a drive in the manner of the arcade machines of the eighties:
//   road       136 finished pictures (17 bends x 8 steps of movement) in six film strips, "Road 1-6";
//              only the strip chosen by "Road Strip" is visible, so that the MPC draws one large picture and not six
//   hills      a film strip with 100 positions; the sky stands still
//   cars       pucks of XY pads. A puck cannot change its picture, so there is one pad for every size
//              and colour; "Look" says which of them is visible
//   Gas is pitch bend upwards (a wheel or strip that springs back is a pedal) or a pad held down.
// Break Beat Box Duo (duel_game.h): like Break Beat Box, but the paddles are pucks, too. Each player chooses a control by
// moving it: a tap on the field PLAYER switches "Ask Player" on, and the first thing that moves becomes "Control".
// Eight parameters "Duel Knob" lie on the Q-Links of this page, two more under the halves of the field.
// Pinball (pinball_game.h, table BEAT MACHINE; its plan is art/pinball_table.py):
//   balls      one XY pad for every ball, size and level; "Ball Look" says which one is visible. The table is leaned back: the ball
//              rolls on the flat plan, tilted() gives its place and size in the picture
//   the rest   film strips: flippers, bumpers, slingshots, targets, letters, the label of the record, tape reels, meters
//   beat       the track of beat.h grows with the shots (Game::layers), a new layer begins with a bar. The tune always runs along
//              silently: a hit opens it for two beats, a ramp for two bars. The bumpers sound on the next sixteenth. While the MPC
//              plays, all this runs in step with it, else in the tempo of the style. It has its own volume.
//   V I B E    the record is scratched for one bar without the beat, then 20 seconds of double points with the whole tune
//   Unused, but they have to stay: "Beat", "Task", "Spinner", "Ramp Switch", "Beat Row", "High Ball", "Cassette".
// Beat Belt (belt_game.h): coloured pads roll down four belts, one at a time, a sled with three stacks catches them; any pad turns the
// order of the stacks.
//   pad        one XY pad for each belt, colour and size. "Belt Down" and "Belt Side" say how far it is, "Belt Pad 1-4" colour and size.
//              "Belt Pad 5-20" are unused since 3.3.0, but they have to stay.
//   sled       one parameter moves the sled and everything on it
//   sound      each colour is an instrument of the track of beat.h: it plays for 45 seconds after a figure. A soft hi-hat always runs.
// The game whose START button or paddle was touched
// last is the active one ("Game"): the pads and the strip belong to it, the other one pauses.
//
// "Left" and "Right" are only what the players turn. What is shown is a separate
// parameter, because the computer can move a paddle too and the knob can have a gear.
//
// The paddles also follow the mod wheel (CC 1) and pitch bend, from the MPC's touch strip or
// from a MIDI keyboard: "Wheels" says which one moves which paddle. With the mod wheel the paddle
// goes where the wheel is. "Strip Feel" is for pitch bend: like a touchpad (Fine, Medium: the
// MOVEMENT of the finger counts, slow = precise, fast = far) or Direct, like the mod wheel. Strip or knob: whichever moved last leads. The strip of the MPC Live III sends pitch
// bend in its mode Pitch Bend, and the middle (-1 or 0) when the finger lifts: the middle is
// therefore ignored, so that the paddle stays where it was.

#include "mpc_plugin.h"
#include "dsp/wav.h"
#include "pong_game.h"
#include "breakout_game.h"
#include "racer_game.h"
#include "duel_game.h"
#include "pinball_game.h"
#include "belt_game.h"
#include "beat.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <vector>

namespace {

constexpr int kOldExtras = 6;       // Break Beat Box had six extras when its parameters got their numbers

enum ParamIndex
{
    kVolume = 0,    // dB, harmless for the host's parameter-0 nudge
    kLeft,          // left knob, 0-100 % (100 = top)
    kPlayers,       // 1 Player / 2 Players / Demo
    kSpeed,         // speed of the ball
    kRight,         // right knob, 0-100 %
    kLevel,         // how good the computer is
    kGear,          // how far a paddle moves for one turn of the knob
    kRate,          // pictures per second
    kRun,           // START / PAUSE button; switched off by the plugin when a game is over
    // --- from here on written by the plugin only
    kBallX, kBallY, // 0-1, y upwards as the XY pad wants it
    kShowLeft, kShowRight,
    kScoreLeft, kScoreRight,
    kMessage,
    kColumn0,
    kNumColumns = 40,
    // --- since 1.1.0
    kWheels = kColumn0 + kNumColumns,   // which paddle mod wheel and pitch bend move
    // --- since 1.1.1, written by the plugin
    kMidiSeen,                          // what arrives from the strip or the wheels (see MidiSeen)
    // --- since 1.2.0
    kStripFeel,                         // Fine / Medium / Direct
    // --- since 1.3.0: Break Beat Box
    kGame,                              // Scope Tennis / Break Beat Box: which one the pads play
    kBoBest,                            // best score, saved with the project
    kBoPaddle,                          // the knob, 0-100 % (100 = top)
    kBoSpeed,
    kBoEffects,                         // trail and bursting blocks
    kBoRun,                             // START / PAUSE; also off while a ball waits for its start
    // written by the plugin only
    kBoScore, kBoLevel, kBoLives, kBoMessage,
    kBoPad, kBoSize, kBoGlue,           // position, size and colour of the paddle
    kBoExtra, kBoTime,                  // which extra works, how much of its time is left
    kBoBall0,                           // x, y of three balls
    kBoDot0  = kBoBall0 + 2 * breakout::kBalls,         // x, y of five dots behind the ball
    kNumDots = 5,
    kBoCap0  = kBoDot0 + 2 * kNumDots,                  // x, y of six extras
    kBoCell0 = kBoCap0 + 2 * kOldExtras,
    // --- since 1.4.0: Coast Run
    kRaBest = kBoCell0 + breakout::kCells,
    kRaSteer,                           // the knob, 0-100 % (100 = right)
    kRaTraffic,                         // number of cars
    kRaMode,                            // steering: Direct (place on the road) / Wheel (like a steering wheel)
    kRaRun,
    // written by the plugin only
    kRaScore, kRaTime, kRaStage, kRaSpeed, kRaPedal, kRaWay, kRaMessage,
    kRaRoad0,                           // six strips
    kNumRoads = 6,
    kRaHills = kRaRoad0 + kNumRoads,
    kRaX, kRaY, kRaLook,                // your own car: middle of the picture, 0-2 = left, straight, right
    kRaCar0,                            // x, y, look of the others, the furthest first
    // --- since 1.4.1
    kRaStrip = kRaCar0 + 3 * racer::kCars,      // which road strip is visible
    kRaDetail,                          // the road moves with every picture (Full) or every second one (Half)
    // --- since 1.5.0
    kRaScene,                           // landscape: coast, country, winter night
    kRaGateX, kRaGateY, kRaGate,        // the banner across the road; look 0 = none, sizes of START, sizes of CHECKPOINT
    // --- since 1.6.0: Decathlon. Unused since the game was taken out, up to kDePower
    kDeEvent,                           // which discipline, or all of them
    kDeRival,                           // how fast the other runner is
    kDeRun,
    kDeLearn,                           // on: the next three pads become run, run, action
    kDeBest,                            // best points of a whole contest
    kDeRec0,                            // records: hundredths of a second, centimetres, centimetres
    kDePad0 = kDeRec0 + 3,              // no longer used since 1.6.1: the MPC gives a pad a different note in every scale
    // written by the plugin only
    kDeScene = kDePad0 + 3, kDeStands,
    kDeX, kDeY, kDeLook,                // athlete
    kDeRivalX, kDeRivalY, kDeRivalLook,
    kDeSpearX, kDeSpearY, kDeSpear,     // javelin; look 0 = none, 1-27 = -65 to 65 degrees
    kDeMark0,                           // x and look of five lines on the ground
    kDeHalf = kDeMark0 + 2 * 5,         // always 0.5, the y of the marks
    kDeGauge, kDeSpeed,
    kDeLight0,                          // the 16 pads on the screen
    kDeMessage = kDeLight0 + 16, kDeTitle, kDeHint, kDeNow, kDePoints, kDeRecord,
    // --- since 1.6.1
    kDeNote0,                           // the notes of the three pads + 1, 0 = not known yet
    kDeManX = kDeNote0 + 3, kDeMan,     // the starter; look 0 = none, waiting, arm up, shot, smoke
    // --- since 1.6.2
    kDeJumpX, kDeJumpY, kDeJumper,      // the long jumper in clothes of his own
    kDeOther0,                          // x, y, look of two more rivals
    // --- since 1.7.0
    kDeRec3 = kDeOther0 + 6,            // records of the hurdles and the discus
    kDeHurdle0 = kDeRec3 + 2,           // x, look of four hurdles; look 0 = none, 1 = standing, +1 = mine fallen, +2 = the rival's fallen
    kNumHurdles = 4,
    kDeBarX = kDeHurdle0 + 2 * kNumHurdles, kDeBar, kDePower,       // discus: (unused); meter 0 = hidden, 1 = runs, 2 = green, 3 = too slow, 4 = too fast; per cent
    // Break Beat Box Duo
    kDuSource0,                         // what moves the paddle of player 1 and 2 (see DuelSource)
    kDuSpeed = kDuSource0 + 2, kDuWin, kDuExtras,
    kDuKnob0,                           // eight Q-Links and the two halves of the field
    kNumDuelKnobs = 10,
    // written by the plugin only
    kDuRun = kDuKnob0 + kNumDuelKnobs,
    kDuAsk0,                            // on: this player chooses a control now (also switched by a tap)
    kDuScore0 = kDuAsk0 + 2,
    kDuLast = kDuScore0 + 2, kDuMessage,
    kDuPad0,
    kDuSize0 = kDuPad0 + 2,
    kDuBall0 = kDuSize0 + 2,
    kDuDot0  = kDuBall0 + 2 * duel::kBalls,
    kDuCap0  = kDuDot0 + 2 * kNumDots,
    kDuCell0 = kDuCap0 + 2 * duel::kNumExtras,
    // --- since 1.8.0: start page and pinball
    kPage = kDuCell0 + duel::kCells,    // 0 = start page, 1 + game = this game
    kKnob0,                             // the 16 Q-Links
    kNumKnobs = 16,
    kPiBest = kKnob0 + kNumKnobs,
    kPiBalls, kPiSpeed, kPiBeat,        // 3 / 5 balls, speed of the table, drums on / off
    kPiRun, kPiLearn,
    kPiNote0,                           // the notes of the three pads + 1, 0 = not known yet
    // written by the plugin only
    kPiScore = kPiNote0 + 3, kPiBallNo, kPiMessage, kPiDots, kPiMult,
    kPiDo0,                             // unused since 2.0.0
    kPiLane0 = kPiDo0 + 4,
    kPiTarget0 = kPiLane0 + 3,          // 0 = up, 1 = falling, 2 = down
    kPiBumper0 = kPiTarget0 + 4,
    kPiSling0 = kPiBumper0 + 3,
    kPiFlip0 = kPiSling0 + 2,
    kPiDisc = kPiFlip0 + 2,
    kPiSpin0,
    kPiSwitch = kPiSpin0 + 2, kPiPlunger, kPiArrow, kPiSave, kPiTapeX, kPiTape,
    kPiPad0,
    kPiBall0 = kPiPad0 + 3,
    kPiHigh0 = kPiBall0 + 2 * pinball::kBalls,
    kPiStep = kPiHigh0 + 2 * pinball::kBalls,
    kPiRow0,                            // unused since 2.0.0
    // --- since 1.9.0
    kMusic = kPiRow0 + 3,               // volume of the music, lowest = off
    // --- since 2.0.0: the pinball table with two levels
    kPiStyle, kPiBeatVol,               // style and volume of the track
    kPiTrack0,                          // each layer: 0 = locked, 1 = next, 2 = plays; + 3 in the second style
    kPiMagnet0 = kPiTrack0 + pinball::kLayers,
    // --- since 3.0.0: the leaned table with the small room
    kPiVibe0 = kPiMagnet0 + 2,          // letters V I B E: dark, lit, just hit
    kPiDrum0 = kPiVibe0 + 4,            // bumpers TOM and CONGA
    kPiLook0 = kPiDrum0 + 2,            // each ball: 0 = none, 1-4 = its size, 5-8 = the same above the ramps
    kPiReel  = kPiLook0 + pinball::kBalls,      // the reels of the tape machine
    kPiMeter0,                          // six meters
    kPiParty = kPiMeter0 + pinball::kLayers,    // warm light during the party
    kPiBonus,                           // 1x 2x 4x 6x, the same doubled
    kPiSmoke,                           // since 3.1.0: the smoke of the cigarette
    // Step Stack was here in 3.1.0: unused, but they have to stay
    kOldStack0,
    // --- since 3.2.0: Beat Belt
    kBeBest = kOldStack0 + 246,
    kBeSpeed,
    kBeStyle,
    kBeBeatVol,
    kBeMove,
    kBeRun,
    kBeScore,
    kBeLevel,
    kBeRows,
    kBeMessage,
    kBeDown,                            // the way of the pad down the belt: 1 to 0
    kBeSide,                            // the same, 0 to 1
    kBeSledX,
    kBeFall,                            // the pad that falls from the edge, 1 to 0
    kBeTile0,                           // the pad on each belt: 0 = none, 1 + colour * sizes + size; then 16 unused ones
    kBeDrop0 = kBeTile0 + 20,
    kBePile0 = kBeDrop0 + belt::kLanes, // left stack from the bottom, middle stack: 0 = none, 1-4 = colour, 5 = joker, 6 = white
    kBeLife0 = kBePile0 + 2 * belt::kMost,      // how long each instrument still plays
    kBeParty = kBeLife0 + belt::kColours,       // all four play
    // --- since 3.3.0
    kBeMisses,
    kBeCombo,
    kBePileRight0,                      // the third stack
    // --- since 3.4.0
    kBeNext = kBePileRight0 + belt::kMost,      // the pad in the window NEXT: 0 = none, 1-4 = colour, 5 = joker
    kBeGears,                           // the big gears turn while the game runs, 0-23
    kBeLamps,                           // so many pads were missed, 4 = the red lamp is dark for a moment
    kBeWheel0,                          // the gear of each instrument: 0 = stands still, 1-18 = turns
    kBeEnd = kBeWheel0 + belt::kColours - 1,
    // --- since 3.5.0: the laser of Break Beat Box and its backgrounds
    kBoField,                           // background 0-7
    kBoLaser,                           // the paddle carries its guns
    kBoShown,                           // which extra works, laser included ("Extra" knows only the first six)
    kBoCapLaser,                        // x, y of the falling extra
    kBoShot0 = kBoCapLaser + 2,         // for each pair of beams: x, y and y, visible and visible
    kBoShotEnd = kBoShot0 + 5 * breakout::kShots - 1,
    // --- since 3.6.0: Scope Tennis on the tube of an oscilloscope, Coast Run in an arcade machine
    kPoDot0,                            // x, y of five dots behind the ball
    kPoTrail = kPoDot0 + 2 * kNumDots,  // are they visible
    kRaDigit0,                          // time (2 digits), score (6), best (6), stage (2), speed (3): 0 = dark, else digit + 1
    kRaDigitEnd = kRaDigit0 + 18,
    // --- since 3.8.0: help
    kHelp,                              // the card "HOW TO PLAY" lies over the field
    kHelpAsk,                           // "?" on a tile was touched: 1 + game
    kHelpSeen,                          // one bit for each game: its card has been shown
    kNumParams
};

constexpr int kPadSteps = 122;      // paddle positions 0..122, must match art/make_skin.py
constexpr int kRows     = 26;       // rows of 20 pixels on page BLOCK
constexpr float kTickSeconds = 0.002f;

enum MidiSeen { kSeenNone = 0, kSeenMod, kSeenBend, kSeenOther };

enum Message { kMsgNone = 0, kMsgStart, kMsgPause, kMsgLeftWins, kMsgRightWins, kMsgTap };
enum BoMessage { kBoNone = 0, kBoStart, kBoPause, kBoNext, kBoClear, kBoOver, kBoTap, kNumBoMessages };

constexpr float kPuckW = 1100.0f;       // width of the XY pads of Break Beat Box, must match art/make_skin.py
constexpr float kBallPic = 26.0f, kDotPic = 14.0f;              // sizes of these pictures
constexpr float kParkX = 1.0f, kParkY = 52.0f / 520.0f;
constexpr float kShotW = 44.0f, kShotH = 20.0f;                 // picture of a laser beam
constexpr int   kTimeSteps = 32;        // length of the bar "time left"
// Coast Run, must match art/racer_skin.py
enum RaMessage { kRaNone = 0, kRaStart, kRaPause, kRaCheck, kRaOver, kRaTap, kNumRaMessages };
constexpr int   kBends = 17, kSteps = 8, kStripFrames = 23;     // road pictures; frames of one strip
constexpr float kRaPadTop = 204.0f, kRaPadH = 316.0f;           // the XY pads of the cars inside the field
constexpr int   kSizes = 9, kColours = 3;
constexpr float kSize[kSizes] = { 8, 11, 16, 23, 33, 48, 69, 99, 141 };         // widths of a car
constexpr float kOwnSize = 150.0f, kOwnBottom = 506.0f;
constexpr int   kHillSteps = 125, kPedalMiddle = 10, kWaySteps = 40;
constexpr int   kScenes = 3, kGates = 24;                       // landscapes; sizes of a banner: 40 x 1.15^n wide
// Break Beat Box Duo, must match art/duel_skin.py
enum DuelSource { kFromKnob = 0, kFromMod = 8, kFromBend, kFromFinger, kNumSources = kFromFinger + 2 };
enum DuMessage { kDuNone = 0, kDuTap, kDuStart, kDuPause, kDuWins, kDuAsks = kDuWins + 2, kNumDuMessages = kDuAsks + 2 };
constexpr float kDuPadX = -100.0f, kDuPadW = 1200.0f;           // the XY pads reach beyond the field on both sides
// Pinball, must match art/pinball_skin.py
enum PiMessage { kPiNone = 0, kPiTap, kPiGo, kPiPause, kPiOver, kPiLearn1, kPiStrange = kPiLearn1 + 3, kNumPiMessages };
enum PiText { kTextName = 0, kTextPull, kTextTarget, kTextTargets, kTextLane, kTextLanes, kTextRamp, kTextOrbit, kTextTunnel, kTextLock, kTextMulti,
              kTextJackpot, kTextSaved, kTextLost, kTextTilt, kTextOver, kTextRecord, kTextCareful, kTextMagnet, kTextWon, kTextGoal = kTextWon + 6,
              kTextJackpots = kTextGoal + 10, kTextLetter, kTextVibe, kTextTube, kNumPiTexts };     // goals: one text for each hit that is still missing
constexpr float kPiPuck = 32.0f, kPiLift = 4.0f;                // size of the picture of a ball; how far it stands above the floor
constexpr int   kBallSizes = 4, kReelSteps = 24, kSmokeSteps = 20, kFlipSteps = 8, kDiscSteps = 24, kNumPages = 7;
// What the Q-Links 1-16 turn on the page of a game, -1 = nothing. 13, 9, 5, 1 = first column from the top
constexpr int   kKnobs[kNumPages][kNumKnobs] = {
    { -1, -1, -1, -1, -1, -1, -1, -1, kMusic, -1, -1, -1, kVolume, -1, -1, -1 },
    { kRight, kVolume, -1, -1, kSpeed, kRate, -1, -1, kPlayers, kGear, kWheels, -1, kLeft, kLevel, kStripFeel, -1 },
    { kBoPaddle, -1, -1, -1, kStripFeel, -1, -1, -1, kBoSpeed, -1, -1, -1, kVolume, kBoEffects, -1, -1 },
    { kRaSteer, kRaMode, -1, -1, kRaTraffic, kRaDetail, -1, -1, kMusic, -1, -1, -1, kVolume, -1, -1, -1 },
    { kBeMove, -1, -1, -1, kBeStyle, -1, -1, -1, kBeBeatVol, -1, -1, -1, kVolume, kBeSpeed, -1, -1 },
    { kDuKnob0 + 3, kVolume, -1, kDuKnob0 + 7, kDuKnob0 + 2, kDuExtras, -1, kDuKnob0 + 6, kDuKnob0 + 1, kDuWin, -1, kDuKnob0 + 5, kDuKnob0, kDuSpeed, -1, kDuKnob0 + 4 },
    { kPiSpeed, -1, -1, -1, kPiStyle, -1, -1, -1, kPiBeatVol, -1, -1, -1, kVolume, kPiBalls, -1, -1 } };
constexpr int   kBelt = 3, kBeMost = 9999999, kLifeSteps = 12;   // Beat Belt: its number in "Game"; best score; lamps of an instrument
enum BeMessage { kBeNone = 0, kBeTap, kBeGo, kBePause, kBeOver, kNumBeMessages };
constexpr int   kGearSteps = 24, kWheelSteps = 18;              // pictures of the gears, must match art/belt_skin.py
constexpr int   kPadSizes = 10;                                 // pictures of a pad on its way, must match art/belt_skin.py
constexpr float kBeltFar = 0.48f;                               // how wide a belt is at the far end, front = 1: also there
constexpr int   kPinOrder[3] = { 0, 2, 1 };                     // the pinball asks for left flipper, ball, right flipper: pads 1, 2, 3
constexpr float kLoudest = 2.0f;        // Volume = 0 dB; the limiter catches what gets too loud
constexpr double kIntroPart = 0.2;      // Coast Run.wav: 2 bars of introduction, then 8 that repeat (art/music.py)
constexpr int   kBurst = 12;            // frames of a cell after kGold: the block bursts

} // namespace

class VintageGames : public mpc::Plugin
{
public:
    VintageGames() : mpc::Plugin(makeInfo())
    {
        addParam(mpc::floatParam("volume", "Volume", -40.0f, 0.0f, -12.0f, "dB", 0));
        addParam(mpc::floatParam("pong_left", "Left", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(mpc::choiceParam("pong_players", "Players", { "1 Player", "2 Players", "Demo" }, 0));
        addParam(mpc::choiceParam("pong_speed", "Ball", { "Slow", "Normal", "Fast", "Turbo" }, 1));
        addParam(mpc::floatParam("pong_right", "Right", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(mpc::choiceParam("pong_level", "Computer", { "Easy", "Medium", "Hard" }, 1));
        addParam(mpc::choiceParam("pong_gear", "Gear", { "1x", "1.5x", "2x", "3x" }, 2));
        addParam(mpc::choiceParam("pong_rate", "Pictures", { "25 / s", "30 / s", "40 / s", "60 / s" }, 2));
        show(mpc::choiceParam("pong_run", "Run", { "Off", "On" }, 0));
        show(mpc::floatParam("pong_ballx", "Ball X", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::floatParam("pong_bally", "Ball Y", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::intParam("pong_showleft", "Show Left", 0, kPadSteps, 61));
        show(mpc::intParam("pong_showright", "Show Right", 0, kPadSteps, 61));
        show(mpc::intParam("pong_scoreleft", "Score Left", 0, pong::kWinScore, 0));
        show(mpc::intParam("pong_scoreright", "Score Right", 0, pong::kWinScore, 0));
        show(mpc::intParam("pong_message", "Message", 0, 5, kMsgStart));
        for (int c = 0; c < kNumColumns; ++c)
        {
            const std::string n = std::to_string(c + 1);
            show(mpc::intParam(("pong_column" + n).c_str(), ("Column " + n).c_str(), 0, kRows, c == 20 ? 14 : 0));
        }
        addParam(mpc::choiceParam("pong_wheels", "Wheels", { "Mod L Bend R", "Mod R Bend L", "Both Left", "Both Right", "Off" }, 2));
        show(mpc::intParam("pong_midi", "Strip Input", 0, 3, 0));
        addParam(mpc::choiceParam("pong_strip", "Strip Feel", { "Fine", "Medium", "Direct" }, 0));
        addBreakoutParams();
        addRacerParams();
        addDecathlonParams();
        addDuelParams();
        addPinballParams();
        addParam(mpc::floatParam("vintage_music", "Music", -40.0f, 0.0f, -10.0f, "dB", 0));
        addParam(mpc::choiceParam("pin_style", "Style", { "Boom Bap", "Electro" }, 0));
        addParam(mpc::floatParam("pin_beatvol", "Beat Volume", -40.0f, 0.0f, -10.0f, "dB", 0));
        for (int i = 1; i <= pinball::kLayers; ++i) show(mpc::intParam(("pin_track" + std::to_string(i)).c_str(), ("Track " + std::to_string(i)).c_str(), 0, 5, i == 1 ? 1 : 0));
        for (int i = 1; i <= 2; ++i) show(mpc::intParam(("pin_magnet" + std::to_string(i)).c_str(), ("Magnet " + std::to_string(i)).c_str(), 0, 1, 1));
        addLoungeParams();
        addBeltParams();
        addLaserParams();
        addDeviceParams();
        //                               vol  left pl sp right lv gear
        addGame("Scope Tennis 1 Player",     0, { -12, 50, 0, 1, 50, 1, 2 });
        addGame("Scope Tennis 2 Players",    0, { -12, 50, 1, 1, 50, 1, 2 });
        addGame("Scope Tennis Hard Match",   0, { -12, 50, 0, 2, 50, 2, 2 });
        addGame("Scope Tennis Demo",         0, { -12, 50, 2, 1, 50, 2, 2 });
        addGame("Break Beat Box",          1, { -12, 50, 0, 1, 50, 1, 2 });
        addGame("Coast Run",         2, { -12, 50, 0, 1, 50, 1, 2 });
        addGame("Break Beat Box Duo",  4, { -12, 50, 0, 1, 50, 1, 2 });
        addGame("Pinball",           5, { -12, 50, 0, 1, 50, 1, 2 });
        addGame("Beat Belt",         kBelt,  { -12, 50, 0, 1, 50, 1, 2 });
    }

    void prepare(double sampleRate, int) override
    {
        sr_ = (float)sampleRate;
        tickSamples_ = (int)(sr_ * kTickSeconds);
        if (tickSamples_ < 1) tickSamples_ = 1;
        engineSmooth_ = 1.0f - std::exp(-1.0f / (0.04f * sr_));
        engineTone_ = 1.0f - std::exp(-6.2832f * 900.0f / sr_);
        hits_.prepare(sr_);
        lounge_.prepare(sr_);
        track_.prepare(sr_);
        scratch_.prepare(sr_);
        loadMusic();
        reset();
    }

    // Also runs right after a project was loaded: always begin with a stopped game.
    void reset() override
    {
        quiet_ = (int)(0.25f * sr_);     // leave the loaded values alone for a moment
        game_ = pong::Game();
        beepLeft_ = 0;
        fanfare_ = 0;
        running_ = false;
        touch_ = Touch();
        bo_ = breakout::Game();
        boRunning_ = false;
        tune_ = nullptr;
        slide_ = 0.0f;
        best_ = std::max(best_, getInt(kBoBest));
        for (int s = 0; s < kPaddles; ++s)
        {
            knob_[s] = get(knobIndex(s)) * 0.01f;
            wheel_[s] = -1.0f;
            pad(s) = 1.0f - knob_[s];
        }
        bo_.carry();
        ra_ = racer::Game();
        raRunning_ = false;
        std::fill(held_, held_ + 128, false);
        pedal_ = checkLeft_ = 0.0f;
        raBest_ = std::max(raBest_, getInt(kRaBest));
        du_ = duel::Game();
        duRunning_ = false;
        duAsk_ = -1;
        for (int i = 0; i < kNumDuelKnobs; ++i) duKnob_[i] = get(kDuKnob0 + i) * 0.01f;
        duWheel_[0] = duWheel_[1] = -1.0f;
        pi_ = pinball::Game();
        piRunning_ = false;
        piLearn_ = piStrange_ = 0;
        piStrangeLeft_ = dotsLeft_ = 0.0f;
        dots_ = dotsRank_ = 0;
        hits_.silence();
        lounge_.silence();
        quietTrack();
        beatTaste_ = 0.0f;
        piBest_ = std::max(piBest_, getInt(kPiBest));
        be_ = belt::Game();
        beRunning_ = beKnown_ = false;
        beWait_ = beCombo_ = beTurn_ = 0.0f;
        beBest_ = std::max(beBest_, getInt(kBeBest));
    }

    // The scores as on the old machines, with zeros in front
    bool formatValue(int i, float v, std::string& out) override
    {
        char text[16];
        if ((i == kMusic || i == kPiBeatVol || i == kBeBeatVol) && v < -39.5f) { out = "OFF"; return true; }
        if (i == kRaSteer)
        {
            const int s = (int)std::lround(steering() * 100.0f);
            if (s == 0) out = "CENTRE";
            else { std::snprintf(text, sizeof text, "%s %d", s < 0 ? "LEFT" : "RIGHT", std::abs(s)); out = text; }
            return true;
        }
        if (i == kPiScore || i == kPiBest || i == kBeScore || i == kBeBest)
        {
            const int n = i >= kBeBest ? (int)std::lround(v) : (int)std::lround(v / 10.0f) * 10;
            if (n >= 1000000) std::snprintf(text, sizeof text, "%d %03d %03d", n / 1000000, n / 1000 % 1000, n % 1000);
            else if (n >= 1000) std::snprintf(text, sizeof text, "%d %03d", n / 1000, n % 1000);
            else std::snprintf(text, sizeof text, "%d", n);
            out = text;
            return true;
        }
        if (i != kBoScore && i != kBoBest && i != kRaScore && i != kRaBest) return false;
        std::snprintf(text, sizeof text, "%06d", (int)std::lround(v));
        out = text;
        return true;
    }

    void process(mpc::ProcessContext& ctx) override
    {
        const int n = ctx.numFrames;
        clock_ += (uint32_t)n;
        if (quiet_ > 0)
        {
            quiet_ -= n;
            if (quiet_ > 0) return;
            tell(kRun, 0.0f);                       // a project saved during a game opens stopped
            tell(kBoRun, 0.0f);
            tell(kRaRun, 0.0f);
            tell(kDuRun, 0.0f);
            tell(kDuAsk0, 0.0f);
            tell(kDuAsk0 + 1, 0.0f);
            tell(kPiRun, 0.0f);
            tell(kPiLearn, 0.0f);
            tell(kBeRun, 0.0f);
            tell(kHelp, 0.0f);
            tell(kHelpAsk, 0.0f);
            // A program was chosen: open its game. A project that was saved on the start page opens there.
            page_ = mpc::clamp(getInt(kPage), 0, kNumPages - 1);
            if (page_ > 0 || (pageKnown_ && pageGame_ != getInt(kGame))) page_ = getInt(kGame) + 1;
            tell(kPage, (float)page_);
            pageGame_ = getInt(kGame);
            pageKnown_ = true;
            takeKnobs();
            heardVolume_ = get(kVolume);
            heardMusic_ = get(kMusic);
            heardGame_ = -1;
            untilShow_ = 0;
        }

        // Any pad or key starts the game, ends a pause and starts the next game
        for (int i = 0; i < ctx.numMidiEvents; ++i)
        {
            const mpc::MidiEvent& m = ctx.midi[i];
            if (m.isNoteOn() || m.isNoteOff()) held_[m.note() & 127] = m.isNoteOn();
            else if (m.isAllNotesOff()) std::fill(held_, held_ + 128, false);
            if (m.isNoteOn() && getBool(kHelp)) { tell(kHelp, 0.0f); continue; }          // closes the card, the next one plays
            if (getInt(kGame) == 5 && (m.isNoteOn() || m.isNoteOff())) { pinballPad(m.note(), m.isNoteOn()); continue; }
            if (getInt(kGame) == kBelt && m.isNoteOn())         // any pad: starts, then turns the order of the stacks
            {
                if (!getBool(kBeRun)) { if (beWait_ <= 0.0f) tell(kBeRun, 1.0f); }
                else if (beRunning_) { lounge_.air(0.8f, 0.04f, 0.30f, 0.12f); beltEvents(be_.turn()); }
                continue;
            }
            if (getInt(kGame) == 4 && duelMidi(m, clock_ + (uint32_t)m.sampleOffset)) continue;
            if (m.isNoteOn() && getInt(kGame) == 2)
            {
                // The pad that starts the drive is the gas pedal, pads with lower notes brake
                if (!getBool(kRaRun) && ra_.lock <= 0.0f) { gasNote_ = m.note(); tell(kRaRun, 1.0f); }
            }
            else if (m.isNoteOn() && getInt(kGame) == 1)
            {
                if (getBool(kBoRun))
                {
                    bo_.launch();                                       // lets go of a sticking ball
                    if (boRunning_ && bo_.shoot() && tune_ == nullptr) { startBeep(1900.0f, 0.08f, 0.5f, 0.9f); slide_ = -15000.0f; }
                }
                else if (bo_.wait <= 0.0f) tell(kBoRun, 1.0f);
            }
            else if (m.isNoteOn() && !getBool(kRun)) tell(kRun, 1.0f);
            else if (m.isController() && m.controller() == 1)
            {
                saw(kSeenMod);
                if (getInt(kGame) != 5) wheelMoved(false, (float)m.controllerValue() / 127.0f, clock_ + (uint32_t)m.sampleOffset);
            }
            else if (m.isPitchBend())
            {
                saw(kSeenBend);
                const int bend = m.pitchBend();
                pedal_ = bend < -1 || bend > 0 ? (float)bend / 8191.0f : 0.0f;
                if (getInt(kGame) >= 2 && getInt(kGame) != kBelt) continue;   // the gas pedal of Coast Run, not a paddle
                if (bend < -1 || bend > 0) wheelMoved(true, (float)(bend + 8192) / 16383.0f, clock_ + (uint32_t)m.sampleOffset);
                else touch_.down = false;        // the finger was lifted
            }
            else if (m.isController() && !m.isAllNotesOff()) saw(kSeenOther);
        }

        followPage();
        followKnobs((float)n / sr_);

        const bool boRun = getBool(kBoRun);
        if (boRun && !boRunning_)
        {
            activate(1);
            if (bo_.state == breakout::State::Idle || bo_.state == breakout::State::Over)
            {
                bo_.seed ^= clock_;                     // every game is different
                bo_.newGame();
            }
            if (bo_.state == breakout::State::Ready) bo_.launch();
        }
        boRunning_ = boRun;

        const bool raRun = getBool(kRaRun);
        if (raRun && !raRunning_)
        {
            activate(2);
            if (ra_.state != racer::State::Drive)
            {
                ra_.seed ^= clock_;
                ra_.newGame();
                musicAt_ = 0.0;
            }
        }
        raRunning_ = raRun;
        followDuel();
        followPinball();
        followBelt();
        followTrack(ctx.transport);

        bool run = getBool(kRun);
        if (run && !running_) activate(0);
        else if (run && getInt(kGame) != 0) { tell(kRun, 0.0f); run = false; }       // Break Beat Box was started
        if (run && !running_ && (game_.state == pong::State::Idle || game_.state == pong::State::Over))
        {
            game_.seed ^= clock_;                   // every game is different
            game_.newGame();
        }
        running_ = run;

        readKnobs();
        followWheels((float)n / sr_);
        readDuelKnobs((float)n / sr_);

        static const float kSpeeds[4] = { 400.0f, 540.0f, 700.0f, 900.0f };
        const float speed = kSpeeds[mpc::clamp(getInt(kSpeed), 0, 3)];
        const float boSpeed = boSpeedOf(kBoSpeed);
        const float gain = kLoudest * std::pow(10.0f, get(kVolume) / 20.0f);
        followMusic(ctx.transport, n);
        const float beatGain = 0.45f * kLoudest * beatWant_;
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : nullptr;

        for (int i = 0; i < n; ++i)
        {
            if (--untilTick_ <= 0)
            {
                untilTick_ = tickSamples_;
                if (running_) step(speed);
                stepBreakout(boSpeed);
                stepRacer();
                stepDuel(boSpeedOf(kDuSpeed));
                stepPinball();
                stepBelt();
            }
            const float s = (beep() + engine()) * gain, d = 0.55f * hits_.next() * gain;
            float mL = 0.0f, mR = 0.0f, bL, bR;
            track_.next(bL, bR);
            const float w = 0.85f * scratch_.next();
            float vL = 0.0f, vR = 0.0f;                         // bells and air of the pinball table
            lounge_.next(vL, vR);
            if (musicLevel_ > 0.0f || musicWant_ > 0.0f) music(mL, mR);
            if (outL != nullptr) outL[i] = limited(s * beepL_ + d + 1.3f * vL * gain + mL + (bL + w) * beatGain);
            if (outR != nullptr) outR[i] = limited(s * beepR_ + d + 1.3f * vR * gain + mR + (bR + w) * beatGain);
        }

        if (seenLeft_ > 0) { seenLeft_ -= n; if (seenLeft_ <= 0) seen_ = kSeenNone; }
        untilShow_ -= n;
        if (untilShow_ <= 0)
        {
            const int period = (int)(sr_ / kRates[mpc::clamp(getInt(kRate), 0, 3)]);
            untilShow_ += period;
            if (untilShow_ <= 0) untilShow_ = period;
            showAll();
            showBreakout();
            showRacer();
            showDuel();
            showPinball();
            showBelt((float)period / sr_);
        }
    }

    // Place on the flat plan -> place in the picture of the leaned table; returns the size there (1 at the player, kTiltFar at the
    // far end). The same formula as tilt() in art/pinball_table.py.
    static float tilted(float x, float y, float& px, float& py)
    {
        using namespace pinball;
        const float v = 1.0f - y / kFieldH, s = 1.0f / (1.0f + v * (1.0f / kTiltFar - 1.0f));
        px = kFieldW * 0.5f + (x - kFieldW * 0.5f) * s;
        py = kFieldH * (1.0f - v * s / kTiltFar);
        return s;
    }
    // The MPC keeps the whole puck inside its pad: 0 and 1 are not the middle, but the edge of the puck at the edge of the pad
    static float puckAt(float middle, float size) { return mpc::clamp((middle - 0.5f * kPiPuck) / (size - kPiPuck), 0.0f, 1.0f); }

private:
    // Paddles: 0 = left, 1 = right (Scope Tennis), 2 = Break Beat Box, 3 = the steering of Coast Run, 4 = the sled of Beat Belt (0 = right, 1 = left)
    static constexpr int kPaddles = 5;
    static constexpr float kRates[4] = { 25.0f, 30.0f, 40.0f, 60.0f };          // pictures a second
    static int knobIndex(int side) { return side == 0 ? kLeft : (side == 1 ? kRight : (side == 2 ? kBoPaddle : (side == 3 ? kRaSteer : kBeMove))); }
    static int gameOf(int side) { return side < 2 ? 0 : side - 1; }
    float& pad(int side) { return side < 2 ? game_.pad[side] : (side == 2 ? bo_.pad : (side == 3 ? steerPad_ : bePad_)); }
    float steering() const { return 1.0f - 2.0f * steerPad_; }          // -1 = left, 1 = right

    float boSpeedOf(int index) const
    {
        static const float kSpeeds[4] = { 340.0f, 440.0f, 560.0f, 700.0f };
        return kSpeeds[mpc::clamp(getInt(index), 0, 3)];
    }

    void addRacerParams()
    {
        using namespace racer;
        show(mpc::intParam("coast_best", "Best Drive", 0, 999999, 0));
        addParam(mpc::floatParam("coast_steer", "Steering", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(mpc::choiceParam("coast_traffic", "Traffic", { "None", "Few", "Normal", "Heavy" }, 2));
        addParam(mpc::choiceParam("coast_mode", "Steer Mode", { "Direct", "Wheel" }, 0));
        show(mpc::choiceParam("coast_run", "Run Coast", { "Off", "On" }, 0));
        show(mpc::intParam("coast_score", "Drive Score", 0, 999999, 0));
        show(mpc::intParam("coast_time", "Time", 0, 99, 0));
        show(mpc::intParam("coast_stage", "Stage", 1, 99, 1));
        show(mpc::intParam("coast_speed", "Speed", 0, 300, 0));
        show(mpc::intParam("coast_pedal", "Pedal", 0, 2 * kPedalMiddle, kPedalMiddle));
        show(mpc::intParam("coast_way", "Way", 0, kWaySteps, 0));
        show(mpc::intParam("coast_message", "Road Text", 0, kNumRaMessages - 1, kRaTap));
        for (int i = 0; i < kNumRoads; ++i)
            show(mpc::intParam(("coast_road" + std::to_string(i + 1)).c_str(), ("Road " + std::to_string(i + 1)).c_str(), 0, kStripFrames, 0));
        show(mpc::intParam("coast_hills", "Hills", 0, kHillSteps - 1, 0));
        show(mpc::floatParam("coast_x", "Car X", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::floatParam("coast_y", "Car Y", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::choiceParam("coast_look", "Car Look", { "Left", "Straight", "Right" }, 1));
        std::vector<std::string> looks;
        for (int i = 0; i <= kSizes * kColours; ++i) looks.push_back(std::to_string(i));
        for (int i = 1; i <= kCars; ++i)
        {
            const std::string id = "coast_car" + std::to_string(i), name = "Traffic " + std::to_string(i);
            show(mpc::floatParam((id + "x").c_str(), (name + " X").c_str(), 0.0f, 1.0f, 0.5f, "", 3));
            show(mpc::floatParam((id + "y").c_str(), (name + " Y").c_str(), 0.0f, 1.0f, 0.5f, "", 3));
            show(mpc::choiceParam((id + "look").c_str(), (name + " Look").c_str(), looks, 0));
        }
        std::vector<std::string> strips, gates;
        for (int i = 1; i <= kNumRoads * kScenes; ++i) strips.push_back(std::to_string(i));
        for (int i = 0; i <= 2 * kGates; ++i) gates.push_back(std::to_string(i));
        show(mpc::choiceParam("coast_strip", "Road Strip", strips, 0));
        addParam(mpc::choiceParam("coast_detail", "Road", { "Full", "Half" }, 0));
        show(mpc::choiceParam("coast_scene", "Landscape", { "Coast", "Country", "Winter" }, 0));
        show(mpc::floatParam("coast_gatex", "Banner X", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::floatParam("coast_gatey", "Banner Y", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::choiceParam("coast_gate", "Banner", gates, 0));
    }

    void addBreakoutParams()
    {
        using namespace breakout;
        addParam(mpc::choiceParam("vintage_game", "Game", { "Scope Tennis", "Break Beat Box", "Coast Run", "Step Stack", "Break Beat Box Duo", "Pinball" }, 0));
        show(mpc::intParam("breakout_best", "Best", 0, 999999, 0));
        addParam(mpc::floatParam("breakout_paddle", "Paddle", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(mpc::choiceParam("breakout_speed", "Ball Speed", { "Slow", "Normal", "Fast", "Turbo" }, 1));
        addParam(mpc::choiceParam("breakout_effects", "Effects", { "Off", "On" }, 1));
        show(mpc::choiceParam("breakout_run", "Run Break Beat Box", { "Off", "On" }, 0));
        show(mpc::intParam("breakout_score", "Score", 0, 999999, 0));
        show(mpc::intParam("breakout_level", "Level", 1, 99, 1));
        show(mpc::intParam("breakout_lives", "Lives", 0, kMaxLives, 3));
        show(mpc::intParam("breakout_message", "Text", 0, kNumBoMessages - 1, kBoTap));
        show(mpc::intParam("breakout_pad", "Show Paddle", 0, kPadSteps, 61));
        show(mpc::choiceParam("breakout_size", "Paddle Size", { "Normal", "Big" }, 0));
        show(mpc::choiceParam("breakout_glue", "Glue", { "Off", "On" }, 0));
        show(mpc::intParam("breakout_extra", "Extra", 0, kOldExtras, 0));
        show(mpc::intParam("breakout_time", "Time Left", 0, kTimeSteps, 0));
        puck("ball", "Ball", kBalls);
        puck("dot", "Dot", kNumDots);
        puck("extra", "Falling", kOldExtras);
        for (int c = 0; c < kCells; ++c)
        {
            const std::string n = std::to_string(c + 1);
            show(mpc::intParam(("breakout_block" + n).c_str(), ("Block " + n).c_str(), 0, kBurst + 1, bo_.cell[c]));
        }
    }

    void addLaserParams()
    {
        using namespace breakout;
        show(mpc::choiceParam("breakout_field", "Background", { "Level 1", "Level 2", "Level 3", "Level 4", "Level 5", "Level 6", "Level 7", "Level 8" }, 0));
        show(mpc::choiceParam("breakout_laser", "Laser", { "Off", "On" }, 0));
        show(mpc::intParam("breakout_shown", "Extra Shown", 0, kNumExtras, 0));
        show(mpc::floatParam("breakout_laserx", "Laser X", 0.0f, 1.0f, kParkX, "", 3));
        show(mpc::floatParam("breakout_lasery", "Laser Y", 0.0f, 1.0f, 1.0f - kParkY, "", 3));
        for (int i = 1; i <= kShots; ++i)
        {
            const std::string d = "breakout_shot" + std::to_string(i), n = "Beam " + std::to_string(i);
            show(mpc::floatParam((d + "x").c_str(), (n + " X").c_str(), 0.0f, 1.0f, kParkX, "", 3));
            show(mpc::floatParam((d + "y1").c_str(), (n + " Y1").c_str(), 0.0f, 1.0f, 1.0f - kParkY, "", 3));
            show(mpc::floatParam((d + "y2").c_str(), (n + " Y2").c_str(), 0.0f, 1.0f, 1.0f - kParkY, "", 3));
            show(mpc::choiceParam((d + "a").c_str(), (n + " Upper").c_str(), { "Off", "On" }, 0));
            show(mpc::choiceParam((d + "b").c_str(), (n + " Lower").c_str(), { "Off", "On" }, 0));
        }
    }

    void addDeviceParams()
    {
        for (int i = 1; i <= kNumDots; ++i)
        {
            const std::string n = std::to_string(i);
            show(mpc::floatParam(("pong_dot" + n + "x").c_str(), ("Scope Tennis Dot " + n + " X").c_str(), 0.0f, 1.0f, 0.5f, "", 3));
            show(mpc::floatParam(("pong_dot" + n + "y").c_str(), ("Scope Tennis Dot " + n + " Y").c_str(), 0.0f, 1.0f, 0.5f, "", 3));
        }
        show(mpc::choiceParam("pong_trail", "Scope Tennis Trail", { "Off", "On" }, 0));
        for (int i = kRaDigit0; i <= kRaDigitEnd; ++i)
            show(mpc::intParam(("coast_digit" + std::to_string(i - kRaDigit0 + 1)).c_str(), ("Digit " + std::to_string(i - kRaDigit0 + 1)).c_str(), 0, 10, 0));
        show(mpc::choiceParam("help", "Help", { "Off", "On" }, 0));
        show(mpc::choiceParam("help_ask", "Help Ask", { "None", "Scope Tennis", "Break Beat Box", "Coast Run", "Beat Belt", "Break Beat Box Duo", "Pinball" }, 0));
        show(mpc::intParam("help_seen", "Help Seen", 0, 63, 0));
    }

    void puck(const char* id, const char* name, int count)
    {
        for (int i = 1; i <= count; ++i)
        {
            const std::string n = std::to_string(i), d = std::string("breakout_") + id + n, t = std::string(name) + " " + n;
            show(mpc::floatParam((d + "x").c_str(), (t + " X").c_str(), 0.0f, 1.0f, kParkX, "", 3));
            show(mpc::floatParam((d + "y").c_str(), (t + " Y").c_str(), 0.0f, 1.0f, 1.0f - kParkY, "", 3));
        }
    }

    // A program chooses the game too. It ends before "Best", so that it does not wipe out the best score.
    void addGame(const char* name, int game, std::vector<float> values)
    {
        for (int i = (int)values.size(); i < kGame; ++i) values.push_back(param(i).def);
        values.push_back((float)game);
        addProgram(name, values);
    }

    void activate(int game)
    {
        if (getInt(kGame) == game) return;
        tell(kGame, (float)game);
        if (game != 0) { tell(kRun, 0.0f);   running_ = false; }
        if (game != 1) { tell(kBoRun, 0.0f); boRunning_ = false; }
        if (game != 2) { tell(kRaRun, 0.0f); raRunning_ = false; }
        if (game != 4) { tell(kDuRun, 0.0f); duRunning_ = false; stopAsking(); }
        if (game != 5) { tell(kPiRun, 0.0f); piRunning_ = false; }
        if (game != kBelt) { tell(kBeRun, 0.0f); beRunning_ = false; }
        if (game != 5) stopPinLearning();
    }

    // --- Music: a finished recording. The drive of Coast Run plays it; it is silent while the MPC plays its own.
    void loadMusic()
    {
        if (!music_.empty()) return;
        dsp::WavData w;
        if (!dsp::loadWav(mpc::contentPath("Coast Run.wav"), w) || w.numChannels() < 2 || w.channels[0].size() < 1000) return;    // then without music
        const size_t frames = w.channels[0].size();
        music_.resize(2 * frames);
        for (size_t i = 0; i < frames; ++i)
            for (int c = 0; c < 2; ++c) music_[2 * i + (size_t)c] = (int16_t)std::lround(mpc::clamp(w.channels[(size_t)c][i], -1.0f, 1.0f) * 32767.0f);
        musicRate_ = (double)w.sampleRate;
    }

    void followMusic(const mpc::Transport& t, int n)
    {
        // A volume was turned: let it be heard, also on the start page and in a pause
        if (get(kVolume) != heardVolume_)
        {
            heardVolume_ = get(kVolume);
            if (getInt(kPage) == 0 && beepLeft_ <= 0) startBeep(660.0f, 0.07f, 0.8f, 0.8f);
        }
        if (get(kMusic) != heardMusic_) { heardMusic_ = get(kMusic); musicTaste_ = 2.5f; }
        if (musicTaste_ > 0.0f) musicTaste_ -= (float)n / sr_;
        const float v = get(kMusic);
        const bool on = !music_.empty() && v > -39.5f && !t.playing && (raRunning_ || musicTaste_ > 0.0f);
        musicWant_ = on ? std::pow(10.0f, v / 20.0f) : 0.0f;
        musicStep_ = musicRate_ / (double)sr_;
        musicFade_ = 1.0f / (0.3f * sr_);
    }

    void music(float& l, float& r)
    {
        if (musicLevel_ < musicWant_) musicLevel_ = std::fmin(musicWant_, musicLevel_ + musicFade_);
        else if (musicLevel_ > musicWant_) musicLevel_ = std::fmax(musicWant_, musicLevel_ - musicFade_);
        const size_t frames = music_.size() / 2;
        const size_t i = (size_t)musicAt_, intro = (size_t)((double)frames * kIntroPart + 0.5), j = i + 1 < frames ? i + 1 : intro;
        const float f = (float)(musicAt_ - (double)i), k = musicLevel_ / 32768.0f;
        l = ((float)music_[2 * i] * (1.0f - f) + (float)music_[2 * j] * f) * k;
        r = ((float)music_[2 * i + 1] * (1.0f - f) + (float)music_[2 * j + 1] * f) * k;
        musicAt_ += musicStep_;
        if (musicAt_ >= (double)frames) musicAt_ -= (double)(frames - intro);
    }

    // Untouched up to 0.7, then rounder and rounder, never above 1
    static float limited(float x)
    {
        const float a = std::fabs(x);
        if (a <= 0.7f) return x;
        const float over = (a - 0.7f) / 0.3f, y = 0.7f + 0.3f * over / (1.0f + over);
        return x < 0.0f ? -y : y;
    }

    // --- The start page. All games pause while it is open; a pad goes back to the game that was played last.
    void followPage()
    {
        const int asked = getInt(kHelpAsk), before = page_;
        if (asked > 0) { tell(kHelpAsk, 0.0f); tell(kPage, (float)asked); }
        const bool touched = turnPage();
        const int bit = page_ > 0 ? 1 << (page_ - 1) : 0;
        // The card of a game: when "?" was touched, and the first time that its tile opens it
        if (page_ > 0 && (asked > 0 || (touched && (getInt(kHelpSeen) & bit) == 0)))
        {
            tell(kHelpSeen, (float)(getInt(kHelpSeen) | bit));
            tell(kHelp, 1.0f);
        }
        else if (getBool(kHelp) && (page_ != before || anyRuns())) tell(kHelp, 0.0f);
    }

    bool anyRuns() const { return getBool(kRun) || getBool(kBoRun) || getBool(kRaRun) || getBool(kDuRun) || getBool(kPiRun) || getBool(kBeRun) || getBool(kPiLearn); }

    // True if a tile or MENU was touched
    bool turnPage()
    {
        const int page = mpc::clamp(getInt(kPage), 0, kNumPages - 1);
        const bool touched = page != page_;
        if (touched)
        {
            page_ = page;
            if (page > 0) activate(page - 1);
            else
            {
                for (int i : { (int)kRun, (int)kBoRun, (int)kRaRun, (int)kDuRun, (int)kPiRun, (int)kBeRun }) tell(i, 0.0f);
                running_ = boRunning_ = raRunning_ = duRunning_ = piRunning_ = beRunning_ = false;
                stopAsking();
                stopPinLearning();
            }
        }
        else if (getInt(kGame) != pageGame_ || (page == 0 && anyRuns()))
        {
            page_ = getInt(kGame) + 1;                  // a program was chosen, or a pad was hit
            tell(kPage, (float)page_);
        }
        else return false;
        pageGame_ = getInt(kGame);
        takeKnobs();
        return touched;
    }

    // The Q-Links show what the controls of the page say
    void takeKnobs()
    {
        for (int i = 0; i < kNumKnobs; ++i)
        {
            const int p = kKnobs[page_][i];
            if (p >= 0) tell(kKnob0 + i, 100.0f * param(p).toNormalised(get(p)));
            knobSeen_[i] = get(kKnob0 + i);
            knobGoal_[i] = p >= 0 ? get(p) : 0.0f;
            knobRest_[i] = 0.0f;
        }
    }

    // A Q-Link was turned: the control follows. A control was moved by finger or wheel: the Q-Link follows, but
    // only after a moment of rest and never while it is being turned, because the MPC counts on from its value.
    void followKnobs(float seconds)
    {
        for (int i = 0; i < kNumKnobs; ++i)
        {
            const int p = kKnobs[page_][i];
            if (p < 0) continue;
            const float k = get(kKnob0 + i);
            if (std::fabs(k - knobSeen_[i]) > 1e-4f)
            {
                knobSeen_[i] = k;
                tell(p, param(p).toPlain(k * 0.01f));
                knobGoal_[i] = get(p);
                knobRest_[i] = 0.0f;
            }
            else if (get(p) != knobGoal_[i]) { knobGoal_[i] = get(p); knobRest_[i] = 0.4f; }
            else if (knobRest_[i] > 0.0f && (knobRest_[i] -= seconds) <= 0.0f)
            {
                tell(kKnob0 + i, 100.0f * param(p).toNormalised(get(p)));
                knobSeen_[i] = get(kKnob0 + i);
            }
        }
    }

    // A parameter that belongs to the display: not for automation
    void show(mpc::Param p) { p.automatable = false; addParam(p); }

    // Change a parameter and let the MPC redraw it, but only when it really changes
    void tell(int i, float v)
    {
        if (std::fabs(get(i) - v) < 1e-5f) return;
        set(i, v);
        notifyHostParameterChanged(i);
    }

    bool isComputer(int side) const
    {
        if (side >= 2) return false;
        const int players = getInt(kPlayers);
        return players == 2 || (players == 0 && side == 1);
    }

    bool alone() const { return getInt(kPlayers) == 0; }

    // One player: both knobs always show the same, so that either can go on where the other one stopped.
    // The Q-Link goes along at once: it is not the one in the player's hand.
    void together(int side, float k)
    {
        const int p = knobIndex(side);
        if (std::fabs(get(p) * 0.01f - k) < 1e-6f) return;
        tell(p, k * 100.0f);
        knob_[side] = get(p) * 0.01f;
        for (int i = 0; i < kNumKnobs; ++i)
        {
            if (kKnobs[page_][i] != p) continue;
            tell(kKnob0 + i, 100.0f * param(p).toNormalised(get(p)));
            knobSeen_[i] = get(kKnob0 + i);
            knobGoal_[i] = get(p);
            knobRest_[i] = 0.0f;
        }
    }

    // The paddle follows the MOVEMENT of the knob, times the gear. The two limits below
    // make sure that both ends of the field stay within reach of the knob.
    void readKnobs()
    {
        static const float kGears[4] = { 1.0f, 1.5f, 2.0f, 3.0f };
        const float gear = kGears[mpc::clamp(getInt(kGear), 0, 3)];
        const bool fast = bo_.active(breakout::kFast);
        for (int s = 0; s < kPaddles; ++s)
        {
            const float g = s == 2 && fast ? gear * 1.7f : gear;
            const float k = get(knobIndex(s)) * 0.01f, d = k - knob_[s];
            knob_[s] = k;
            if (s == 1 && alone())                  // one player: the right knob moves the left paddle, too
            {
                wheel_[s] = -1.0f;
                if (std::fabs(d) >= 1e-6f)
                {
                    activate(gameOf(s));
                    wheel_[0] = -1.0f;
                    pad(0) = 1.0f - geared(1.0f - pad(0), d, k, g);
                    together(0, k);
                }
                else together(1, knob_[0]);
                continue;
            }
            if (isComputer(s)) { wheel_[s] = -1.0f; continue; }
            if (std::fabs(d) < 1e-6f) continue;
            activate(gameOf(s));
            wheel_[s] = -1.0f;                      // the knob takes over from the wheel
            pad(s) = 1.0f - geared(1.0f - pad(s), d, k, g);
        }
    }

    // Where a paddle at height up goes when its knob has moved by d to k; g = gear.
    // The gear can change at any time (extra FAST). Never write the knob's value here: the MPC
    // counts on from its own value, and the difference would become a jump. A paddle that is
    // outside the limits comes back while the knob turns, at most at double speed.
    static float geared(float up, float d, float k, float g)
    {
        up += d * g;
        const float lo = mpc::clamp(1.0f - g * (1.0f - k), 0.0f, 1.0f), hi = mpc::clamp(g * k, 0.0f, 1.0f);
        const float most = k > 0.0005f && k < 0.9995f ? std::fabs(d) * g : 1.0f;
        if (up < lo) up = std::fmin(lo, up + most);
        if (up > hi) up = std::fmax(hi, up - most);
        return mpc::clamp(up, 0.0f, 1.0f);
    }

    void saw(int what) { seen_ = what; seenLeft_ = (int)(1.5f * sr_); }     // shown for 1.5 seconds

    // up: 0 = bottom, 1 = top; now: time in samples
    void wheelMoved(bool bend, float up, uint32_t now)
    {
        static const int kSide[5][2] = { { 0, 1 }, { 1, 0 }, { 0, 0 }, { 1, 1 }, { -1, -1 } };   // mod wheel, bend
        int side = kSide[mpc::clamp(getInt(kWheels), 0, 4)][bend ? 1 : 0];
        if (side >= 0 && getInt(kPlayers) == 0) side = 0;          // alone: every wheel moves your own paddle
        if (side >= 0 && getInt(kGame) > 0) side = getInt(kGame) + 1;    // the other games have only one
        if (side < 0 || side >= kPaddles || isComputer(side)) return;

        // The mod wheel, and pitch bend with Strip Feel = Direct: the paddle goes where the wheel is. The
        // field ends a little before the wheel does, so that both walls are easy to reach.
        const int feel = mpc::clamp(getInt(kStripFeel), 0, 2);
        if (!bend || feel == 2) { wheel_[side] = mpc::clamp(0.5f + (up - 0.5f) * 1.2f, 0.0f, 1.0f); return; }
        float move = touch_.moved(up, now, sr_, feel);
        if (side == 2 && bo_.active(breakout::kFast)) move *= 1.7f;
        const float from = wheel_[side] >= 0.0f ? wheel_[side] : 1.0f - pad(side);
        if (move != 0.0f) wheel_[side] = mpc::clamp(from + move, 0.0f, 1.0f);
    }

    // Turns the positions of one finger into movements, like a touchpad: slow movements are made
    // smaller, fast ones larger. A finger that comes down somewhere else does not move anything.
    struct Touch
    {
        bool     down = false;
        float    last = 0.0f, speed = 0.0f;         // strip lengths, strip lengths per second
        uint32_t time = 0;

        float moved(float v, uint32_t now, float sr, int feel)
        {
            const float d = v - last, gap = (float)(uint32_t)(now - time) / sr, size = std::fabs(d);
            // A big jump, or a smaller one after a silence, is a new touch even if nobody told us.
            const bool fresh = !down || size > 0.2f || (gap > 0.3f && size > 0.04f);
            last = v; time = now; down = true;
            if (fresh) { speed = 0.0f; return 0.0f; }
            const float s = size / mpc::clamp(gap, 0.008f, 0.1f);
            speed += 0.7f * (s - speed);
            static const float kSlow[2] = { 0.65f, 0.95f }, kFast[2] = { 1.8f, 2.4f };
            const int f = mpc::clamp(feel, 0, 1);
            const float t = mpc::clamp((speed - 0.25f) / 1.5f, 0.0f, 1.0f);
            return d * (kSlow[f] + t * (kFast[f] - kSlow[f]));
        }
    };

    // Glide to the wheel's position (about 12 ms: the strip sends only some 77 values a second)
    // and take the knob along: the next turn of the knob then goes on from here.
    void followWheels(float seconds)
    {
        for (int s = 0; s < kPaddles; ++s)
        {
            if (wheel_[s] < 0.0f) continue;
            const float target = 1.0f - wheel_[s], d = target - pad(s);
            const bool there = std::fabs(d) < 0.002f;
            pad(s) = there ? target : pad(s) + d * std::fmin(1.0f, seconds / 0.012f);
            if (!there) continue;
            tell(knobIndex(s), wheel_[s] * 100.0f);
            knob_[s] = get(knobIndex(s)) * 0.01f;
            wheel_[s] = -1.0f;
        }
    }

    void step(float speed)
    {
        static const float kReach[3] = { 0.50f, 0.58f, 0.80f };    // of the ball's speed: it misses about 33, 24 and 16 of 100 balls
        static const float kError[3] = { 80.0f, 68.0f, 58.0f };    // a hit needs less than 61
        const int level = mpc::clamp(getInt(kLevel), 0, 2);
        const float dt = (float)tickSamples_ / sr_;
        for (int s = 0; s < 2; ++s)
            if (isComputer(s)) game_.computer(s, speed * kReach[level], kError[level], dt);

        switch (game_.tick(dt, speed))
        {
            case pong::kHitLeft:   startBeep(480.0f, 0.06f, 1.0f, 0.4f); break;
            case pong::kHitRight:  startBeep(480.0f, 0.06f, 0.4f, 1.0f); break;
            case pong::kWall:      startBeep(240.0f, 0.04f, 0.8f, 0.8f); break;
            case pong::kGoalLeft:
            case pong::kGoalRight: startBeep(120.0f, 0.35f, 0.8f, 0.8f); break;
            case pong::kWon:
                fanfare_ = 4;
                startBeep(392.0f, 0.12f, 0.8f, 0.8f);
                running_ = false;
                tell(kRun, 0.0f);                    // the button shows START again
                break;
            default: break;
        }
    }

    // Runs all the time: the waiting ball follows the paddle, a paused game stands still
    void stepBreakout(float speed)
    {
        using namespace breakout;
        const float dt = (float)tickSamples_ / sr_;
        if (!boRunning_ && bo_.state == State::Play) { bo_.carry(); return; }
        const int e = bo_.tick(dt, speed);
        if (e == 0) return;
        static const float kUp[5]    = { 523.0f, 659.0f, 784.0f, 1047.0f, 1319.0f };
        static const float kDown[4]  = { 392.0f, 330.0f, 262.0f, 131.0f };
        static const float kCatch[3] = { 784.0f, 988.0f, 1319.0f };
        if (e & kCleared)     play(kUp, 5, 0.09f);
        else if (e & kOver)   play(kDown, 4, 0.16f);
        else if (e & kLost)   { startBeep(330.0f, 0.4f, 0.8f, 0.8f); slide_ = -550.0f; }
        else if (e & kCaught) play(kCatch, 3, 0.05f);
        else if (tune_ != nullptr) {}                                   // let a tune finish
        else if (e & kBlock)  startBeep(520.0f + 75.0f * (float)bo_.column, 0.05f, 1.0f, 0.5f);
        else if (e & kHard)   startBeep(1560.0f, 0.04f, 1.0f, 0.5f);
        else if (e & kStuck)  startBeep(200.0f, 0.05f, 0.4f, 1.0f);
        else if (e & kPaddle) startBeep(390.0f, 0.05f, 0.4f, 1.0f);
        else if (e & kWall)   startBeep(260.0f, 0.03f, 0.7f, 0.7f);
        if (e & (kLost | kOver | kCleared)) tell(kBoRun, 0.0f), boRunning_ = false;     // the button shows START
        if (bo_.score > best_) best_ = bo_.score;
    }

    void stepRacer()
    {
        using namespace racer;
        if (!raRunning_) { if (ra_.lock > 0.0f) ra_.tick((float)tickSamples_ / sr_); return; }
        // The pedal: a little play in the middle, full gas at 80 % of the way
        float gas = mpc::clamp((pedal_ - 0.03f) / 0.77f, 0.0f, 1.0f), brake = mpc::clamp((-pedal_ - 0.03f) / 0.77f, 0.0f, 1.0f);
        for (int n = 0; n < 128; ++n) if (held_[n]) { if (n >= gasNote_) gas = 1.0f; else brake = 1.0f; }
        ra_.gas = brake > 0.0f ? 0.0f : gas;
        ra_.brake = brake;
        ra_.steer = steering();
        ra_.wheel = getInt(kRaMode) == 1;
        ra_.traffic = mpc::clamp(getInt(kRaTraffic), 0, kCars);
        const float dt = (float)tickSamples_ / sr_;
        const int e = ra_.tick(dt);
        raBest_ = std::max(raBest_, (int)ra_.points);
        if (checkLeft_ > 0.0f) checkLeft_ -= dt;
        hills_ += ra_.bend * ra_.speed / kTop * 31.0f * dt;             // steps of 4 pixels
        if (hills_ < 0.0f) hills_ += (float)kHillSteps;
        if (hills_ >= (float)kHillSteps) hills_ -= (float)kHillSteps;
        if (e == 0) return;
        static const float kUp[4]   = { 784.0f, 988.0f, 1175.0f, 1568.0f };
        static const float kDown[4] = { 392.0f, 330.0f, 262.0f, 196.0f };
        if (e & kTimeUp)          { play(kDown, 4, 0.2f); tell(kRaRun, 0.0f); raRunning_ = false; }
        else if (e & kCheckpoint) { play(kUp, 4, 0.08f); checkLeft_ = 1.8f; }
        else if (tune_ != nullptr) {}
        else if (e & kCrash)      { startBeep(190.0f, 0.22f, 0.8f, 0.8f); slide_ = -600.0f; }
        else if (e & kPassed)     { startBeep(620.0f, 0.09f, 0.4f, 0.4f); slide_ = -2500.0f; }
    }

    // The engine: two squares, an octave apart, through a low-pass; four gears. Tyres and sand are noise.
    float engine()
    {
        const float want = raRunning_ ? 0.10f + 0.07f * ra_.gas : 0.0f;
        engineLevel_ += (want - engineLevel_) * engineSmooth_;
        if (!raRunning_ && engineLevel_ < 1e-4f)       // silent: clear the filters, no tiny values left to compute with
        {
            engineLevel_ = engineLow_ = noiseLevel_ = noiseLow_ = 0.0f;
            return 0.0f;
        }
        if (--engineCount_ <= 0)                    // the pitch follows about 700 times a second
        {
            engineCount_ = 64;
            const float v = ra_.speed / racer::kTop * 4.0f;
            const int gear = v >= 3.0f ? 3 : (int)v;
            const float hz = 42.0f + 9.0f * (float)gear + (v - (float)gear) * (62.0f - 6.0f * (float)gear);
            engineHz_ += (hz - engineHz_) * 0.06f;
            noiseWant_ = ra_.onSand() && ra_.speed > 3.0f ? 0.16f : (std::fabs(ra_.push) > 0.85f ? 0.07f : 0.0f);
            if (!raRunning_) noiseWant_ = 0.0f;
        }
        enginePhase_ += engineHz_ / sr_;
        if (enginePhase_ >= 2.0f) enginePhase_ -= 2.0f;
        const float raw = (enginePhase_ < 1.0f ? 0.5f : -0.5f) + (std::fmod(enginePhase_, 1.0f) < 0.4f ? 0.5f : -0.5f);
        engineLow_ += (raw - engineLow_) * engineTone_;
        if (std::fabs(engineLow_) < 1e-9f) engineLow_ = 0.0f;
        noiseLevel_ += (noiseWant_ - noiseLevel_) * engineSmooth_;
        if (noiseLevel_ < 1e-6f) noiseLevel_ = 0.0f;
        noise_ = noise_ * 1664525u + 1013904223u;
        noiseLow_ += ((float)(noise_ >> 8) / 8388608.0f - 1.0f - noiseLow_) * 0.3f;
        return engineLow_ * engineLevel_ + noiseLow_ * noiseLevel_;
    }

    // --- What is left of Pentathlon: parameters without a use. Names, ids, order and ranges must not change.
    void addDecathlonParams()
    {
        show(mpc::choiceParam("deca_event", "Event", { "Grand Prix", "100 Metres", "Long Jump", "Javelin", "Hurdles", "Discus" }, 0));
        show(mpc::choiceParam("deca_rival", "Rival", { "Easy", "Medium", "Hard" }, 1));
        show(mpc::choiceParam("deca_run", "Run Pentathlon", { "Off", "On" }, 0));
        show(mpc::choiceParam("deca_learn", "Learn Pads", { "Off", "On" }, 0));
        show(mpc::intParam("deca_best", "Best Contest", 0, 99999, 0));
        static const char* const kNames[3] = { "100 Metres", "Long Jump", "Javelin" };
        for (int i = 0; i < 3; ++i) show(mpc::intParam(("deca_record" + std::to_string(i + 1)).c_str(), (std::string("Record ") + kNames[i]).c_str(), 0, 99999, 0));
        static const int kPads[3] = { 1, 2, 4 };
        static const char* const kPadNames[3] = { "Run Pad 1", "Run Pad 2", "Action Pad" };
        for (int i = 0; i < 3; ++i) show(mpc::intParam(("deca_pad" + std::to_string(i + 1)).c_str(), kPadNames[i], 1, 16, kPads[i]));
        auto numbers = [](int n) { std::vector<std::string> v; for (int i = 0; i < n; ++i) v.push_back(std::to_string(i)); return v; };
        auto place = [this](const std::string& id, const std::string& name)
        {
            show(mpc::floatParam((id + "x").c_str(), (name + " X").c_str(), 0.0f, 1.0f, 0.5f, "", 3));
            show(mpc::floatParam((id + "y").c_str(), (name + " Y").c_str(), 0.0f, 1.0f, 0.5f, "", 3));
        };
        show(mpc::choiceParam("deca_scene", "Stadium", { "Track", "Pit", "Field", "Hurdles", "Discus" }, 0));
        show(mpc::intParam("deca_stands", "Stands", 0, 47, 0));
        place("deca_me", "Athlete");
        show(mpc::choiceParam("deca_melook", "Athlete Look", numbers(89), 0));
        place("deca_rival", "Rival");
        show(mpc::choiceParam("deca_rivallook", "Rival Look", numbers(33), 0));
        place("deca_spear", "Javelin");
        show(mpc::choiceParam("deca_spearlook", "Javelin Look", numbers(31), 0));
        for (int i = 1; i <= 5; ++i)
        {
            const std::string id = "deca_mark" + std::to_string(i), name = "Mark " + std::to_string(i);
            show(mpc::floatParam((id + "x").c_str(), (name + " X").c_str(), 0.0f, 1.0f, 0.5f, "", 3));
            show(mpc::choiceParam((id + "look").c_str(), (name + " Look").c_str(), numbers(29), 0));
        }
        show(mpc::floatParam("deca_half", "Half", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::intParam("deca_gauge", "Angle", 0, 31, 0));
        show(mpc::intParam("deca_speed", "Run Speed", 0, 14, 0));
        for (int i = 1; i <= 16; ++i) show(mpc::intParam(("deca_light" + std::to_string(i)).c_str(), ("Pad Light " + std::to_string(i)).c_str(), 0, 12, 0));
        show(mpc::intParam("deca_message", "Stadium Text", 0, 18, 1));
        show(mpc::intParam("deca_title", "Event Title", 0, 10, 0));
        show(mpc::intParam("deca_hint", "Hint", 0, 8, 0));
        show(mpc::intParam("deca_now", "Result", 0, 99999, 0));
        show(mpc::intParam("deca_points", "Points", 0, 99999, 0));
        show(mpc::intParam("deca_record", "Record", 0, 99999, 0));
        for (int i = 0; i < 3; ++i) show(mpc::intParam(("deca_note" + std::to_string(i + 1)).c_str(), (std::string(kPadNames[i]) + " Note").c_str(), 0, 128, 0));
        show(mpc::floatParam("deca_manx", "Starter X", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::choiceParam("deca_man", "Starter Look", numbers(5), 0));
        place("deca_jumper", "Jumper");
        show(mpc::choiceParam("deca_jumperlook", "Jumper Look", numbers(38), 0));
        for (int i = 2; i <= 3; ++i)
        {
            const std::string id = "deca_rival" + std::to_string(i), name = "Rival " + std::to_string(i);
            place(id, name);
            show(mpc::choiceParam((id + "look").c_str(), (name + " Look").c_str(), numbers(33), 0));
        }
        show(mpc::intParam("deca_record4", "Record Hurdles", 0, 99999, 0));
        show(mpc::intParam("deca_record5", "Record Discus", 0, 99999, 0));
        for (int i = 1; i <= kNumHurdles; ++i)
        {
            const std::string id = "deca_hurdle" + std::to_string(i), name = "Hurdle " + std::to_string(i);
            show(mpc::floatParam((id + "x").c_str(), (name + " X").c_str(), 0.0f, 1.0f, 0.5f, "", 3));
            show(mpc::choiceParam((id + "look").c_str(), (name + " Look").c_str(), numbers(5), 0));
        }
        show(mpc::floatParam("deca_barx", "Bar X", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::choiceParam("deca_bar", "Bar", numbers(5), 0));
        show(mpc::intParam("deca_power", "Power", 0, 100, 0));
    }

    void play(const float* notes, int count, float seconds)
    {
        startBeep(notes[0], seconds, 0.8f, 0.8f);
        tune_ = notes + 1;
        tuneLeft_ = count - 1;
        tuneSeconds_ = seconds;
    }

    void startBeep(float hz, float seconds, float left, float right)
    {
        slide_ = 0.0f;
        phaseInc_ = hz / sr_;
        beepLeft_ = (int)(seconds * sr_);
        fade_ = 1.0f / (0.003f * sr_);
        beepL_ = left;
        beepR_ = right;
    }

    // Square wave with 3 ms ramps against clicks
    float beep()
    {
        if (beepLeft_ > 0)
        {
            --beepLeft_;
            phaseInc_ = std::fmax(phaseInc_ + slide_ / (sr_ * sr_), 20.0f / sr_);
            level_ = std::fmin(1.0f, level_ + fade_);
            if (beepLeft_ == 0 && tune_ != nullptr)
            {
                if (tuneLeft_ <= 0) tune_ = nullptr;
                else { --tuneLeft_; startBeep(*tune_++, tuneLeft_ == 0 ? 2.5f * tuneSeconds_ : tuneSeconds_, 0.8f, 0.8f); }
            }
            else if (beepLeft_ == 0 && fanfare_ > 0)
            {
                static const float kNotes[4] = { 784.0f, 659.0f, 523.0f, 392.0f };
                --fanfare_;
                if (fanfare_ > 0) startBeep(kNotes[fanfare_ - 1], fanfare_ == 1 ? 0.4f : 0.12f, 0.8f, 0.8f);
            }
        }
        else if (level_ > 0.0f) level_ = std::fmax(0.0f, level_ - fade_);
        else { phase_ = 0.0f; return 0.0f; }
        phase_ += phaseInc_;
        if (phase_ >= 1.0f) phase_ -= 1.0f;
        return (phase_ < 0.5f ? 0.5f : -0.5f) * level_;
    }

    void showAll()
    {
        const float x = inPad(game_.x, pong::kBall, pong::kFieldW), y = 1.0f - inPad(game_.y, pong::kBall, pong::kFieldH);
        // The tube glows behind the ball: the oldest dot moves to where the ball was in the last picture
        const bool flying = running_ && game_.state == pong::State::Play && getBool(kBoEffects);
        if (!flying || std::fabs(x - get(kBallX)) > 0.2f || std::fabs(y - get(kBallY)) > 0.3f) poDots_ = 0;
        else
        {
            const int p = kPoDot0 + 2 * poDot_;
            tell(p, get(kBallX));
            tell(p + 1, get(kBallY));
            poDot_ = (poDot_ + 1) % kNumDots;
            poDots_ = std::min(poDots_ + 1, (int)kNumDots);
        }
        tell(kPoTrail, poDots_ == kNumDots ? 1.0f : 0.0f);
        tell(kBallX, x);
        tell(kBallY, y);
        tell(kShowLeft,  std::floor(game_.pad[0] * kPadSteps + 0.5f));
        tell(kShowRight, std::floor(game_.pad[1] * kPadSteps + 0.5f));
        tell(kScoreLeft,  (float)game_.score[0]);
        tell(kScoreRight, (float)game_.score[1]);

        int msg = kMsgNone;
        if (!running_ && getInt(kGame) != 0) msg = kMsgTap;          // the pads play Break Beat Box now
        else if (game_.state == pong::State::Idle) msg = kMsgStart;
        else if (game_.state == pong::State::Over) msg = game_.score[0] > game_.score[1] ? kMsgLeftWins : kMsgRightWins;
        else if (!running_) msg = kMsgPause;
        tell(kMessage, (float)msg);
        tell(kMidiSeen, (float)seen_);

    }

    // Where the middle of a picture lies inside its XY pad; the MPC keeps the whole picture inside (proven with the pinball)
    static float inPad(float middle, float picture, float size) { return mpc::clamp((middle - 0.5f * picture) / (size - picture), 0.0f, 1.0f); }

    // x, y in units of the field; the puck, w x h large, shows its middle there
    void tellPuck(int index, float x, float y, float w, float h)
    {
        tell(index,     inPad(x, w, kPuckW));
        tell(index + 1, 1.0f - inPad(y, h, breakout::kFieldH));
    }
    void parkPuck(int index) { tell(index, kParkX); tell(index + 1, 1.0f - kParkY); }

    // Middle of a car's picture; w = width of the car. The picture is 1.1 w wide and 0.64 w high.
    void tellCar(int index, float x, float bottom, float w)
    {
        tell(index,     mpc::clamp(x / racer::kFieldW, 0.0f, 1.0f));
        tell(index + 1, 1.0f - mpc::clamp((bottom - 0.32f * w - kRaPadTop) / kRaPadH, 0.0f, 1.0f));
    }

    // The stripes move in even steps: always 1, or 1 every 2nd, 4th ... picture. The true distance would give
    // 2, 3, 2, 2, 3 steps at top speed, which judders, and more than 4 of 8 steps would look like driving backwards.
    void moveRoad(int every)
    {
        static const float kFrom[6] = { 0.0f, 1.0f, 12.0f, 40.0f, 85.0f, 170.0f };      // km/h
        static const int   kMove[6] = { 0, 1, 2, 4, 8, 16 };                              // sixteenths of a step
        const float kmh = ra_.speed * 3.6f;
        while (roadGear_ < 5 && kmh >= kFrom[roadGear_ + 1]) ++roadGear_;
        while (roadGear_ > 0 && kmh < kFrom[roadGear_] * 0.93f) --roadGear_;
        roadPhase_ = (roadPhase_ + kMove[roadGear_] * every) % (kSteps * 16);
    }

    // The banner comes as fast as the stripes, which are slower than the true speed; else it would be there
    // for half a second only. It arrives exactly when the start line or the checkpoint is reached.
    void showBanner(const racer::Game& view)
    {
        using namespace racer;
        static const float kShown[6] = { 1.0f, 2.2f, 4.4f, 8.8f, 17.5f, 35.0f };         // m/s of the stripes in moveRoad
        const bool start = ra_.distance < kStartLine;
        const float want = start || ra_.speed < 3.0f ? 1.0f : mpc::clamp(kShown[roadGear_] / ra_.speed, 0.3f, 1.0f);
        bannerScale_ += (want - bannerScale_) * 0.1f;
        const float ahead = ra_.toBanner() * (start ? 1.0f : bannerScale_), t = Game::depth(ahead);
        const float w = 2.32f * (kHalf * t + 9.0f);                                        // posts beside the kerb
        if (t <= 0.0f || w < 40.0f) { tell(kRaGate, 0.0f); return; }
        const int size = mpc::clamp((int)std::lround(std::log(w / 40.0f) / std::log(1.15f)), 0, kGates - 1);
        const float height = 0.42f * 40.0f * std::pow(1.15f, (float)size);
        tell(kRaGateX, mpc::clamp(view.centre(t) / kFieldW, 0.0f, 1.0f));
        tell(kRaGateY, 1.0f - mpc::clamp((kHorizon + t * kRoadH - height * 0.5f) / kFieldH, 0.0f, 1.0f));
        tell(kRaGate, (float)(1 + size + (start ? 0 : kGates)));
    }

    // The digits of a number, one parameter each, the last digit last
    void tellDigits(int index, int count, int value, bool zeros)
    {
        int most = 1;
        for (int i = 0; i < count; ++i) most *= 10;
        value = std::max(0, std::min(value, most - 1));
        for (int i = count - 1; i >= 0; --i, value /= 10) tell(index + i, value > 0 || zeros || i == count - 1 ? (float)(value % 10 + 1) : 0.0f);
    }

    void showRacer()
    {
        using namespace racer;
        // Road: the picture is set while its strip is still hidden, then the strip is shown
        const int every = getInt(kRaDetail) == 1 ? 2 : 1;
        if (++roadCount_ >= every || !raRunning_)
        {
            roadCount_ = 0;
            roadBend_ = mpc::clamp((int)std::lround((ra_.bend + 1.0f) * 0.5f * (float)(kBends - 1)), 0, kBends - 1);
            if (raRunning_) moveRoad(every);
            const int picture = roadBend_ * kSteps + (roadPhase_ >> 4), strip = picture / kStripFrames;
            tell(kRaRoad0 + strip, (float)(picture % kStripFrames + 1));
            const int scene = (ra_.stage - 1) % kScenes;             // every checkpoint leads into the next landscape
            tell(kRaStrip, (float)(scene * kNumRoads + strip));
            tell(kRaScene, (float)scene);
        }
        const int bend = roadBend_;
        tell(kRaHills, (float)mpc::clamp((int)hills_, 0, kHillSteps - 1));

        // The cars stand on the road that is shown, not on the exact one
        Game view = ra_;
        view.bend = (float)bend / (float)(kBends - 1) * 2.0f - 1.0f;
        showBanner(view);
        float shake = 0.0f;
        if (raRunning_ && ra_.onSand() && ra_.speed > 3.0f) shake = (shown_ & 1) ? 3.0f : 0.0f;
        tellCar(kRaX, kFieldW * 0.5f + ra_.x * kHalf * 0.955f, kOwnBottom - shake, kOwnSize);
        const float lean = ra_.state == State::Drive ? steering() * 0.6f + ra_.bend * 0.6f : 0.0f;
        tell(kRaLook, lean < -0.3f ? 0.0f : (lean > 0.3f ? 2.0f : 1.0f));

        int order[kCars] = { 0, 1, 2 };             // the furthest first: near cars cover far ones
        std::sort(order, order + kCars, [this](int a, int b) { return ra_.car[a].ahead > ra_.car[b].ahead; });
        for (int i = 0; i < kCars; ++i)
        {
            const Car& c = ra_.car[order[i]];
            const int index = kRaCar0 + 3 * i;
            const float t = Game::depth(c.ahead), w = 150.0f * (t + 0.02f);
            if (!c.on || t <= 0.0f || w < 6.0f) { tell(index + 2, 0.0f); continue; }
            int size = 0;
            while (size < kSizes - 1 && w > kSize[size] * 1.2f) ++size;
            tellCar(index, view.centre(t) + c.x * (kHalf * t + 9.0f), kHorizon + t * kRoadH, kSize[size]);
            tell(index + 2, (float)(1 + size * kColours + c.colour));
        }

        if ((++shown_ & 1) == 0) tell(kRaPedal, (float)kPedalMiddle + std::round((ra_.gas - ra_.brake) * (float)kPedalMiddle));
        if ((shown_ & 3) == 0 || !raRunning_)       // numbers: ten times a second is enough
        {
            tell(kRaSpeed, std::round(ra_.speed * 3.6f));
            tell(kRaTime, std::ceil(ra_.time));
            tell(kRaScore, std::floor(ra_.points));
            tell(kRaBest, (float)raBest_);
            tellDigits(kRaDigit0, 2, (int)std::ceil(ra_.time), true);
            tellDigits(kRaDigit0 + 2, 6, (int)ra_.points, true);
            tellDigits(kRaDigit0 + 8, 6, (int)raBest_, true);
            tellDigits(kRaDigit0 + 14, 2, ra_.stage, false);
            tellDigits(kRaDigit0 + 16, 3, (int)std::lround(ra_.speed * 3.6f), false);
            tell(kRaStage, (float)ra_.stage);
            tell(kRaWay, (float)(int)(std::fmod(ra_.distance, (double)kStage) / kStage * kWaySteps));
        }
        int msg = kRaNone;
        if (!raRunning_ && getInt(kGame) != 2) msg = kRaTap;
        else if (ra_.state == State::Idle) msg = kRaStart;
        else if (ra_.state == State::Over) msg = kRaOver;
        else if (!raRunning_) msg = kRaPause;
        else if (checkLeft_ > 0.0f) msg = kRaCheck;
        tell(kRaMessage, (float)msg);
    }

    void showBreakout()
    {
        using namespace breakout;
        const bool effects = getBool(kBoEffects);

        // Trail: only the oldest dot moves, to where the first flying ball was in the last picture
        int lead = -1;
        for (int i = 0; i < kBalls && lead < 0; ++i) if (bo_.ball[i].on && !bo_.ball[i].stuck) lead = i;
        const bool flying = effects && boRunning_ && lead >= 0 && !bo_.active(kLaser);     // the beams need the messages
        if (flying && lead == lead_) tellPuck(kBoDot0 + 2 * dot_, trailX_, trailY_, kDotPic, kDotPic);
        else if (!flying) parkPuck(kBoDot0 + 2 * dot_);
        dot_ = (dot_ + 1) % kNumDots;
        lead_ = flying ? lead : -1;
        if (flying) { trailX_ = bo_.ball[lead].x; trailY_ = bo_.ball[lead].y; }

        for (int i = 0; i < kBalls; ++i)
        {
            if (bo_.ball[i].on) tellPuck(kBoBall0 + 2 * i, bo_.ball[i].x, bo_.ball[i].y, kBallPic, kBallPic);
            else parkPuck(kBoBall0 + 2 * i);
        }
        // Three balls and the laser at once: extras and beams move in turn, or the MPC gets too many messages
        const bool full = bo_.active(kLaser) && bo_.ballsOn() == kBalls;
        boOdd_ = !boOdd_;
        for (int i = 0; i < kNumExtras; ++i)
        {
            const int p = i == kLaser ? kBoCapLaser : kBoCap0 + 2 * i;
            if (!bo_.cap[i].on) parkPuck(p);
            else if (!full || boOdd_) tellPuck(p, bo_.cap[i].x, bo_.cap[i].y, kCapW, kCapH);
        }
        for (int i = 0; i < kShots; ++i)                                // both beams of a pair share x
        {
            const Shot& s = bo_.shot[i];
            const int p = kBoShot0 + 5 * i;
            const bool fresh = !getBool(p + 3) && !getBool(p + 4);
            if ((s.on[0] || s.on[1]) && (fresh || !full || !boOdd_))
            {
                tell(p, inPad(s.x + 0.5f * kShotLong, kShotW, kPuckW));
                for (int k = 0; k < 2; ++k) if (s.on[k]) tell(p + 1 + k, 1.0f - inPad(s.y[k], kShotH, kFieldH));
            }
            for (int k = 0; k < 2; ++k) tell(p + 3 + k, s.on[k] ? 1.0f : 0.0f);
        }
        tell(kBoLaser, bo_.active(kLaser) ? 1.0f : 0.0f);
        tell(kBoField, (float)((bo_.levelNo - 1) % kLevels));
        tell(kBoSize, bo_.active(kBig) ? 1.0f : 0.0f);
        tell(kBoGlue, bo_.active(kGlue) ? 1.0f : 0.0f);
        tell(kBoPad, std::floor(bo_.pad * kPadSteps + 0.5f));

        // Blocks: three changes in one picture at most
        for (int k = 0, changes = 0; k < kCells && changes < 3; ++k)
        {
            const int c = nextCell_;
            nextCell_ = (nextCell_ + 1) % kCells;
            float v = (float)bo_.cell[c];
            if (effects && bo_.cell[c] == kEmpty && bo_.flash[c] > 0.0f) v = (float)(bo_.flash[c] > 0.06f ? kBurst : kBurst + 1);
            if (std::fabs(get(kBoCell0 + c) - v) < 0.5f) continue;
            tell(kBoCell0 + c, v);
            ++changes;
        }

        tell(kBoScore, (float)bo_.score);
        tell(kBoBest, (float)best_);
        tell(kBoLevel, (float)std::min(bo_.levelNo, 99));
        tell(kBoLives, (float)bo_.lives);
        const int extra = bo_.shownExtra();
        tell(kBoShown, (float)(extra + 1));
        tell(kBoExtra, extra < kOldExtras ? (float)(extra + 1) : 0.0f);
        tell(kBoTime, extra < 0 ? 0.0f : std::ceil(bo_.left[extra] / bo_.total[extra] * kTimeSteps));

        int msg = kBoNone;
        if (bo_.state == State::Clear) msg = kBoClear;
        else if (!boRunning_ && getInt(kGame) != 1) msg = kBoTap;       // the pads play Scope Tennis now
        else if (bo_.state == State::Idle) msg = kBoStart;
        else if (bo_.state == State::Over) msg = kBoOver;
        else if (bo_.state == State::Ready) msg = kBoNext;
        else if (!boRunning_) msg = kBoPause;
        tell(kBoMessage, (float)msg);
    }

    // --- Break Beat Box Duo
    void addDuelParams()
    {
        using namespace duel;
        const std::vector<std::string> sources = { "Q-Link 1", "Q-Link 2", "Q-Link 3", "Q-Link 4", "Q-Link 5", "Q-Link 6", "Q-Link 7", "Q-Link 8",
                                                   "Mod Wheel", "Touch Strip", "Finger Left", "Finger Right" };
        addParam(mpc::choiceParam("duel_source1", "Control 1", sources, 0));
        addParam(mpc::choiceParam("duel_source2", "Control 2", sources, 3));
        addParam(mpc::choiceParam("duel_speed", "Ball", { "Slow", "Normal", "Fast", "Turbo" }, 1));
        addParam(mpc::choiceParam("duel_win", "Wins at", { "25 Points", "50 Points", "100 Points" }, 1));
        addParam(mpc::choiceParam("duel_extras", "Extras", { "Off", "On" }, 1));
        for (int i = 1; i <= kNumDuelKnobs; ++i)
            addParam(mpc::floatParam(("duel_knob" + std::to_string(i)).c_str(), i <= 8 ? ("Duel Knob " + std::to_string(i)).c_str() : (i == 9 ? "Finger Left" : "Finger Right"), 0.0f, 100.0f, 50.0f, "%", 0));
        show(mpc::choiceParam("duel_run", "Run Duel", { "Off", "On" }, 0));
        show(mpc::choiceParam("duel_ask1", "Ask Player 1", { "Off", "On" }, 0));
        show(mpc::choiceParam("duel_ask2", "Ask Player 2", { "Off", "On" }, 0));
        show(mpc::intParam("duel_score1", "Score 1", 0, 199, 0));
        show(mpc::intParam("duel_score2", "Score 2", 0, 199, 0));
        show(mpc::intParam("duel_last", "Last Hit", 0, 2, 0));
        show(mpc::intParam("duel_message", "Duel Text", 0, kNumDuMessages - 1, kDuTap));
        show(mpc::floatParam("duel_pad1", "Paddle 1", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::floatParam("duel_pad2", "Paddle 2", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::choiceParam("duel_size1", "Size 1", { "Normal", "Big" }, 0));
        show(mpc::choiceParam("duel_size2", "Size 2", { "Normal", "Big" }, 0));
        auto pucks = [this](const char* id, const char* name, int count)
        {
            for (int i = 1; i <= count; ++i)
            {
                const std::string n = std::to_string(i), d = std::string("duel_") + id + n, t = std::string(name) + " " + n;
                show(mpc::floatParam((d + "x").c_str(), (t + " X").c_str(), 0.0f, 1.0f, 1.0f, "", 3));
                show(mpc::floatParam((d + "y").c_str(), (t + " Y").c_str(), 0.0f, 1.0f, 1.0f - kParkY, "", 3));
            }
        };
        pucks("ball", "Duel Ball", kBalls);
        pucks("dot", "Duel Dot", kNumDots);
        pucks("extra", "Duel Extra", kNumExtras);
        for (int c = 0; c < kCells; ++c)
        {
            const std::string n = std::to_string(c + 1);
            show(mpc::intParam(("duel_block" + n).c_str(), ("Duel Block " + n).c_str(), 0, kBurst + 1, du_.cell[c]));
        }
    }

    void stopAsking() { duAsk_ = -1; tell(kDuAsk0, 0.0f); tell(kDuAsk0 + 1, 0.0f); }

    // This player now plays with source. If the other one had it, the two swap.
    void choose(int source)
    {
        const int p = duAsk_, old = getInt(kDuSource0 + p);
        if (getInt(kDuSource0 + 1 - p) == source) { tell(kDuSource0 + 1 - p, (float)old); duWheel_[1 - p] = -1.0f; }
        tell(kDuSource0 + p, (float)source);
        duWheel_[p] = -1.0f;
        stopAsking();
        startBeep(p == 0 ? 660.0f : 880.0f, 0.12f, p == 0 ? 1.0f : 0.3f, p == 0 ? 0.3f : 1.0f);
    }

    void followDuel()
    {
        using namespace duel;
        for (int p = 0; p < 2; ++p)
        {
            const bool on = getBool(kDuAsk0 + p);
            if (on && duAsk_ != p)                          // a tap on this player's field
            {
                tell(kDuAsk0 + 1 - p, 0.0f);
                activate(4);
                tell(kDuRun, 0.0f);
                duAsk_ = p;
                duHeard_[0] = duHeard_[1] = 0;
                std::fill(duMoved_, duMoved_ + kNumDuelKnobs, 0.0f);
                break;
            }
            if (!on && duAsk_ == p) duAsk_ = -1;            // a second tap: leave it as it was
        }
        const bool run = getBool(kDuRun);
        if (run && !duRunning_)
        {
            activate(4);
            stopAsking();
            if (du_.state == State::Idle || du_.state == State::Over)
            {
                static const int kPoints[3] = { 25, 50, 100 };
                du_.seed ^= clock_;
                du_.winAt = kPoints[mpc::clamp(getInt(kDuWin), 0, 2)];
                du_.newGame();
            }
        }
        duRunning_ = run;
        du_.extras = getBool(kDuExtras);
    }

    // Q-Links and fingers, then the glide to where a wheel wants the paddle
    void readDuelKnobs(float seconds)
    {
        static const float kGears[4] = { 1.0f, 1.5f, 2.0f, 3.0f };
        const float gear = kGears[mpc::clamp(getInt(kGear), 0, 3)];
        for (int i = 0; i < kNumDuelKnobs; ++i)
        {
            const float k = get(kDuKnob0 + i) * 0.01f, d = k - duKnob_[i];
            const int source = i < 8 ? kFromKnob + i : kFromFinger + i - 8;
            duKnob_[i] = k;
            if (std::fabs(d) < 1e-6f) continue;
            if (duAsk_ >= 0)
            {
                duMoved_[i] += std::fabs(d);
                if (duMoved_[i] >= 0.02f) choose(source);
                continue;
            }
            for (int p = 0; p < 2; ++p)
            {
                if (getInt(kDuSource0 + p) != source) continue;
                activate(4);
                duWheel_[p] = -1.0f;
                du_.pad[p] = 1.0f - geared(1.0f - du_.pad[p], d, k, gear);
            }
        }
        for (int p = 0; p < 2; ++p)
        {
            if (duWheel_[p] < 0.0f) continue;
            const float target = 1.0f - duWheel_[p], d = target - du_.pad[p];
            const bool there = std::fabs(d) < 0.002f;
            du_.pad[p] = there ? target : du_.pad[p] + d * std::fmin(1.0f, seconds / 0.012f);
            if (there) duWheel_[p] = -1.0f;
        }
    }

    // Pads, mod wheel and pitch bend while Break Beat Box Duo is the active game; false = not for this game
    bool duelMidi(const mpc::MidiEvent& m, uint32_t now)
    {
        if (m.isNoteOn())
        {
            if (duAsk_ >= 0) return true;
            if (getBool(kDuRun)) du_.launch();
            else if (du_.wait <= 0.0f || du_.state != duel::State::Over) tell(kDuRun, 1.0f);
            return true;
        }
        const bool mod = m.isController() && m.controller() == 1, bend = m.isPitchBend();
        if (!mod && !bend) return false;
        saw(mod ? kSeenMod : kSeenBend);
        const int raw = bend ? m.pitchBend() : 0;
        if (bend && raw >= -1 && raw <= 0) { touch_.down = false; return true; }        // the finger was lifted
        const float up = bend ? (float)(raw + 8192) / 16383.0f : (float)m.controllerValue() / 127.0f;
        if (duAsk_ >= 0)
        {
            if (++duHeard_[bend ? 1 : 0] >= 3) choose(bend ? kFromBend : kFromMod);     // one stray value is not a choice
            return true;
        }
        for (int p = 0; p < 2; ++p)
        {
            if (getInt(kDuSource0 + p) != (bend ? kFromBend : kFromMod)) continue;
            const int feel = mpc::clamp(getInt(kStripFeel), 0, 2);
            if (!bend || feel == 2) { duWheel_[p] = mpc::clamp(0.5f + (up - 0.5f) * 1.3f, 0.0f, 1.0f); continue; }
            const float move = touch_.moved(up, now, sr_, feel), from = duWheel_[p] >= 0.0f ? duWheel_[p] : 1.0f - du_.pad[p];
            if (move != 0.0f) duWheel_[p] = mpc::clamp(from + move, 0.0f, 1.0f);
        }
        return true;
    }

    void stepDuel(float speed)
    {
        using namespace duel;
        const float dt = (float)tickSamples_ / sr_;
        if (!duRunning_)
        {
            du_.carry();
            if (du_.state == State::Over && du_.wait > 0.0f) du_.wait -= dt;
            return;
        }
        const int e = du_.tick(dt, speed);
        if (e == 0) return;
        static const float kUp[5]    = { 523.0f, 659.0f, 784.0f, 1047.0f, 1319.0f };
        static const float kCatch[3] = { 784.0f, 988.0f, 1319.0f };
        if (e & kWon)               { play(kUp, 5, 0.12f); tell(kDuRun, 0.0f); duRunning_ = false; }
        else if (e & kMissed)       { startBeep(330.0f, 0.35f, du_.server == 0 ? 1.0f : 0.3f, du_.server == 0 ? 0.3f : 1.0f); slide_ = -550.0f; }
        else if (e & kCaught)       play(kCatch, 3, 0.05f);
        else if (tune_ != nullptr)  {}
        else if (e & kBlock)        startBeep(520.0f + 90.0f * (float)du_.column, 0.05f, 0.8f, 0.8f);
        else if (e & kHard)         startBeep(1560.0f, 0.04f, 0.8f, 0.8f);
        else if (e & kPaddleLeft)   startBeep(390.0f, 0.05f, 1.0f, 0.3f);
        else if (e & kPaddleRight)  startBeep(440.0f, 0.05f, 0.3f, 1.0f);
        else if (e & kWall)         startBeep(260.0f, 0.03f, 0.7f, 0.7f);
    }

    void duelPuck(int index, float x, float y, float w, float h)
    {
        tell(index,     inPad(x - kDuPadX, w, kDuPadW));
        tell(index + 1, 1.0f - inPad(y, h, duel::kFieldH));
    }
    void duelPark(int index) { tell(index, 1.0f); tell(index + 1, 1.0f - kParkY); }

    void showDuel()
    {
        using namespace duel;
        const bool effects = getBool(kBoEffects);
        int lead = -1;
        for (int i = 0; i < kBalls && lead < 0; ++i) if (du_.ball[i].on) lead = i;
        const bool flying = effects && duRunning_ && lead >= 0 && du_.state == State::Play;
        if (flying && lead == duLead_) duelPuck(kDuDot0 + 2 * duDot_, duTrailX_, duTrailY_, kDotPic, kDotPic);
        else if (!flying) duelPark(kDuDot0 + 2 * duDot_);
        duDot_ = (duDot_ + 1) % kNumDots;
        duLead_ = flying ? lead : -1;
        if (flying) { duTrailX_ = du_.ball[lead].x; duTrailY_ = du_.ball[lead].y; }

        for (int i = 0; i < kBalls; ++i)
        {
            if (du_.ball[i].on) duelPuck(kDuBall0 + 2 * i, du_.ball[i].x, du_.ball[i].y, kBallPic, kBallPic);
            else duelPark(kDuBall0 + 2 * i);
        }
        for (int i = 0; i < kNumExtras; ++i)
        {
            if (du_.cap[i].on) duelPuck(kDuCap0 + 2 * i, du_.cap[i].x, du_.cap[i].y, breakout::kCapW, breakout::kCapH);
            else duelPark(kDuCap0 + 2 * i);
        }
        for (int p = 0; p < 2; ++p)
        {
            tell(kDuPad0 + p, 1.0f - std::round(du_.pad[p] * kPadSteps) / kPadSteps);      // 0 = bottom, 1 = top
            tell(kDuSize0 + p, du_.big[p] > 0.0f ? 1.0f : 0.0f);
            tell(kDuScore0 + p, (float)std::min(du_.score[p], 199));
        }
        for (int k = 0, changes = 0; k < kCells && changes < 3; ++k)        // three changes in one picture at most
        {
            const int c = duCell_;
            duCell_ = (duCell_ + 1) % kCells;
            float v = (float)du_.cell[c];
            if (effects && du_.cell[c] == kEmpty && du_.flash[c] > 0.0f) v = (float)(du_.flash[c] > 0.06f ? kBurst : kBurst + 1);
            if (std::fabs(get(kDuCell0 + c) - v) < 0.5f) continue;
            tell(kDuCell0 + c, v);
            ++changes;
        }
        tell(kDuLast, (float)(du_.last + 1));

        int msg = kDuNone;
        if (duAsk_ >= 0) msg = kDuAsks + duAsk_;
        else if (!duRunning_ && getInt(kGame) != 4) msg = kDuTap;
        else if (du_.state == State::Idle) msg = kDuStart;
        else if (du_.state == State::Over) msg = kDuWins + du_.winner();
        else if (!duRunning_) msg = kDuPause;
        tell(kDuMessage, (float)msg);
    }

    // --- Pinball
    void addPinballParams()
    {
        using namespace pinball;
        addParam(mpc::choiceParam("vintage_page", "Page", { "Menu", "Scope Tennis", "Break Beat Box", "Coast Run", "Step Stack", "Break Beat Box Duo", "Pinball" }, 0));
        for (int i = 1; i <= kNumKnobs; ++i)
            addParam(mpc::floatParam(("vintage_knob" + std::to_string(i)).c_str(), ("Knob " + std::to_string(i)).c_str(), 0.0f, 100.0f, 50.0f, "%", 0));
        auto numbered = [this](const char* id, const char* name, int count, int most)
        {
            for (int i = 1; i <= count; ++i)
            {
                const std::string n = std::to_string(i);
                show(mpc::intParam((std::string("pin_") + id + n).c_str(), (std::string(name) + " " + n).c_str(), 0, most, 0));
            }
        };
        show(mpc::intParam("pin_best", "Best Pinball", 0, kMostPoints, 0));
        addParam(mpc::choiceParam("pin_balls", "Balls", { "3 Balls", "5 Balls" }, 0));
        addParam(mpc::choiceParam("pin_speed", "Table", { "Slow", "Normal", "Fast" }, 1));
        addParam(mpc::choiceParam("pin_beat", "Beat", { "Off", "On" }, 1));
        show(mpc::choiceParam("pin_run", "Run Pinball", { "Off", "On" }, 0));
        show(mpc::choiceParam("pin_learn", "Learn Pin Pads", { "Off", "On" }, 0));
        numbered("note", "Pin Pad Note", 3, 128);
        show(mpc::intParam("pin_score", "Pin Score", 0, kMostPoints, 0));
        show(mpc::intParam("pin_ball", "Pin Ball No", 1, 5, 1));
        show(mpc::intParam("pin_message", "Pin Text", 0, kNumPiMessages - 1, kPiTap));
        show(mpc::intParam("pin_dots", "Dot Text", 0, kNumPiTexts - 1, 0));
        show(mpc::intParam("pin_mult", "Multiplier", 0, 3, 0));
        static const int kWanted[4] = { 4, 3, 3, 5 };
        for (int i = 0; i < 4; ++i) show(mpc::intParam(("pin_do" + std::to_string(i + 1)).c_str(), ("Task " + std::to_string(i + 1)).c_str(), 0, kWanted[i], 0));
        numbered("lane", "Lane", 3, 1);
        numbered("target", "Target", 4, 2);
        numbered("bumper", "Bumper", 3, 5);
        numbered("sling", "Sling", 2, 2);
        numbered("flip", "Flipper", 2, kFlipSteps);
        show(mpc::intParam("pin_disc", "Record Turn", 0, kDiscSteps - 1, 0));
        numbered("spin", "Spinner", 2, 7);
        show(mpc::intParam("pin_switch", "Ramp Switch", 0, 1, 0));
        show(mpc::intParam("pin_plunger", "Plunger", 0, 8, 0));
        show(mpc::intParam("pin_arrow", "Arrow", 0, kLayers + 1, 0));
        show(mpc::intParam("pin_save", "Ball Save", 0, 1, 0));
        show(mpc::floatParam("pin_tapex", "Cassette X", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::choiceParam("pin_tape", "Cassette", { "0", "1", "2", "3" }, 0));
        numbered("pad", "Pin Pad", 3, 2);
        for (const char* kind : { "ball", "high" })
            for (int i = 1; i <= kBalls; ++i)
            {
                const std::string n = std::to_string(i), id = std::string("pin_") + kind + n, name = (kind[0] == 'b' ? "Pin Ball " : "High Ball ") + n;
                show(mpc::floatParam((id + "x").c_str(), (name + " X").c_str(), 0.0f, 1.0f, 0.5f, "", 3));
                show(mpc::floatParam((id + "y").c_str(), (name + " Y").c_str(), 0.0f, 1.0f, 0.5f, "", 3));
            }
        show(mpc::intParam("pin_step", "Beat Step", 0, 16, 0));
        numbered("row", "Beat Row", 3, 255);
    }

    void addLoungeParams()
    {
        using namespace pinball;
        for (int i = 0; i < 4; ++i) show(mpc::intParam(("pin_vibe" + std::to_string(i + 1)).c_str(), (std::string("Letter ") + "VIBE"[i]).c_str(), 0, 2, 0));
        show(mpc::intParam("pin_tom", "Tom", 0, 5, 0));
        show(mpc::intParam("pin_conga", "Conga", 0, 5, 0));
        std::vector<std::string> looks;
        for (int i = 0; i <= 2 * kBallSizes; ++i) looks.push_back(std::to_string(i));
        for (int i = 1; i <= kBalls; ++i) show(mpc::choiceParam(("pin_look" + std::to_string(i)).c_str(), ("Ball Look " + std::to_string(i)).c_str(), looks, 0));
        show(mpc::intParam("pin_reel", "Reel", 0, kReelSteps - 1, 0));
        for (int i = 1; i <= kLayers; ++i) show(mpc::intParam(("pin_meter" + std::to_string(i)).c_str(), ("Meter " + std::to_string(i)).c_str(), 0, 12, 0));
        show(mpc::choiceParam("pin_party", "Party", { "Off", "On" }, 0));
        show(mpc::intParam("pin_bonus", "Bonus", 0, 7, 0));
        show(mpc::intParam("pin_smoke", "Smoke", 0, kSmokeSteps - 1, 0));
    }

    void addBeltParams()
    {
        auto numbers = [](int n) { std::vector<std::string> v; for (int i = 0; i < n; ++i) v.push_back(std::to_string(i)); return v; };
        for (int i = 0; i < 246; ++i) addOldStackParam(i);
        show(mpc::intParam("belt_best", "Best Belt", 0, kBeMost, 0));
        addParam(mpc::choiceParam("belt_speed", "Speed", { "Slow", "Normal", "Fast" }, 1));
        addParam(mpc::choiceParam("belt_style", "Style", { "Boom Bap", "Electro" }, 0));
        addParam(mpc::floatParam("belt_beatvol", "Beat Volume", -40.0f, 0.0f, -8.0f, "dB", 0));
        addParam(mpc::floatParam("belt_move", "Sled", 0.0f, 100.0f, 50.0f, "%", 0));
        show(mpc::choiceParam("belt_run", "Run Belt", { "Off", "On" }, 0));
        show(mpc::intParam("belt_score", "Belt Score", 0, kBeMost, 0));
        show(mpc::intParam("belt_level", "Belt Level", 0, 99, 1));
        show(mpc::intParam("belt_rows", "Belt Rows", 0, 9999, 0));
        show(mpc::intParam("belt_message", "Belt Text", 0, kNumBeMessages - 1, kBeTap));
        show(mpc::floatParam("belt_down", "Belt Down", 0.0f, 1.0f, 1.0f, "", 3));
        show(mpc::floatParam("belt_side", "Belt Side", 0.0f, 1.0f, 0.0f, "", 3));
        show(mpc::floatParam("belt_sledx", "Sled X", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::floatParam("belt_fall", "Fall", 0.0f, 1.0f, 1.0f, "", 3));
        static const int kOldSizes[5] = { 1, 2, 2, 3, 3 };
        for (int i = 0; i < 20; ++i)
            show(mpc::choiceParam(("belt_pad" + std::to_string(i + 1)).c_str(), ("Belt Pad " + std::to_string(i + 1)).c_str(), numbers(1 + (i < belt::kLanes ? belt::kJoker * kPadSizes : belt::kColours * kOldSizes[i / 4])), 0));
        for (int i = 1; i <= belt::kLanes; ++i) show(mpc::choiceParam(("belt_drop" + std::to_string(i)).c_str(), ("Falling Pad " + std::to_string(i)).c_str(), numbers(1 + belt::kJoker), 0));
        for (int i = 1; i <= 2 * belt::kMost; ++i) show(mpc::choiceParam(("belt_pile" + std::to_string(i)).c_str(), ("Pile Pad " + std::to_string(i)).c_str(), numbers(1 + belt::kWhite), 0));
        static const char* const kBand[belt::kColours] = { "Drums", "Bass", "Chords", "Melody" };
        for (int i = 0; i < belt::kColours; ++i) show(mpc::intParam(("belt_life" + std::to_string(i + 1)).c_str(), (std::string(kBand[i]) + " Left").c_str(), 0, kLifeSteps, 0));
        show(mpc::intParam("belt_party", "Full Band", 0, 1, 0));
        show(mpc::intParam("belt_misses", "Misses", 0, belt::kMayMiss + 1, 0));
        show(mpc::intParam("belt_combo", "Combo", 0, 3, 0));
        for (int i = 1; i <= belt::kMost; ++i) show(mpc::choiceParam(("belt_right" + std::to_string(i)).c_str(), ("Right Pad " + std::to_string(i)).c_str(), numbers(1 + belt::kWhite), 0));
        show(mpc::intParam("belt_next", "Next Pad", 0, belt::kJoker, 0));
        show(mpc::intParam("belt_gears", "Gears", 0, kGearSteps - 1, 0));
        show(mpc::intParam("belt_lamps", "Lamps", 0, belt::kMayMiss + 1, 0));
        for (int i = 1; i <= belt::kColours; ++i) show(mpc::intParam(("belt_wheel" + std::to_string(i)).c_str(), ("Wheel " + std::to_string(i)).c_str(), 0, kWheelSteps, 0));
    }

    // Names, order and ranges as in 3.1.0; Step Stack lies in archiv/
    void addOldStackParam(int i)
    {
        switch (i)
        {
        case 0:  show(mpc::intParam("stack_best", "Best Stack", 0, 9999999, 0)); break;
        case 1:  addParam(mpc::choiceParam("stack_style", "Old Style", { "Boom Bap", "Electro" }, 0)); break;
        case 2:  addParam(mpc::floatParam("stack_beatvol", "Old Beat Volume", -40.0f, 0.0f, -10.0f, "dB", 0)); break;
        case 3:  addParam(mpc::choiceParam("stack_first", "Start Level", { "1", "3", "5", "7", "9" }, 0)); break;
        case 4:  addParam(mpc::choiceParam("stack_gold", "Gold Pads", { "Off", "On" }, 1)); break;
        case 5:  addParam(mpc::floatParam("stack_move", "Move", 0.0f, 100.0f, 50.0f, "%", 0)); break;
        case 6:  show(mpc::choiceParam("stack_run", "Run Stack", { "Off", "On" }, 0)); break;
        case 7:  show(mpc::intParam("stack_score", "Stack Score", 0, 9999999, 0)); break;
        case 8:  show(mpc::intParam("stack_level", "Stack Level", 0, 99, 1)); break;
        case 9:  show(mpc::intParam("stack_rows", "Rows", 0, 999, 0)); break;
        case 10: show(mpc::intParam("stack_message", "Stack Text", 0, 7, 1)); break;
        case 11: show(mpc::intParam("stack_step", "Stack Step", 0, 16, 0)); break;
        case 12: show(mpc::floatParam("stack_light", "Light", 0.0f, 1.0f, 0.0f, "", 3)); break;
        case 13: show(mpc::choiceParam("stack_beam", "Beam", { "0", "1", "2", "3", "4", "5" }, 0)); break;
        case 14: show(mpc::floatParam("stack_beamx", "Beam X", 0.0f, 1.0f, 0.0f, "", 3)); break;
        case 15: show(mpc::choiceParam("stack_hit", "Pad Glow", { "Off", "On" }, 0)); break;
        case 16: show(mpc::floatParam("stack_hitx", "Pad Glow X", 0.0f, 1.0f, 0.0f, "", 3)); break;
        case 17: show(mpc::floatParam("stack_hity", "Pad Glow Y", 0.0f, 1.0f, 0.0f, "", 3)); break;
        case 18: show(mpc::choiceParam("stack_flash", "Row Flash", { "Off", "On" }, 0)); break;
        case 19: show(mpc::floatParam("stack_flashy", "Row Flash Y", 0.0f, 1.0f, 0.0f, "", 3)); break;
        case 20: show(mpc::intParam("stack_next", "Next Piece", 0, 48, 0)); break;
        case 21: show(mpc::intParam("stack_nextgold", "Next Gold", 0, 30, 0)); break;
        default: show(mpc::intParam(("stack_cell" + std::to_string(i - 21)).c_str(), ("Stack Cell " + std::to_string(i - 21)).c_str(), 0, 14, 0)); break;
        }
    }

    // The beat starts again from the beginning
    void quietTrack()
    {
        track_.silence();
        track_.at = 0.0;
        scratch_.silence();
        scratchAt_ = -1.0f;
        scratchWaits_ = false;
        tuneOpen_ = 0.0f;
        playing_ = pinball::kFirst;
        struck_ = 0;
        beatStep_ = -1;
    }

    void stopPinLearning() { piLearn_ = 0; piStartAfter_ = false; tell(kPiLearn, 0.0f); }
    void beginPinLearning() { piLearn_ = 1; piStartAfter_ = true; tell(kPiLearn, 1.0f); }
    bool pinPadsKnown() const { return getInt(kPiNote0) > 0 && getInt(kPiNote0 + 1) > 0 && getInt(kPiNote0 + 2) > 0; }

    void pinballPad(int note, bool down)
    {
        if (piLearn_ > 0)
        {
            if (!down) return;
            for (int i = 1; i < piLearn_; ++i) if (piLearned_[kPinOrder[i - 1]] == note) return;       // three different pads
            piLearned_[kPinOrder[piLearn_ - 1]] = note;
            bell(1 + piLearn_, 0.0f, 0.3f, 0.6f);
            if (++piLearn_ <= 3) return;
            for (int i = 0; i < 3; ++i) tell(kPiNote0 + i, (float)(piLearned_[i] + 1));
            const bool start = piStartAfter_;
            stopPinLearning();
            piStrange_ = 0;
            if (start) tell(kPiRun, 1.0f);
            return;
        }
        if (!pinPadsKnown()) { if (down) beginPinLearning(); return; }
        bool mine = false;
        for (int i = 0; i < 3; ++i)
        {
            if (getInt(kPiNote0 + i) != note + 1) continue;
            mine = true;
            piStrange_ = 0;
            if (!piRunning_) { if (down && pi_.wait <= 0.0f) tell(kPiRun, 1.0f); }
            else if (i == 2) pinballEvents(pi_.action(down));
            else
            {
                pi_.flipper(i, down);
                if (down && !pi_.tilt) lounge_.air(0.9f, 0.035f, 0.30f, 0.12f);          // a soft wooden clack
            }
        }
        if (!mine && down && ++piStrange_ >= 3)         // another scale, octave or pad bank: ask for the pads again
        {
            piStrange_ = 0;
            tell(kPiRun, 0.0f);
            piRunning_ = false;
            pi_.held[0] = pi_.held[1] = false;
            beginPinLearning();
        }
    }

    void followPinball()
    {
        using namespace pinball;
        const bool learn = getBool(kPiLearn);
        if (learn && piLearn_ == 0) { activate(5); tell(kPiRun, 0.0f); piLearn_ = 1; }
        else if (!learn) { piLearn_ = 0; piStartAfter_ = false; }
        bool run = getBool(kPiRun);
        if (run && !piRunning_ && !pinPadsKnown())      // first the pads, then the game
        {
            activate(5);
            tell(kPiRun, 0.0f);
            beginPinLearning();
            run = false;
        }
        if (run && !piRunning_)
        {
            activate(5);
            stopPinLearning();
            pi_.held[0] = pi_.held[1] = false;
            pi_.pulling = false;
            if (pi_.state != State::Play)
            {
                pi_.seed ^= clock_;
                pi_.ballsPerGame = getInt(kPiBalls) == 1 ? 5 : 3;
                pi_.newGame();
                quietTrack();
                piNew_ = false;
                dotsLeft_ = 0.0f;
            }
        }
        piRunning_ = run;
    }

    // The track belongs to Pinball or to Beat Belt; each has its own style and volume
    void followTrack(const mpc::Transport& t)
    {
        // It is in step with the MPC while its sequence plays, else it runs in the tempo of its style
        beatTempo_ = t.playing && t.tempoValid ? mpc::clamp((float)t.bpm, 40.0f, 240.0f) : style().bpm;
        if (t.playing && t.ppqValid) track_.at = std::fmod(std::fmax(t.ppqPos, 0.0) * 4.0, 64.0);
        const bool mine = getInt(kGame) == kBelt;
        const float v = get(mine ? kBeBeatVol : kPiBeatVol);
        const int look = getInt(mine ? kBeStyle : kPiStyle), game = mine ? kBelt : 5;
        beatWant_ = v > -39.5f ? std::pow(10.0f, v / 20.0f) : 0.0f;
        const bool playing = piRunning_ || beRunning_;
        // Style or volume was turned outside the game: the whole track for a moment
        if (game == heardGame_ && (v != heardBeat_ || look != heardStyle_)) beatTaste_ = 3.0f;
        heardBeat_ = v;
        heardStyle_ = look;
        heardGame_ = game;
        if (playing) beatTaste_ = 0.0f;
    }
    const beat::Style& style() const { return beat::kStyle[mpc::clamp(getInt(getInt(kGame) == kBelt ? kBeStyle : kPiStyle), 0, beat::kStyles - 1)]; }

    // --- Beat Belt
    void followBelt()
    {
        const bool run = getBool(kBeRun);
        if (run && !beRunning_)
        {
            activate(kBelt);
            if (!beKnown_ || be_.over)
            {
                be_.start(clock_);
                beKnown_ = true;
                quietTrack();
            }
        }
        beRunning_ = run;
    }

    // The place of the sled that the knob wants, 0-5; a finger that trembles between two places moves nothing
    int sledGoal() const
    {
        const int last = belt::kPlaces - 1;
        const float at = (1.0f - bePad_) * (float)last;
        return std::fabs(at - (float)be_.sled) > 0.62f ? mpc::clamp((int)std::lround(at), 0, last) : be_.sled;
    }

    void beltEvents(int e)
    {
        using namespace belt;
        if (e == 0) return;
        if (e & kCaught)                                // every colour sounds like its instrument
        {
            if (be_.caught == 1) hits_.hitSkin(150.0f, 0.5f);
            if (be_.caught == 2) bell(0, 0.0f, 0.34f, 0.7f);
            if (be_.caught == 3) { bell(2, 0.0f, 0.18f, 0.6f); bell(3, 0.0f, 0.18f, 0.6f); }
            if (be_.caught == 4) bell(6, 0.0f, 0.24f, 0.6f);
            if (be_.caught == kJoker) run({ 4, 7 }, 0.06f, 0.20f, 0.6f);
        }
        if (e & kMissed) { hits_.hitSkin(58.0f, 0.8f); lounge_.air(0.9f, 0.35f, 0.20f, 0.03f); }
        if (e & kSet)
        {
            track_.fill = 3;
            if (be_.chain > 1)
            {
                beCombo_ = 1.4f;
                beTimes_ = std::min(be_.chain - 1, 3);
                run({ 0, 2, 4, 5, 6, 7, 6, 7 }, 0.05f, 0.27f, 1.1f);
            }
            else if (e & kFullBand) run({ 0, 1, 2, 3, 4, 5, 6, 7 }, 0.06f, 0.25f, 1.1f);
            else                    run({ 2, 4, 5, 6 }, 0.07f, 0.25f, 0.8f);
        }
        if (e & kLevelUp) run({ 4, 6 }, 0.10f, 0.22f, 0.7f);
        if (be_.score > beBest_) beBest_ = std::min(be_.score, kBeMost);
        if (e & kLost)
        {
            run({ 5, 4, 2, 1, 0 }, 0.24f, 0.28f, 1.3f);
            tell(kBeRun, 0.0f);
            beRunning_ = false;
            beWait_ = 1.2f;
        }
    }

    void stepBelt()
    {
        const float dt = (float)tickSamples_ / sr_;
        if (beWait_ > 0.0f) beWait_ -= dt;
        if (!beRunning_) return;
        if (beCombo_ > 0.0f) beCombo_ -= dt;
        static const float kSpeeds[3] = { 0.75f, 1.0f, 1.3f };
        be_.sled = sledGoal();
        beltEvents(be_.tick(dt, kSpeeds[mpc::clamp(getInt(kBeSpeed), 0, 2)]));
        if (!beRunning_) return;
        float on[belt::kColours];                       // an instrument fades out in its last second
        for (int c = 0; c < belt::kColours; ++c) on[c] = std::fmin(1.0f, be_.life[c]);
        const float loud[beat::kLayers] = { on[0], std::fmax(0.4f, on[0]), on[0], on[1], on[2], on[3] };
        track_.step(style(), beatTempo_, dt, loud, false);
    }

    void showBelt(float seconds)
    {
        using namespace belt;
        const Game& g = be_;
        const bool on = beKnown_ && !g.over;
        tell(kBeRun, beRunning_ ? 1.0f : 0.0f);
        // The pad in the picture: size and height follow from how far it is; in steps of about two pixels
        const bool rolls = on && g.colour && g.fall < 0.0f, falls = on && g.colour && g.fall >= 0.0f;
        const float size = 1.0f / (1.0f + (1.0f - g.way) * (1.0f / kBeltFar - 1.0f)), y = (size - kBeltFar) / (1.0f - kBeltFar), down = std::floor(y * 150.0f) / 150.0f;
        for (int l = 0; l < kLanes; ++l)
        {
            const bool here = l == g.lane;
            tell(kBeTile0 + l, rolls && here ? (float)(1 + (g.colour - 1) * kPadSizes + std::min(kPadSizes - 1, (int)(y * (float)kPadSizes))) : 0.0f);
            tell(kBeDrop0 + l, falls && here ? (float)g.colour : 0.0f);
        }
        if (rolls)
        {
            tell(kBeDown, 1.0f - down);
            tell(kBeSide, down);
        }
        if (falls) tell(kBeFall, 1.0f - std::fmin(1.0f, g.fall * g.fall / (kFallEnd * kFallEnd)));
        // The sled glides to its place in a moment
        const float goal = (float)g.sled / (float)(kPlaces - 1), d = goal - beSled_, most = 9.0f * seconds * std::fmax(0.25f, std::fabs(d));
        beSled_ = std::fabs(d) < 0.01f ? goal : beSled_ + mpc::clamp(d, -most, most);
        tell(kBeSledX, beSled_);
        for (int s = 0; s < kStacks; ++s)
            for (int h = 0; h < kMost; ++h)
                tell((s < 2 ? kBePile0 + s * kMost : (int)kBePileRight0) + h, beKnown_ && h < g.height[s] ? (float)(g.dead[s][h] ? kWhite : g.pile[s][h]) : 0.0f);
        tell(kBeMisses, on || g.over ? (float)std::min(g.misses, kMayMiss + 1) : 0.0f);
        // The factory: gears turn faster with every level; the red lamp blinks when no more pad may be missed
        if (beRunning_) beTurn_ += seconds * std::fmin(14.0f, 7.0f + 0.5f * (float)g.level);
        if (beTurn_ >= (float)(kGearSteps * kWheelSteps * 10)) beTurn_ -= (float)(kGearSteps * kWheelSteps * 10);
        tell(kBeGears, on ? (float)((int)beTurn_ % kGearSteps) : 0.0f);
        tell(kBeLamps, on ? (g.misses < kMayMiss || (int)(beTurn_ / 4.0f) % 2 == 0 ? (float)std::min(g.misses, kMayMiss) : (float)(kMayMiss + 1)) : 0.0f);
        for (int c = 0; c < belt::kColours; ++c) tell(kBeWheel0 + c, on && g.life[c] > 0.0f ? (float)(1 + ((int)(beTurn_ * 0.7f) + 5 * c) % kWheelSteps) : 0.0f);
        tell(kBeNext, on ? (float)g.next : 0.0f);
        tell(kBeCombo, on && beCombo_ > 0.0f ? (float)beTimes_ : 0.0f);
        for (int c = 0; c < belt::kColours; ++c)        // blinks before it falls silent
        {
            const float left = g.life[c];
            const bool dark = left < 6.0f && (int)(left * 3.0f) % 2 == 0;
            tell(kBeLife0 + c, on && !dark ? std::ceil(left / kLife * (float)kLifeSteps) : 0.0f);
        }
        tell(kBeParty, on && g.full() ? 1.0f : 0.0f);
        tell(kBeScore, (float)std::min(g.score, kBeMost));
        tell(kBeBest, (float)beBest_);
        tell(kBeLevel, (float)std::min(g.level, 99));
        tell(kBeRows, (float)std::min(g.pads, 9999));
        int msg = kBeNone;
        if (!beRunning_ && getInt(kGame) != kBelt) msg = kBeTap;
        else if (!beKnown_) msg = kBeGo;
        else if (g.over) msg = kBeOver;
        else if (!beRunning_) msg = kBePause;
        tell(kBeMessage, (float)msg);
    }

    void stepPinball()
    {
        const float dt = (float)tickSamples_ / sr_;
        if (piStrangeLeft_ > 0.0f) piStrangeLeft_ -= dt;
        if (beatTaste_ > 0.0f)
        {
            static const float kAll[beat::kLayers] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
            beatTaste_ -= dt;
            track_.step(style(), beatTempo_, dt, kAll, false);
        }
        if (!piRunning_) { scratch_.speed = 0.0f; if (pi_.state == pinball::State::Over) pi_.tick(dt); return; }
        if (dotsLeft_ > 0.0f) dotsLeft_ -= dt;
        static const float kSpeeds[3] = { 0.8f, 1.0f, 1.2f };
        pinballEvents(pi_.tick(dt * kSpeeds[mpc::clamp(getInt(kPiSpeed), 0, 2)]));
        // A new layer begins with a bar, a lost one goes at once. The tune runs along silently until a hit opens it.
        if (pi_.layers < playing_) playing_ = pi_.layers;
        float loud[beat::kLayers];
        const bool solo = scratchAt_ >= 0.0f;           // the record is scratched: the beat drops out
        for (int i = 0; i < beat::kLayers; ++i) loud[i] = pi_.tilt || solo || i >= playing_ ? 0.0f : 1.0f;
        if (tuneOpen_ > 0.0f) tuneOpen_ -= dt;
        if (!pi_.tilt && !solo && (tuneOpen_ > 0.0f || pi_.party > 0.0f)) loud[beat::kLayers - 1] = 1.0f;
        track_.step(style(), beatTempo_, dt, loud, pi_.verse > 0 || pi_.party > 0.0f);
        const float sixteenths = dt * beatTempo_ / 15.0f;
        turn_ += 0.42f * dt;
        if (solo)
        {
            const float v = beat::strokeSpeed(scratchAt_);
            scratch_.speed = pi_.tilt ? 0.0f : v;
            turn_ += (0.9f * v - 0.42f) * dt;
            if ((scratchAt_ += sixteenths) >= 16.0f) { scratchAt_ = -1.0f; scratch_.speed = 0.0f; track_.fill = 2; }
        }
        turn_ -= std::floor(turn_);
        if (track_.shown == beatStep_) return;
        beatStep_ = track_.shown;
        if (beatStep_ == 0) playing_ = std::max(playing_, pi_.layers);
        if (scratchWaits_ && beatStep_ % 4 == 0) { scratchWaits_ = false; scratchAt_ = 0.0f; }
        // The bumpers that were hit since the last sixteenth
        using namespace pinball;
        if (struck_ & kKick)  hits_.hitKick(0.9f);
        if (struck_ & kClap)  hits_.hitClap(0.7f);
        if (struck_ & kHat)   hits_.open = 0.4f;
        if (struck_ & kTom)   hits_.hitSkin(98.0f, 0.8f);
        if (struck_ & kConga) hits_.hitSkin(205.0f, 0.6f);
        struck_ = 0;
    }

    // Lets the tune be heard for so many sixteenths, counted from now
    void openTune(float sixteenths) { tuneOpen_ = std::fmax(tuneOpen_, sixteenths * 15.0f / beatTempo_); }

    // The dot display: a text of higher rank is not replaced before its time is over
    void say(int what, int rank, float seconds)
    {
        if (dotsLeft_ > 0.0f && rank < dotsRank_) return;
        dots_ = what;
        dotsRank_ = rank;
        dotsLeft_ = seconds;
    }

    // A tone of the chord that the track plays now, so that all sounds of the table fit to it; 0-3 = low to high, 4-7 an octave higher
    float tone(int n) const { return 440.0f * std::pow(2.0f, (float)(style().chord[track_.bar()][n & 3] + 24 + 12 * (n >> 2) - 69) / 12.0f); }

    // A bell on a tone of the chord that plays now: 0-3 = low to high, 4-7 an octave higher
    void bell(int n, float later, float loud, float decay) { lounge_.ring(0.5f * tone(n), later, loud, decay); }
    // Some bells one after the other
    void run(std::initializer_list<int> notes, float apart, float loud, float decay)
    {
        float later = 0.0f;
        for (int n : notes) { bell(n, later, loud, decay); later += apart; }
    }

    void pinballEvents(int e)
    {
        using namespace pinball;
        if (e == 0) return;
        struck_ |= e & (kKick | kClap | kHat | kTom | kConga);
        // Hits: a dry click at once, the tune opens. Two beats for a small hit, two bars for a shot.
        if (e & (kTarget | kLane | kVibe)) { hits_.hat = 0.15f; openTune(8.0f); }
        if (e & (kRampDone | kOrbit | kTunnelIn | kLockIn | kLanesDone | kTargetsDone | kLayerWon)) openTune(32.0f);
        if (e & kSlingHit) { hits_.hitSkin(150.0f, 0.35f); lounge_.air(0.7f, 0.07f, 0.25f, 0.10f); }
        if (e & kShoot)    { hits_.hitSkin(62.0f, 0.55f); lounge_.air(0.8f, 0.55f, 0.04f, 0.22f); run({ 0, 1, 2, 4, 5 }, 0.075f, 0.20f, 0.6f); }
        if (e & kNudged)   { hits_.hitSkin(52.0f, 0.7f); say(kTextCareful, 1, 0.8f); }
        if (e & kLane)     bell(5, 0.0f, 0.26f, 0.6f), say(kTextLane, 1, 0.8f);
        if (e & kTarget)   bell(4, 0.0f, 0.26f, 0.6f), say(kTextTarget, 1, 0.8f);
        if (e & kVibe)     bell(6, 0.0f, 0.28f, 0.9f), say(kTextLetter, 1, 1.0f);
        if (e & kOnRamp)   { run({ 0, 2, 4 }, 0.09f, 0.24f, 0.6f); openTune(8.0f); }
        if (e & kTunnelIn) { lounge_.air(0.9f, 0.8f, 0.16f, 0.03f); run({ 5, 4, 2, 1, 0 }, 0.13f, 0.27f, 0.9f); say(kTextTunnel, 2, 1.6f); }
        if (e & kTubeUp)   { lounge_.air(0.9f, 0.6f, 0.05f, 0.28f); run({ 1, 2, 4, 5, 6 }, 0.07f, 0.22f, 0.7f); say(kTextTube, 1, 1.0f); }
        if (e & kLockIn)   { hits_.hitSkin(70.0f, 0.5f); run({ 0, 1, 2, 3 }, 0.03f, 0.20f, 1.0f); say(kTextLock, 2, 1.2f); }
        if (e & kLockOut)  { lounge_.air(0.7f, 0.2f, 0.10f, 0.25f); bell(4, 0.0f, 0.24f, 0.5f); }
        if (e & kMagnet)   { run({ 4, 2, 4, 6 }, 0.10f, 0.26f, 0.6f); say(kTextMagnet, 3, 1.4f); }
        if (e & kOrbit)       say(kTextOrbit, 2, 1.2f);
        if (e & kLanesDone)   run({ 4, 5, 6 }, 0.08f, 0.24f, 0.8f), say(kTextLanes, 2, 1.5f);
        if (e & kTargetsDone) run({ 2, 4, 5, 6 }, 0.08f, 0.24f, 0.8f), say(kTextTargets, 2, 1.5f);
        if (e & kRampDone)    say(kTextRamp, 2, 1.2f);
        if (e & kVibeDone)    { say(kTextVibe, 4, 3.0f); if (scratchAt_ < 0.0f) scratchWaits_ = true; }
        if (e & kJackpot)     { run({ 0, 2, 4, 5, 6, 7 }, 0.06f, 0.25f, 0.9f); say(kTextJackpot, 4, 1.8f); }
        if (e & kLayerWon)    { say(kTextWon + pi_.layers - 1, 4, 2.0f); track_.fill = 3; }
        if (e & kMulti)       { run({ 0, 1, 2, 3, 4, 5, 6, 7 }, 0.08f, 0.25f, 1.1f); say(kTextMulti, 5, 2.5f); }
        if (e & kSaved)       { run({ 2, 4 }, 0.12f, 0.26f, 0.7f); say(kTextSaved, 3, 1.5f); }
        if (e & kTilted)      { hits_.hitSkin(45.0f, 0.9f); lounge_.air(1.0f, 0.9f, 0.08f, 0.02f); say(kTextTilt, 6, 3.0f); }
        if (pi_.score > piBest_) { if (piBest_ > 0 && !piNew_) { piNew_ = true; say(kTextRecord, 3, 2.0f); } piBest_ = pi_.score; }
        if (e & kOver)      { run({ 5, 4, 2, 1, 0 }, 0.24f, 0.28f, 1.3f); say(kTextOver, 7, 600.0f); tell(kPiRun, 0.0f); piRunning_ = false; }
        else if (e & kLost) { run({ 4, 2, 0 }, 0.18f, 0.28f, 1.0f); say(kTextLost, 4, 1.8f); }
    }

    void showPinball()
    {
        using namespace pinball;
        const Game& g = pi_;
        ++piShown_;
        if (g.inPlay() > 1 && piShown_ % 4 == 3) return;        // several balls: 30 instead of 40 pictures a second, the MPC draws them all
        for (int i = 0; i < kBalls; ++i)
        {
            const Ball& b = g.ball[i];
            const bool above = b.where == Where::Ramp && b.ramp != 4;
            int look = 0;
            if (b.where != Where::Off && !b.tunnel && b.y < kFieldH + 12.0f)
            {
                float x, y;
                const float s = tilted(b.x, b.y, x, y), high = above ? kPiLift + 9.0f : kPiLift;
                look = 1 + mpc::clamp((int)((s - kTiltFar) / (1.0f - kTiltFar) * (float)kBallSizes), 0, kBallSizes - 1) + (above ? kBallSizes : 0);
                tell(kPiBall0 + 2 * i, puckAt(x, kFieldW));
                tell(kPiBall0 + 2 * i + 1, 1.0f - puckAt(y - high * s, kFieldH));
            }
            tell(kPiLook0 + i, (float)look);
        }
        for (int s = 0; s < 2; ++s)
        {
            tell(kPiFlip0 + s, std::round((kFlips[s].down - g.angle[s]) / (kFlips[s].down - kFlips[s].up) * (float)kFlipSteps));      // the upper flippers follow it
            tell(kPiSling0 + s, g.slingHit[s] > 0.09f ? 1.0f : (g.slingHit[s] > 0.0f ? 2.0f : 0.0f));
            tell(kPiMagnet0 + s, g.magnet[s] ? 1.0f : 0.0f);
        }
        for (int i = 0; i < kBumpers; ++i)
            tell(i < 3 ? kPiBumper0 + i : kPiDrum0 + i - 3, g.bumperHit[i] > 0.0f ? (float)mpc::clamp(1 + (int)((0.3f - g.bumperHit[i]) / 0.06f), 1, 5) : 0.0f);
        for (int i = 0; i < 3; ++i) tell(kPiLane0 + i, g.lane[i] ? 1.0f : 0.0f);
        const bool flash = g.party > 0.0f && g.party < 4.0f && (int)(g.party * 5.0f) % 2 == 0;       // the letters blink before they go out
        for (int i = 0; i < 4; ++i) tell(kPiVibe0 + i, g.vibeHit[i] > 0.0f ? 2.0f : (g.vibe[i] && !flash ? 1.0f : 0.0f));
        for (int i = 0; i < 4; ++i)                     // a target falls in two pictures
        {
            const int now = getInt(kPiTarget0 + i), want = g.targetUp[i] ? 0 : 2;
            if (now != want) tell(kPiTarget0 + i, (float)(now == 1 ? want : 1));
        }
        for (int i = 0; i < kLayers; ++i)
            tell(kPiTrack0 + i, i < g.layers ? 2.0f : (i == g.layers ? 1.0f : 0.0f));
        // Slow things: the record 10 times a second (while it is scratched with every picture), reels and meters in between
        if (piShown_ % 4 == 0 || scratchAt_ >= 0.0f) tell(kPiDisc, (float)mpc::clamp((int)(turn_ * kDiscSteps), 0, kDiscSteps - 1));
        if (piRunning_ && piShown_ % 6 == 1) tell(kPiSmoke, (float)(piShown_ / 6 % kSmokeSteps));        // it rises, about three seconds for one round
        if (piRunning_ && piShown_ % 4 != 0) tell(kPiReel, (float)((int)(track_.at * 2.0) % kReelSteps));
        if (piShown_ % 4 == 2 || !piRunning_)
            for (int i = 0; i < kLayers; ++i)
            {
                float m = piRunning_ && beatWant_ > 0.0f ? track_.level[i] : 0.0f;
                if (i == g.layers && i < kLayers && m < 0.3f) m = 0.95f * (float)g.progress / (float)kNeed[i];
                static const float kLevels[5] = { 0.0f, 3.0f, 6.0f, 9.0f, 11.0f };
                tell(kPiMeter0 + i, kLevels[mpc::clamp((int)std::ceil(m * 4.0f - 0.2f), 0, 4)]);
            }
        tell(kPiPlunger, g.pulling ? std::round(g.pull * 8.0f) : 0.0f);
        tell(kPiParty, g.party > 0.0f && !flash ? 1.0f : 0.0f);
        tell(kPiBonus, (float)(g.multiplier + (g.party > 0.0f ? 4 : 0)));
        if (piRunning_) tell(kPiArrow, piShown_ / 10 % 3 < 2 ? (float)(1 + (g.multi ? kLayers : std::min(g.layers, kLayers - 1))) : 0.0f);     // blinks where the next goal is
        tell(kPiSave, g.state == State::Play && g.save > 0.0f && (g.save > 4.0f || (int)(g.save * 5.0f) % 2 == 0) ? 1.0f : 0.0f);
        tell(kPiStep, piRunning_ ? (float)(1 + track_.shown) : 0.0f);
        tell(kPiScore, (float)g.score);
        tell(kPiBest, (float)piBest_);
        tell(kPiBallNo, (float)g.ballNo);
        tell(kPiMult, (float)g.multiplier);
        int text = kTextName;
        if (dotsLeft_ > 0.0f) text = dots_;
        else if (piRunning_ && g.waitingBall() >= 0) text = kTextPull;
        else if (piRunning_ && g.multi) text = kTextJackpots;
        else if (piRunning_ && g.layers < kLayers)
        {
            text = kTextGoal + g.progress;
            for (int i = kFirst; i < g.layers; ++i) text += kNeed[i];
        }
        tell(kPiDots, (float)text);

        const bool blink = (clock_ / (uint32_t)(0.25f * sr_)) % 2 == 0;
        for (int i = 0; i < 3; ++i)
        {
            float look = 1.0f;
            if (piLearn_ > 0) look = i == kPinOrder[piLearn_ - 1] && blink ? 1.0f : 0.0f;
            else if ((piRunning_ && (i < 2 ? g.held[i] : g.pulling))) look = 2.0f;
            tell(kPiPad0 + i, look);
        }
        int msg = kPiNone;
        if (piLearn_ > 0) msg = kPiLearn1 + piLearn_ - 1;
        else if (piStrangeLeft_ > 0.0f) msg = kPiStrange;
        else if (!piRunning_ && getInt(kGame) != 5) msg = kPiTap;
        else if (g.state == State::Idle) msg = kPiGo;
        else if (g.state == State::Over) msg = kPiOver;
        else if (!piRunning_) msg = kPiPause;
        tell(kPiMessage, (float)msg);
    }

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name         = "Vintage Games";
        info.vendor       = "Nuxman";                         // must match plugin.json "manufacturer"
        info.uniqueId     = MPC_FOURCC('N', 'k', 'g', '7');   // must match plugin.json "uid"
        info.version      = 3910;                             // 3.9.1.0
        info.isInstrument = true;                             // so that the pads reach the game
        info.numInputs    = 0;
        info.numOutputs   = 2;
        return info;
    }

    pong::Game game_;
    breakout::Game bo_;
    racer::Game ra_;
    duel::Game du_;
    pinball::Game pi_;
    belt::Game be_;
    bool  beRunning_ = false, beKnown_ = false;                         // beKnown_: a game was started
    int   beBest_ = 0, beTimes_ = 0;                                    // beTimes_: 1-3 = combo x3, x5, x8
    float bePad_ = 0.5f, beSled_ = 0.6f, beWait_ = 0.0f, beCombo_ = 0.0f, beTurn_ = 0.0f;       // beSled_: where the sled is drawn, 0-1; beCombo_: seconds
    std::vector<int16_t> music_;            // left, right, left ...
    double musicAt_ = 0.0, musicStep_ = 1.0, musicRate_ = 44100.0;
    float musicLevel_ = 0.0f, musicWant_ = 0.0f, musicFade_ = 0.001f, musicTaste_ = 0.0f, heardVolume_ = -12.0f, heardMusic_ = -10.0f;
    int   page_ = 0, pageGame_ = 0;
    bool  pageKnown_ = false;
    float knobSeen_[kNumKnobs] = {}, knobGoal_[kNumKnobs] = {}, knobRest_[kNumKnobs] = {};      // the Q-Links, see followKnobs
    bool  piRunning_ = false, piStartAfter_ = false, piNew_ = false;
    int   piLearn_ = 0, piLearned_[3] = {}, piStrange_ = 0, piBest_ = 0, piShown_ = 0, dots_ = 0, dotsRank_ = 0;
    float piStrangeLeft_ = 0.0f, dotsLeft_ = 0.0f;
    beat::Drums hits_;                                                  // the bumpers
    beat::Track track_;                                                 // the track that grows
    beat::Scratch scratch_;
    beat::Lounge lounge_;                                               // bells and air
    float scratchAt_ = -1.0f, tuneOpen_ = 0.0f, turn_ = 0.0f;           // sixteenths since the scratch began, -1 = none; seconds; the record, 0-1
    bool  scratchWaits_ = false;
    int   playing_ = pinball::kFirst, struck_ = 0, beatStep_ = -1;      // layers that are heard; bumpers for the next sixteenth
    float beatTempo_ = 90.0f, beatWant_ = 0.0f, beatTaste_ = 0.0f, heardBeat_ = -10.0f;
    int   heardStyle_ = 0, heardGame_ = -1;
    bool  duRunning_ = false;
    int   duAsk_ = -1, duHeard_[2] = {}, duCell_ = 0, duDot_ = 0, duLead_ = -1;      // duAsk_: the player who chooses a control
    float duKnob_[kNumDuelKnobs] = {}, duMoved_[kNumDuelKnobs] = {}, duWheel_[2] = { -1.0f, -1.0f }, duTrailX_ = 0.0f, duTrailY_ = 0.0f;
    bool  raRunning_ = false, held_[128] = {};
    int   raBest_ = 0, gasNote_ = 0, shown_ = 0;
    float bannerScale_ = 1.0f;
    int   roadCount_ = 0, roadBend_ = 8, roadPhase_ = 0, roadGear_ = 0;
    float steerPad_ = 0.5f, pedal_ = 0.0f, checkLeft_ = 0.0f, hills_ = 0.0f;
    float engineLevel_ = 0.0f, engineHz_ = 42.0f, enginePhase_ = 0.0f, engineLow_ = 0.0f;
    float engineSmooth_ = 0.001f, engineTone_ = 0.1f, noiseWant_ = 0.0f, noiseLevel_ = 0.0f, noiseLow_ = 0.0f;
    int   engineCount_ = 0;
    uint32_t noise_ = 12345u;
    bool  boRunning_ = false;
    int   best_ = 0, nextCell_ = 0;
    int   dot_ = 0, lead_ = -1;           // trail: the dot to move next, the ball it follows
    float trailX_ = 0.0f, trailY_ = 0.0f;
    float sr_ = 44100.0f;
    int   tickSamples_ = 88, untilTick_ = 0, untilShow_ = 0, quiet_ = 0;
    uint32_t clock_ = 0;
    int   seen_ = kSeenNone, seenLeft_ = 0;
    bool  running_ = false;
    float knob_[kPaddles] = { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
    float wheel_[kPaddles] = { -1.0f, -1.0f, -1.0f, -1.0f, -1.0f };   // where a wheel wants the paddle, -1 = nothing to do
    Touch touch_;                         // the finger on the strip (pitch bend)

    float phase_ = 0.0f, phaseInc_ = 0.0f, level_ = 0.0f, fade_ = 0.01f;
    float beepL_ = 0.8f, beepR_ = 0.8f;
    int   beepLeft_ = 0, fanfare_ = 0;
    const float* tune_ = nullptr;         // notes still to come
    int   tuneLeft_ = 0;
    bool  boOdd_ = false;
    int   poDot_ = 0, poDots_ = 0;              // the dot that moves next; how many lie behind the ball
    float tuneSeconds_ = 0.1f, slide_ = 0.0f;   // slide: Hz per second
};

MPC_PLUGIN_ENTRY(VintageGames)
