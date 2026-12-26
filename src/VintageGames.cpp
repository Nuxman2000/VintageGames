// Vintage Games - classic games for the Q-Links, by Nuxman
//
// "Game" says which game the pads play, "Page" which one is visible (0 = start page, else 1 + game). A plugin cannot open another page, so all
// games lie on one. The Q-Links turn 16 neutral parameters "Knob 1-16", which followKnobs() hands on to the visible game.
//   0 Scope Tennis          pong_game.h, here. Its picture is made of parameters: the MPC redraws a control whenever the plugin changes its parameter.
//   1 Break Beat Box        \
//   3 Beat Belt              |  live_games.h: since 5.0.0 the plugin draws them itself into a canvas of the page (game_screen.h, screendraw.cpp,
//   4 Break Beat Box Duo     |  after an idea of Tuner by Jacob Sabella, MIT). The games, their music and pictures are in src/games/.
//   5 Pinball                |
//   6 Astro Slay            /
//   2 Coast Run             racer_game.h, here. The road is drawn live as well (road_screen.h, road_view.h), the instruments of the machine are controls.
//
// Threads: the audio thread plays the games; watchScreen() starts and stops the drawing thread of screendraw.cpp with the pages and loads pictures;
// playMusic() calculates the music of the live games.
//
// Signal flow:  knobs, pads -> game (500 steps a second) -> events -> beeps or noises + music -> Volume -> limiter -> output
//               Content/Coast Run.wav -> Music Volume (silent while the MPC's sequence plays) -^
//
// Parameters are for ever: order, ids and names of all of them must stay, or saved projects break. New ones go to the END.
// Without a use now, but they have to stay: "Column ..." (a page of 1.0.0), "deca_..." (Pentathlon), "stack_..." (Step Stack), and since 5.0.0
// "breakout_...", "duel_...", "pin_..." and "belt_..." (the pictures and settings of the games before they were drawn live; the live ones have
// "live_..."). test/paramlist.cpp writes the list, test/params_4.0.2.txt is what it has to agree with.
//
// "Left" and "Right" of Scope Tennis are only what the players turn. What is shown is a separate parameter, because the computer can move a paddle
// too and the knob can have a gear. The paddles also follow the mod wheel (CC 1) and pitch bend, from the MPC's touch strip or from a MIDI keyboard:
// "Wheels" says which one moves which paddle. With the mod wheel the paddle goes where the wheel is. "Strip Feel" is for pitch bend: like a touchpad
// (Fine, Medium: the MOVEMENT of the finger counts, slow = precise, fast = far) or Direct, like the mod wheel. Strip or knob: whichever moved last
// leads. The strip of the MPC Live III sends pitch bend in its mode Pitch Bend, and the middle (-1 or 0) when the finger lifts: the middle is
// therefore ignored, so that the paddle stays where it was.

#include "mpc_plugin.h"
#include "dsp/wav.h"
#include "pong_game.h"
#include "racer_game.h"
#include "road_screen.h"
#include "game_screen.h"
#include "game_sound.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <thread>
#include <vector>
#if defined(__linux__)
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace {

// Sizes that the games of 4.0.2 and before had. They only count parameters now.
namespace old
{
constexpr int kBalls = 3, kCells = 80, kMaxLives = 5, kShots = 3, kNumExtras = 7;                       // Break Beat Box; all games had three balls
constexpr int kDuelExtras = 4, kDuelCells = 50, kLayers = 6, kMostPoints = 9999990, kPiTexts = 39, kPiMessages = 9;       // Duo; Pinball
constexpr int kLanes = 4, kMost = 9, kColours = 4, kJoker = 5, kWhite = 6, kMayMiss = 3;               // Beat Belt
constexpr int kDuelCell[kDuelCells] = { 1, 0, 9, 0, 1, 2, 4, 6, 8, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 11, 0, 5, 6, 0, 11, 0, 6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 3, 5, 7, 1, 2, 0, 9, 0, 2 };
}

constexpr int kOldCars = 3;         // Coast Run had three cars when its parameters got their numbers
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
    kBoDot0  = kBoBall0 + 2 * old::kBalls,         // x, y of five dots behind the ball
    kNumDots = 5,
    kBoCap0  = kBoDot0 + 2 * kNumDots,                  // x, y of six extras
    kBoCell0 = kBoCap0 + 2 * kOldExtras,
    // --- since 1.4.0: Coast Run
    kRaBest = kBoCell0 + old::kCells,
    kRaSteer,                           // the knob, 0-100 % (100 = right)
    kRaTraffic,                         // number of cars
    kRaMode,                            // steering: Direct (place on the road) / Wheel (like a steering wheel)
    kRaRun,
    // written by the plugin only (road, hills, cars, strip, detail, scene and gate: without a use since 4.0.0)
    kRaScore, kRaTime, kRaStage, kRaSpeed, kRaPedal, kRaWay, kRaMessage,
    kRaRoad0,                           // six strips
    kNumRoads = 6,
    kRaHills = kRaRoad0 + kNumRoads,
    kRaX, kRaY, kRaLook,                // your own car: middle of the picture, 0-2 = left, straight, right
    kRaCar0,                            // x, y, look of the others, the furthest first
    // --- since 1.4.1
    kRaStrip = kRaCar0 + 3 * kOldCars,      // which road strip is visible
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
    kDuDot0  = kDuBall0 + 2 * old::kBalls,
    kDuCap0  = kDuDot0 + 2 * kNumDots,
    kDuCell0 = kDuCap0 + 2 * old::kDuelExtras,
    // --- since 1.8.0: start page and pinball
    kPage = kDuCell0 + old::kDuelCells,    // 0 = start page, 1 + game = this game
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
    kPiHigh0 = kPiBall0 + 2 * old::kBalls,
    kPiStep = kPiHigh0 + 2 * old::kBalls,
    kPiRow0,                            // unused since 2.0.0
    // --- since 1.9.0
    kMusic = kPiRow0 + 3,               // volume of the music, lowest = off
    // --- since 2.0.0: the pinball table with two levels
    kPiStyle, kPiBeatVol,               // style and volume of the track
    kPiTrack0,                          // each layer: 0 = locked, 1 = next, 2 = plays; + 3 in the second style
    kPiMagnet0 = kPiTrack0 + old::kLayers,
    // --- since 3.0.0: the leaned table with the small room
    kPiVibe0 = kPiMagnet0 + 2,          // letters V I B E: dark, lit, just hit
    kPiDrum0 = kPiVibe0 + 4,            // bumpers TOM and CONGA
    kPiLook0 = kPiDrum0 + 2,            // each ball: 0 = none, 1-4 = its size, 5-8 = the same above the ramps
    kPiReel  = kPiLook0 + old::kBalls,      // the reels of the tape machine
    kPiMeter0,                          // six meters
    kPiParty = kPiMeter0 + old::kLayers,    // warm light during the party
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
    kBePile0 = kBeDrop0 + old::kLanes, // left stack from the bottom, middle stack: 0 = none, 1-4 = colour, 5 = joker, 6 = white
    kBeLife0 = kBePile0 + 2 * old::kMost,      // how long each instrument still plays
    kBeParty = kBeLife0 + old::kColours,       // all four play
    // --- since 3.3.0
    kBeMisses,
    kBeCombo,
    kBePileRight0,                      // the third stack
    // --- since 3.4.0
    kBeNext = kBePileRight0 + old::kMost,      // the pad in the window NEXT: 0 = none, 1-4 = colour, 5 = joker
    kBeGears,                           // the big gears turn while the game runs, 0-23
    kBeLamps,                           // so many pads were missed, 4 = the red lamp is dark for a moment
    kBeWheel0,                          // the gear of each instrument: 0 = stands still, 1-18 = turns
    kBeEnd = kBeWheel0 + old::kColours - 1,
    // --- since 3.5.0: the laser of Break Beat Box and its backgrounds
    kBoField,                           // background 0-7
    kBoLaser,                           // the paddle carries its guns
    kBoShown,                           // which extra works, laser included ("Extra" knows only the first six)
    kBoCapLaser,                        // x, y of the falling extra
    kBoShot0 = kBoCapLaser + 2,         // for each pair of beams: x, y and y, visible and visible
    kBoShotEnd = kBoShot0 + 5 * old::kShots - 1,
    // --- since 3.6.0: Scope Tennis on the tube of an oscilloscope, Coast Run in an arcade machine
    kPoDot0,                            // x, y of five dots behind the ball
    kPoTrail = kPoDot0 + 2 * kNumDots,  // are they visible
    kRaDigit0,                          // time (2 digits), score (6), best (6), stage (2), speed (3): 0 = dark, else digit + 1
    kRaDigitEnd = kRaDigit0 + 18,
    // --- since 3.8.0: help
    kHelp,                              // the card "HOW TO PLAY" lies over the field
    kHelpAsk,                           // "?" on a tile was touched: 1 + game
    kHelpSeen,                          // one bit for each game: its card has been shown
    // --- since 4.0.0: the road is drawn live
    kRaFinger,                          // the finger on the road: its movement steers, see followFinger()
    kRaRate,                            // pictures of the road in a second
    // --- since 5.0.0: the games that are drawn live (live_games.h)
    kLvRun,                             // START / PAUSE of all five; switched off by the plugin when a game is over
    kLvMusic,                           // music on / off
    kLvLeft, kLvRight,                  // the places of ship, sled and paddles, 0-100, 100 = right or up
    kLvSpeed, kLvPlayers,
    kLvLearn,                           // on: the next pads become left, middle, right
    kLvNote0,                           // the learned pads: note + 1, 0 = none
    kLvFingerL = kLvNote0 + 3, kLvFingerR,      // a finger on the picture
    kLvStyle,                           // the music of Beat Belt
    kLvControl,                         // what moves the sled of Beat Belt: 0 = not asked yet, 1 Q-Link, 2 pads
    kLvBeltL, kLvBeltR,                 // the two pads (or keys) for that: note + 1, 0 = none
    kLvBest0,                           // best scores, in the order of GameNo
    kNumParams = kLvBest0 + kGames
};

constexpr int kPadSteps = 122;      // paddle positions 0..122, must match art/make_skin.py
constexpr int kRows     = 26;       // rows of 20 pixels on page BLOCK
constexpr float kTickSeconds = 0.002f;

enum MidiSeen { kSeenNone = 0, kSeenMod, kSeenBend, kSeenOther };

enum Message { kMsgNone = 0, kMsgStart, kMsgPause, kMsgLeftWins, kMsgRightWins, kMsgTap };
constexpr float kParkX = 1.0f, kParkY = 52.0f / 520.0f;
constexpr int   kTimeSteps = 32;
// Coast Run, must match art/racer_skin.py
enum RaMessage { kRaNone = 0, kRaStart, kRaPause, kRaCheck, kRaOver, kRaTap, kNumRaMessages };
constexpr int   kPedalMiddle = 10, kWaySteps = 40;
constexpr int   kSizes = 9, kColours = 3, kStripFrames = 23, kHillSteps = 125, kScenes = 3, kGates = 24;     // only for the ranges of the parameters without a use
constexpr int   kRoadRates[4] = { 20, 30, 40, 60 };
constexpr int   kBallSizes = 4, kReelSteps = 24, kSmokeSteps = 20, kFlipSteps = 8, kDiscSteps = 24, kBurst = 12, kBeMost = 9999999, kLifeSteps = 12, kGearSteps = 24, kWheelSteps = 18, kPadSizes = 10;      // also
constexpr int   kNumPages = 8;
// What the Q-Links 1-16 turn on the page of a game, -1 = nothing. 13, 9, 5, 1 = first column from the top
constexpr int   kKnobs[kNumPages][kNumKnobs] = {
    { -1, -1, -1, -1, -1, -1, -1, -1, kMusic, -1, -1, -1, kVolume, -1, -1, -1 },
    { kRight, kVolume, -1, -1, kSpeed, kRate, -1, -1, kPlayers, kGear, kWheels, -1, kLeft, kLevel, kStripFeel, -1 },
    { -1, -1, -1, -1, -1, -1, -1, -1, kLvSpeed, -1, -1, -1, -1, -1, -1, -1 },          // the live games turn 13 (volume) and 1 (ship, paddle, sled) themselves
    { kRaSteer, kRaMode, -1, -1, kRaTraffic, kRaRate, -1, -1, kMusic, -1, -1, -1, kVolume, -1, -1, -1 },
    { -1, -1, -1, -1, kLvStyle, -1, -1, -1, kLvSpeed, -1, -1, -1, -1, -1, -1, -1 },
    { -1, -1, -1, -1, kLvPlayers, -1, -1, -1, kLvSpeed, -1, -1, -1, -1, -1, -1, -1 },
    { -1, -1, -1, -1, -1, -1, -1, -1, kLvSpeed, -1, -1, -1, -1, -1, -1, -1 },
    { -1, -1, -1, -1, -1, -1, -1, -1, kLvSpeed, -1, -1, -1, -1, -1, -1, -1 } };
// What the MPC writes when a Q-Link is turned, in the order of kKnobs. The last line: Break Beat Box Duo with two players
constexpr const char* kKnobNames[kNumPages + 1][kNumKnobs] = {
    { "", "", "", "", "", "", "", "", "Music", "", "", "", "Volume", "", "", "" },
    { "Right Paddle", "Volume", "", "", "Ball Speed", "Pictures", "", "", "Players", "Gear", "Wheels", "", "Left Paddle", "Computer", "Strip Feel", "" },
    { "Paddle", "", "", "", "", "", "", "", "Speed", "", "", "", "Volume", "", "", "" },
    { "Steering", "Steer Mode", "", "", "Traffic", "Pictures", "", "", "Music", "", "", "", "Volume", "", "", "" },
    { "Sled", "", "", "", "Style", "", "", "", "Speed", "", "", "", "Volume", "", "", "" },
    { "Red Paddle", "", "", "", "Players", "", "", "", "Speed", "", "", "", "Volume", "", "", "" },
    { "", "", "", "", "", "", "", "", "Speed", "", "", "", "Volume", "", "", "" },
    { "Ship", "", "", "", "", "", "", "", "Speed", "", "", "", "Volume", "", "", "" },
    { "Blue Paddle", "", "", "", "Players", "", "", "", "Speed", "", "", "", "Red Paddle", "", "", "" } };
constexpr int   kDuoPage = 5, kPinballPage = 6;
constexpr int   kCoastPage = 3;         // Coast Run in "Page"
constexpr float kLoudest = 2.0f;        // Volume = 0 dB; the limiter catches what gets too loud
constexpr double kIntroPart = 0.2;      // Coast Run.wav: 2 bars of introduction, then 8 that repeat (art/music.py)

} // namespace

#include "live_games.h"

class VintageGames : public mpc::Plugin
{
    template <class Host> friend class LiveGames;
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
        show(mpc::choiceParam("pin_style", "Style", { "Boom Bap", "Electro" }, 0));
        show(mpc::floatParam("pin_beatvol", "Beat Volume", -40.0f, 0.0f, -10.0f, "dB", 0));
        for (int i = 1; i <= old::kLayers; ++i) show(mpc::intParam(("pin_track" + std::to_string(i)).c_str(), ("Track " + std::to_string(i)).c_str(), 0, 5, i == 1 ? 1 : 0));
        for (int i = 1; i <= 2; ++i) show(mpc::intParam(("pin_magnet" + std::to_string(i)).c_str(), ("Magnet " + std::to_string(i)).c_str(), 0, 1, 1));
        addLoungeParams();
        addBeltParams();
        addLaserParams();
        addDeviceParams();
        addLiveParams();
        //                               vol  left pl sp right lv gear
        addGame("Scope Tennis 1 Player",     0, { -12, 50, 0, 1, 50, 1, 2 });
        addGame("Scope Tennis 2 Players",    0, { -12, 50, 1, 1, 50, 1, 2 });
        addGame("Scope Tennis Hard Match",   0, { -12, 50, 0, 2, 50, 2, 2 });
        addGame("Scope Tennis Demo",         0, { -12, 50, 2, 1, 50, 2, 2 });
        addGame("Break Beat Box",          1, { -12, 50, 0, 1, 50, 1, 2 });
        addGame("Coast Run",         2, { -12, 50, 0, 1, 50, 1, 2 });
        addGame("Break Beat Box Duo",  4, { -12, 50, 0, 1, 50, 1, 2 });
        addGame("Pinball",           5, { -12, 50, 0, 1, 50, 1, 2 });
        addGame("Beat Belt",         3, { -12, 50, 0, 1, 50, 1, 2 });
        addGame("Astro Slay",        6, { -12, 50, 0, 1, 50, 1, 2 });
    }

    ~VintageGames() override
    {
        quit_ = true;
        if (watcher_.joinable()) watcher_.join();
        if (band_.joinable()) band_.join();
    }

    void prepare(double sampleRate, int) override
    {
        sr_ = (float)sampleRate;
        live_.prepare(sr_);
        if (!watcher_.joinable()) watcher_ = std::thread([this] { watchScreen(); });
        if (!band_.joinable()) band_ = std::thread([this] { playMusic(); });
        tickSamples_ = (int)(sr_ * kTickSeconds);
        if (tickSamples_ < 1) tickSamples_ = 1;
        engineSmooth_ = 1.0f - std::exp(-1.0f / (0.04f * sr_));
        engineTone_ = 1.0f - std::exp(-6.2832f * 900.0f / sr_);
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
        live_.reset();
        liveTail_ = 0;
        tune_ = nullptr;
        slide_ = 0.0f;
        for (int s = 0; s < kPaddles; ++s)
        {
            knob_[s] = get(knobIndex(s)) * 0.01f;
            wheel_[s] = -1.0f;
            pad(s) = 1.0f - knob_[s];
        }
        ra_ = racer::Game();
        raRunning_ = false;
        std::fill(held_, held_ + 128, false);
        pedal_ = checkLeft_ = 0.0f;
        raBest_ = std::max(raBest_, getInt(kRaBest));
        fingerSeen_ = get(kRaFinger);
        fingerRest_ = 0.0f;
    }

    // The scores as on the old machines, with zeros in front
    // The Q-Links are called what they turn in the open game. Before the first block: the names of the parameter list
    bool formatName(int i, std::string& out)      // no "override": only a changed framework calls it, see BUILDING.md
    {
        const int named = named_;
        if (named < 0 || i < kKnob0 || i >= kKnob0 + kNumKnobs) return false;
        const char* name = kKnobNames[named][i - kKnob0];
        out = *name ? name : "Not Used";
        return true;
    }

    // The parameter behind a Q-Link, -1 = none; named: a line of kKnobNames
    static int target(int named, int knob)
    {
        const bool two = named == kNumPages;
        const int page = two ? kDuoPage : named;
        if (page > 0 && page != 1 && page != kCoastPage)            // the live games turn these two themselves (live_games.h)
        {
            if (knob == 12) return two ? kLvLeft : kVolume;
            if (knob == 0) return page == kPinballPage ? -1 : two ? kLvRight : kLvLeft;
        }
        return kKnobs[page][knob];
    }

    bool formatValue(int i, float v, std::string& out) override
    {
        char text[16];
        if (i == kMusic && v < -39.5f) { out = "OFF"; return true; }
        if (i == kRaSteer)
        {
            const int s = (int)std::lround(steering() * 100.0f);
            if (s == 0) out = "CENTRE";
            else { std::snprintf(text, sizeof text, "%s %d", s < 0 ? "LEFT" : "RIGHT", std::abs(s)); out = text; }
            return true;
        }
        if (i >= kKnob0 && i < kKnob0 + kNumKnobs)                  // a Q-Link says what its control says
        {
            const int named = named_, p = named < 0 ? -1 : target(named, i - kKnob0);
            if (named < 0) return false;
            if (p < 0) { out = "-"; return true; }
            const float plain = param(p).toPlain(mpc::clamp(v * 0.01f, 0.0f, 1.0f));
            if (!formatValue(p, plain, out)) out = param(p).display(plain);
            return true;
        }
        if (i != kRaScore && i != kRaBest) return false;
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
            tell(kRaRun, 0.0f);
            live_.settle();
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
            untilShow_ = 0;
        }

        // Any pad or key starts the game, ends a pause and starts the next game
        for (int i = 0; i < ctx.numMidiEvents; ++i)
        {
            const mpc::MidiEvent& m = ctx.midi[i];
            if (m.isNoteOn() || m.isNoteOff()) held_[m.note() & 127] = m.isNoteOn();
            else if (m.isAllNotesOff()) std::fill(held_, held_ + 128, false);
            if (m.isNoteOn() && getBool(kHelp)) { tell(kHelp, 0.0f); continue; }          // closes the card, the next one plays
            if (live()) { live_.midi(m); continue; }
            if (m.isNoteOn() && getInt(kGame) == 2)
            {
                // The pad that starts the drive is the gas pedal, pads with lower notes brake
                if (!getBool(kRaRun) && ra_.lock <= 0.0f) { gasNote_ = m.note(); tell(kRaRun, 1.0f); }
            }
            else if (m.isNoteOn() && !getBool(kRun)) tell(kRun, 1.0f);
            else if (m.isController() && m.controller() == 1)
            {
                saw(kSeenMod);
                wheelMoved(false, (float)m.controllerValue() / 127.0f, clock_ + (uint32_t)m.sampleOffset);
            }
            else if (m.isPitchBend())
            {
                saw(kSeenBend);
                const int bend = m.pitchBend();
                pedal_ = bend < -1 || bend > 0 ? (float)bend / 8191.0f : 0.0f;
                if (getInt(kGame) == 2) continue;   // the gas pedal of Coast Run, not a paddle
                if (bend < -1 || bend > 0) wheelMoved(true, (float)(bend + 8192) / 16383.0f, clock_ + (uint32_t)m.sampleOffset);
                else touch_.down = false;        // the finger was lifted
            }
            else if (m.isController() && !m.isAllNotesOff()) saw(kSeenOther);
        }

        followPage();
        followKnobs((float)n / sr_);
        if (live()) live_.update((float)n / sr_, page_ == getInt(kGame) + 1 && !getBool(kHelp));
        nameKnobs();

        const bool raRun = getBool(kRaRun);
        if (raRun && !raRunning_)
        {
            activate(2);
            if (ra_.state != racer::State::Drive)
            {
                ra_.seed ^= clock_;
                ra_.newGame();
                ++moved_;
                musicAt_ = 0.0;
            }
        }
        raRunning_ = raRun;

        bool run = getBool(kRun);
        if (run && !running_) activate(0);
        else if (run && getInt(kGame) != 0) { tell(kRun, 0.0f); run = false; }       // another game was started
        if (run && !running_ && (game_.state == pong::State::Idle || game_.state == pong::State::Over))
        {
            game_.seed ^= clock_;                   // every game is different
            game_.newGame();
        }
        running_ = run;

        followFinger((float)n / sr_);
        readKnobs();
        followWheels((float)n / sr_);

        static const float kSpeeds[4] = { 400.0f, 540.0f, 700.0f, 900.0f };
        const float speed = kSpeeds[mpc::clamp(getInt(kSpeed), 0, 3)];
        const float gain = kLoudest * std::pow(10.0f, get(kVolume) / 20.0f);
        followMusic(ctx.transport, n);
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : nullptr;

        for (int i = 0; i < n; ++i)
        {
            if (--untilTick_ <= 0)
            {
                untilTick_ = tickSamples_;
                if (running_) step(speed);
                stepRacer();
            }
            const float s = (beep() + engine()) * gain;
            float mL = 0.0f, mR = 0.0f;
            if (musicLevel_ > 0.0f || musicWant_ > 0.0f) music(mL, mR);
            if (outL != nullptr) outL[i] = limited(s * beepL_ + mL);
            if (outR != nullptr) outR[i] = limited(s * beepR_ + mR);
        }
        if (live()) liveTail_ = (int)(2.0f * sr_);                  // after a change of the game the sound fades out
        if (liveTail_ > 0) { live_.render(outL, outR, n); liveTail_ -= n; }

        if (seenLeft_ > 0) { seenLeft_ -= n; if (seenLeft_ <= 0) seen_ = kSeenNone; }
        untilShow_ -= n;
        if (untilShow_ <= 0)
        {
            const int period = (int)(sr_ / kRates[mpc::clamp(getInt(kRate), 0, 3)]);
            untilShow_ += period;
            if (untilShow_ <= 0) untilShow_ = period;
            showAll();
            showRacer();
        }
        if (getInt(kPage) == kCoastPage) road_.post(ra_, getInt(kRaMessage), raRunning_);
    }


private:
    // 0 and 1 = the paddles of Scope Tennis, 2 = the steering of Coast Run
    static constexpr int kPaddles = 3;
    static constexpr float kRates[4] = { 25.0f, 30.0f, 40.0f, 60.0f };          // pictures a second
    static int knobIndex(int side) { return side == 0 ? kLeft : (side == 1 ? kRight : kRaSteer); }
    static int gameOf(int side) { return side < 2 ? 0 : 2; }
    float& pad(int side) { return side < 2 ? game_.pad[side] : steerPad_; }
    bool live() const { return LiveGames<VintageGames>::numberOf(getInt(kGame)) >= 0; }
    void draws() { ++moved_; }                                      // this instance is the one that is played
    void notify(int i) { notifyHostParameterChanged(i); }
    float steering() const { return 1.0f - 2.0f * steerPad_; }          // -1 = left, 1 = right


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
        for (int i = 1; i <= kOldCars; ++i)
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
        addParam(mpc::choiceParam("vintage_game", "Game", { "Scope Tennis", "Break Beat Box", "Coast Run", "Step Stack", "Break Beat Box Duo", "Pinball", "Astro Slay" }, 0));
        show(mpc::intParam("breakout_best", "Best", 0, 999999, 0));
        show(mpc::floatParam("breakout_paddle", "Paddle", 0.0f, 100.0f, 50.0f, "%", 0));
        show(mpc::choiceParam("breakout_speed", "Ball Speed", { "Slow", "Normal", "Fast", "Turbo" }, 1));
        show(mpc::choiceParam("breakout_effects", "Effects", { "Off", "On" }, 1));
        show(mpc::choiceParam("breakout_run", "Run Break Beat Box", { "Off", "On" }, 0));
        show(mpc::intParam("breakout_score", "Score", 0, 999999, 0));
        show(mpc::intParam("breakout_level", "Level", 1, 99, 1));
        show(mpc::intParam("breakout_lives", "Lives", 0, old::kMaxLives, 3));
        show(mpc::intParam("breakout_message", "Text", 0, 6, 6));
        show(mpc::intParam("breakout_pad", "Show Paddle", 0, kPadSteps, 61));
        show(mpc::choiceParam("breakout_size", "Paddle Size", { "Normal", "Big" }, 0));
        show(mpc::choiceParam("breakout_glue", "Glue", { "Off", "On" }, 0));
        show(mpc::intParam("breakout_extra", "Extra", 0, kOldExtras, 0));
        show(mpc::intParam("breakout_time", "Time Left", 0, kTimeSteps, 0));
        puck("ball", "Ball", old::kBalls);
        puck("dot", "Dot", kNumDots);
        puck("extra", "Falling", kOldExtras);
        for (int c = 0; c < old::kCells; ++c)
        {
            const std::string n = std::to_string(c + 1);
            show(mpc::intParam(("breakout_block" + n).c_str(), ("Block " + n).c_str(), 0, kBurst + 1, c % 8 < 2 ? 0 : c % 8 + 1));
        }
    }

    void addLaserParams()
    {
        show(mpc::choiceParam("breakout_field", "Background", { "Level 1", "Level 2", "Level 3", "Level 4", "Level 5", "Level 6", "Level 7", "Level 8" }, 0));
        show(mpc::choiceParam("breakout_laser", "Laser", { "Off", "On" }, 0));
        show(mpc::intParam("breakout_shown", "Extra Shown", 0, old::kNumExtras, 0));
        show(mpc::floatParam("breakout_laserx", "Laser X", 0.0f, 1.0f, kParkX, "", 3));
        show(mpc::floatParam("breakout_lasery", "Laser Y", 0.0f, 1.0f, 1.0f - kParkY, "", 3));
        for (int i = 1; i <= old::kShots; ++i)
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
        show(mpc::choiceParam("help_ask", "Help Ask", { "None", "Scope Tennis", "Break Beat Box", "Coast Run", "Beat Belt", "Break Beat Box Duo", "Pinball", "Astro Slay" }, 0));
        show(mpc::intParam("help_seen", "Help Seen", 0, 127, 0));
        show(mpc::floatParam("coast_finger", "Road Finger", 0.0f, 100.0f, 50.0f, "%", 0));
        addParam(mpc::choiceParam("coast_rate", "Road Pictures", { "20 / s", "30 / s", "40 / s", "60 / s" }, 1));
    }

    void addLiveParams()
    {
        show(mpc::choiceParam("live_run", "Run Live", { "Off", "On" }, 0));
        show(mpc::choiceParam("live_music", "Music On", { "Off", "On" }, 1));
        show(mpc::floatParam("live_left", "Ship/Paddle", 0.0f, 100.0f, 50.0f, "%", 0));
        show(mpc::floatParam("live_right", "Player 2", 0.0f, 100.0f, 50.0f, "%", 0));
        show(mpc::choiceParam("live_speed", "Speed", { "Slow", "Normal", "Fast" }, 1));
        show(mpc::choiceParam("live_players", "Players", { "1 Player", "2 Players" }, 0));
        show(mpc::choiceParam("live_learn", "Learn Pads", { "Off", "On" }, 0));
        static const char* const kPads[3] = { "left", "middle", "right" };
        for (const char* p : kPads) show(mpc::intParam((std::string("live_pad_") + p).c_str(), (std::string("Pad ") + p).c_str(), 0, 128, 0));
        show(mpc::floatParam("live_finger_left", "Finger Left", 0.0f, 100.0f, 50.0f, "%", 0));
        show(mpc::floatParam("live_finger_right", "Finger Right", 0.0f, 100.0f, 50.0f, "%", 0));
        show(mpc::choiceParam("live_belt_style", "Belt Music", { "Boom Bap", "Electro" }, 0));
        show(mpc::choiceParam("live_belt_control", "Belt Steering", { "Ask", "Q-Link", "Pads" }, 0));
        show(mpc::intParam("live_belt_left", "Belt Left", 0, 128, 0));
        show(mpc::intParam("live_belt_right", "Belt Right", 0, 128, 0));
        static const char* const kBest[kGames][2] = { { "astro", "Astro Slay" }, { "blocks", "Break Beat Box" }, { "duo", "Duo" }, { "pinball", "Pinball" }, { "belt", "Beat Belt" } };
        for (const auto& b : kBest) show(mpc::intParam((std::string("live_best_") + b[0]).c_str(), (std::string("Best ") + b[1]).c_str(), 0, 9999999, 0));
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
        if (game != 2) { tell(kRaRun, 0.0f); raRunning_ = false; }
        if (!live()) live_.leave();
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
        if (asked > 0)
        {
            tell(kHelpAsk, 0.0f);
            tell(kPage, (float)asked);
            tell(kRun, 0.0f);                                       // a game that runs has to wait
            tell(kRaRun, 0.0f);
            live_.leave();
        }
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

    bool anyRuns() const { return getBool(kRun) || getBool(kRaRun) || live_.active(); }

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
                tell(kRun, 0.0f);
                tell(kRaRun, 0.0f);
                running_ = raRunning_ = false;
                live_.leave();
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
        if (page_ > 0 && live()) live_.takeKnobs();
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

    // Another game is open: the MPC has to read the names of the Q-Links again. That also builds the page anew and takes the frame
    // away from a control that was touched, so a change of the players in Duo has to wait until the game starts.
    void nameKnobs()
    {
        const int now = named_;
        int want = page_;
        if (page_ == kDuoPage)
        {
            if (live_.active() || (now != kDuoPage && now != kNumPages)) want = getInt(kLvPlayers) == 1 ? kNumPages : kDuoPage;
            else want = now;
        }
        if (want == now) return;
        named_ = want;
        requestDisplayUpdate();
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

    // Coast Run: a finger drags on the road. It has its own parameter, because the MPC paints the place below a control whenever
    // its parameter changes, and that would wipe a part of the road away at every turn of the steering knob. The movement
    // goes on to "Steering". The finger's own value comes back to the steering only where that cannot be seen: while the car stands
    // still, or when it has come to an end of its range, and only after a second without the finger.
    void followFinger(float seconds)
    {
        const float f = get(kRaFinger), d = f - fingerSeen_;
        fingerSeen_ = f;
        if (std::fabs(d) > 1e-4f)
        {
            fingerRest_ = 0.0f;
            if (page_ == kCoastPage) tell(kRaSteer, mpc::clamp(get(kRaSteer) + d, 0.0f, 100.0f));
            return;
        }
        fingerRest_ += seconds;
        const float s = get(kRaSteer);
        if (fingerRest_ < 1.0f || std::fabs(s - f) < 1.0f || (raRunning_ && f > 8.0f && f < 92.0f)) return;
        fingerRest_ = 0.0f;
        tell(kRaFinger, s);
        fingerSeen_ = get(kRaFinger);
    }

    // The watching thread: the road and the live games are drawn only while their page is open and no help card lies over it
    enum Drawn { kNothing = 0, kRoad, kLive };
    static int paintRoad(void* me, scr_canvas_t* c) { return static_cast<VintageGames*>(me)->road_.paint(*c); }
    static int paintLive(void* me, scr_canvas_t* c) { return static_cast<VintageGames*>(me)->live_.screen.paint(*c); }
    static void plain()                                                     // never in the way of the sound
    {
#if defined(__linux__)
        sched_param p = {};
        pthread_setschedparam(pthread_self(), SCHED_OTHER, &p);
#endif
    }
    bool livePage() const { const int page = getInt(kPage); return page > 0 && LiveGames<VintageGames>::numberOf(page - 1) >= 0; }
    void watchScreen()
    {
        plain();
        static std::atomic<VintageGames*> last{ nullptr };                  // the plugin can be on several tracks: the one that is played draws
        int drawing = kNothing, rate = 0, moved = 0;
        while (!quit_)
        {
            const int wish = kRoadRates[mpc::clamp(getInt(kRaRate), 0, 3)];
            if (wish != rate) { rate = wish; road_.showRate(rate); if (drawing == kRoad) scr_set_fps(rate); }
            const int want = getInt(kHelp) != 0 ? kNothing : getInt(kPage) == kCoastPage ? kRoad : livePage() ? kLive : kNothing;
            const int now = moved_;
            if (drawing && (want != drawing || (now != moved && last != this))) { scr_detach(this); drawing = kNothing; }
            if (want && !drawing)
            {
                if (want == kRoad) { road_.begin(); scr_set_size(road::kScreenW, road::kScreenH); scr_set_shape(road::Screen::shape()); scr_set_fps(rate); scr_attach(this, &paintRoad); }
                else { live_.screen.again(); scr_set_size(kScreenW, kScreenH); scr_set_shape(nullptr); scr_set_fps(30); scr_attach(this, &paintLive); }
                last = this;
                drawing = want;
            }
            moved = now;
            if (livePage() && live()) live_.load();
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        if (drawing) scr_detach(this);
    }
    // The music thread. The pictures come first: a part of the endless music lasts 17 s, there is time enough.
    void playMusic()
    {
        plain();
#if defined(__linux__)
        setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 19);
#endif
        while (!quit_) std::this_thread::sleep_for(std::chrono::milliseconds(livePage() && live() && live_.calculate() ? 1 : 30));
    }

    // The paddle follows the MOVEMENT of the knob, times the gear. The two limits below
    // make sure that both ends of the field stay within reach of the knob.
    void readKnobs()
    {
        static const float kGears[4] = { 1.0f, 1.5f, 2.0f, 3.0f };
        const float gear = kGears[mpc::clamp(getInt(kGear), 0, 3)];
        for (int s = 0; s < kPaddles; ++s)
        {
            const float g = gear;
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
            if (s == 2) ++moved_;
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
        if (side >= 0 && getInt(kGame) == 2) side = 2;
        if (side < 0 || side >= kPaddles || isComputer(side)) return;

        // The mod wheel, and pitch bend with Strip Feel = Direct: the paddle goes where the wheel is. The
        // field ends a little before the wheel does, so that both walls are easy to reach.
        const int feel = mpc::clamp(getInt(kStripFeel), 0, 2);
        if (!bend || feel == 2) { wheel_[side] = mpc::clamp(0.5f + (up - 0.5f) * 1.2f, 0.0f, 1.0f); return; }
        const float move = touch_.moved(up, now, sr_, feel);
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
        ra_.traffic = mpc::clamp(getInt(kRaTraffic), 0, 3);
        const float dt = (float)tickSamples_ / sr_;
        const int e = ra_.tick(dt);
        raBest_ = std::max(raBest_, (int)ra_.points);
        if (checkLeft_ > 0.0f) checkLeft_ -= dt;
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
        const bool flying = running_ && game_.state == pong::State::Play;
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
        // The road and the cars are drawn by road_ (road_screen.h). Here: the instruments of the machine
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


    // --- Break Beat Box Duo
    void addDuelParams()
    {
        const std::vector<std::string> sources = { "Q-Link 1", "Q-Link 2", "Q-Link 3", "Q-Link 4", "Q-Link 5", "Q-Link 6", "Q-Link 7", "Q-Link 8",
                                                   "Mod Wheel", "Touch Strip", "Finger Left", "Finger Right" };
        show(mpc::choiceParam("duel_source1", "Control 1", sources, 0));
        show(mpc::choiceParam("duel_source2", "Control 2", sources, 3));
        show(mpc::choiceParam("duel_speed", "Ball", { "Slow", "Normal", "Fast", "Turbo" }, 1));
        show(mpc::choiceParam("duel_win", "Wins at", { "25 Points", "50 Points", "100 Points" }, 1));
        show(mpc::choiceParam("duel_extras", "Extras", { "Off", "On" }, 1));
        for (int i = 1; i <= kNumDuelKnobs; ++i)
            show(mpc::floatParam(("duel_knob" + std::to_string(i)).c_str(), i <= 8 ? ("Duel Knob " + std::to_string(i)).c_str() : (i == 9 ? "Finger Left" : "Finger Right"), 0.0f, 100.0f, 50.0f, "%", 0));
        show(mpc::choiceParam("duel_run", "Run Duel", { "Off", "On" }, 0));
        show(mpc::choiceParam("duel_ask1", "Ask Player 1", { "Off", "On" }, 0));
        show(mpc::choiceParam("duel_ask2", "Ask Player 2", { "Off", "On" }, 0));
        show(mpc::intParam("duel_score1", "Score 1", 0, 199, 0));
        show(mpc::intParam("duel_score2", "Score 2", 0, 199, 0));
        show(mpc::intParam("duel_last", "Last Hit", 0, 2, 0));
        show(mpc::intParam("duel_message", "Duel Text", 0, 7, 1));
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
        pucks("ball", "Duel Ball", old::kBalls);
        pucks("dot", "Duel Dot", kNumDots);
        pucks("extra", "Duel Extra", old::kDuelExtras);
        for (int c = 0; c < old::kDuelCells; ++c)
        {
            const std::string n = std::to_string(c + 1);
            show(mpc::intParam(("duel_block" + n).c_str(), ("Duel Block " + n).c_str(), 0, kBurst + 1, old::kDuelCell[c]));
        }
    }









    // --- Pinball
    void addPinballParams()
    {
        addParam(mpc::choiceParam("vintage_page", "Page", { "Menu", "Scope Tennis", "Break Beat Box", "Coast Run", "Step Stack", "Break Beat Box Duo", "Pinball", "Astro Slay" }, 0));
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
        show(mpc::intParam("pin_best", "Best Pinball", 0, old::kMostPoints, 0));
        show(mpc::choiceParam("pin_balls", "Balls", { "3 Balls", "5 Balls" }, 0));
        show(mpc::choiceParam("pin_speed", "Table", { "Slow", "Normal", "Fast" }, 1));
        show(mpc::choiceParam("pin_beat", "Beat", { "Off", "On" }, 1));
        show(mpc::choiceParam("pin_run", "Run Pinball", { "Off", "On" }, 0));
        show(mpc::choiceParam("pin_learn", "Learn Pin Pads", { "Off", "On" }, 0));
        numbered("note", "Pin Pad Note", 3, 128);
        show(mpc::intParam("pin_score", "Pin Score", 0, old::kMostPoints, 0));
        show(mpc::intParam("pin_ball", "Pin Ball No", 1, 5, 1));
        show(mpc::intParam("pin_message", "Pin Text", 0, old::kPiMessages - 1, 1));
        show(mpc::intParam("pin_dots", "Dot Text", 0, old::kPiTexts - 1, 0));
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
        show(mpc::intParam("pin_arrow", "Arrow", 0, old::kLayers + 1, 0));
        show(mpc::intParam("pin_save", "Ball Save", 0, 1, 0));
        show(mpc::floatParam("pin_tapex", "Cassette X", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::choiceParam("pin_tape", "Cassette", { "0", "1", "2", "3" }, 0));
        numbered("pad", "Pin Pad", 3, 2);
        for (const char* kind : { "ball", "high" })
            for (int i = 1; i <= old::kBalls; ++i)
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
        for (int i = 0; i < 4; ++i) show(mpc::intParam(("pin_vibe" + std::to_string(i + 1)).c_str(), (std::string("Letter ") + "VIBE"[i]).c_str(), 0, 2, 0));
        show(mpc::intParam("pin_tom", "Tom", 0, 5, 0));
        show(mpc::intParam("pin_conga", "Conga", 0, 5, 0));
        std::vector<std::string> looks;
        for (int i = 0; i <= 2 * kBallSizes; ++i) looks.push_back(std::to_string(i));
        for (int i = 1; i <= old::kBalls; ++i) show(mpc::choiceParam(("pin_look" + std::to_string(i)).c_str(), ("Ball Look " + std::to_string(i)).c_str(), looks, 0));
        show(mpc::intParam("pin_reel", "Reel", 0, kReelSteps - 1, 0));
        for (int i = 1; i <= old::kLayers; ++i) show(mpc::intParam(("pin_meter" + std::to_string(i)).c_str(), ("Meter " + std::to_string(i)).c_str(), 0, 12, 0));
        show(mpc::choiceParam("pin_party", "Party", { "Off", "On" }, 0));
        show(mpc::intParam("pin_bonus", "Bonus", 0, 7, 0));
        show(mpc::intParam("pin_smoke", "Smoke", 0, kSmokeSteps - 1, 0));
    }

    void addBeltParams()
    {
        auto numbers = [](int n) { std::vector<std::string> v; for (int i = 0; i < n; ++i) v.push_back(std::to_string(i)); return v; };
        for (int i = 0; i < 246; ++i) addOldStackParam(i);
        show(mpc::intParam("belt_best", "Best Belt", 0, kBeMost, 0));
        show(mpc::choiceParam("belt_speed", "Speed", { "Slow", "Normal", "Fast" }, 1));
        show(mpc::choiceParam("belt_style", "Style", { "Boom Bap", "Electro" }, 0));
        show(mpc::floatParam("belt_beatvol", "Beat Volume", -40.0f, 0.0f, -8.0f, "dB", 0));
        show(mpc::floatParam("belt_move", "Sled", 0.0f, 100.0f, 50.0f, "%", 0));
        show(mpc::choiceParam("belt_run", "Run Belt", { "Off", "On" }, 0));
        show(mpc::intParam("belt_score", "Belt Score", 0, kBeMost, 0));
        show(mpc::intParam("belt_level", "Belt Level", 0, 99, 1));
        show(mpc::intParam("belt_rows", "Belt Rows", 0, 9999, 0));
        show(mpc::intParam("belt_message", "Belt Text", 0, 4, 1));
        show(mpc::floatParam("belt_down", "Belt Down", 0.0f, 1.0f, 1.0f, "", 3));
        show(mpc::floatParam("belt_side", "Belt Side", 0.0f, 1.0f, 0.0f, "", 3));
        show(mpc::floatParam("belt_sledx", "Sled X", 0.0f, 1.0f, 0.5f, "", 3));
        show(mpc::floatParam("belt_fall", "Fall", 0.0f, 1.0f, 1.0f, "", 3));
        static const int kOldSizes[5] = { 1, 2, 2, 3, 3 };
        for (int i = 0; i < 20; ++i)
            show(mpc::choiceParam(("belt_pad" + std::to_string(i + 1)).c_str(), ("Belt Pad " + std::to_string(i + 1)).c_str(), numbers(1 + (i < old::kLanes ? old::kJoker * kPadSizes : old::kColours * kOldSizes[i / 4])), 0));
        for (int i = 1; i <= old::kLanes; ++i) show(mpc::choiceParam(("belt_drop" + std::to_string(i)).c_str(), ("Falling Pad " + std::to_string(i)).c_str(), numbers(1 + old::kJoker), 0));
        for (int i = 1; i <= 2 * old::kMost; ++i) show(mpc::choiceParam(("belt_pile" + std::to_string(i)).c_str(), ("Pile Pad " + std::to_string(i)).c_str(), numbers(1 + old::kWhite), 0));
        static const char* const kBand[old::kColours] = { "Drums", "Bass", "Chords", "Melody" };
        for (int i = 0; i < old::kColours; ++i) show(mpc::intParam(("belt_life" + std::to_string(i + 1)).c_str(), (std::string(kBand[i]) + " Left").c_str(), 0, kLifeSteps, 0));
        show(mpc::intParam("belt_party", "Full Band", 0, 1, 0));
        show(mpc::intParam("belt_misses", "Misses", 0, old::kMayMiss + 1, 0));
        show(mpc::intParam("belt_combo", "Combo", 0, 3, 0));
        for (int i = 1; i <= old::kMost; ++i) show(mpc::choiceParam(("belt_right" + std::to_string(i)).c_str(), ("Right Pad " + std::to_string(i)).c_str(), numbers(1 + old::kWhite), 0));
        show(mpc::intParam("belt_next", "Next Pad", 0, old::kJoker, 0));
        show(mpc::intParam("belt_gears", "Gears", 0, kGearSteps - 1, 0));
        show(mpc::intParam("belt_lamps", "Lamps", 0, old::kMayMiss + 1, 0));
        for (int i = 1; i <= old::kColours; ++i) show(mpc::intParam(("belt_wheel" + std::to_string(i)).c_str(), ("Wheel " + std::to_string(i)).c_str(), 0, kWheelSteps, 0));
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


















    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name         = "Vintage Games";
        info.vendor       = "Nuxman";                         // must match plugin.json "manufacturer"
        info.uniqueId     = MPC_FOURCC('N', 'k', 'g', '7');   // must match plugin.json "uid"
        info.version      = 5210;                             // 5.2.1.0
        info.isInstrument = true;                             // so that the pads reach the game
        info.numInputs    = 0;
        info.numOutputs   = 2;
        return info;
    }

    pong::Game game_;
    racer::Game ra_;
    LiveGames<VintageGames> live_{ *this };                             // Break Beat Box, Duo, Beat Belt, Pinball, Astro Slay
    int   liveTail_ = 0;
    std::vector<int16_t> music_;            // left, right, left ...
    double musicAt_ = 0.0, musicStep_ = 1.0, musicRate_ = 44100.0;
    float musicLevel_ = 0.0f, musicWant_ = 0.0f, musicFade_ = 0.001f, musicTaste_ = 0.0f, heardVolume_ = -12.0f, heardMusic_ = -10.0f;
    int   page_ = 0, pageGame_ = 0;
    std::atomic<int> named_{ -1 };                                      // the line of kKnobNames that the MPC knows
    bool  pageKnown_ = false;
    float knobSeen_[kNumKnobs] = {}, knobGoal_[kNumKnobs] = {}, knobRest_[kNumKnobs] = {};      // the Q-Links, see followKnobs
    bool  raRunning_ = false, held_[128] = {};
    int   raBest_ = 0, gasNote_ = 0, shown_ = 0;
    road::Screen road_;                                                 // the picture of Coast Run
    std::atomic<bool> quit_{ false };
    std::atomic<int> moved_{ 0 };                                       // counts the movements of the steering
    std::thread watcher_, band_;
    float steerPad_ = 0.5f, pedal_ = 0.0f, checkLeft_ = 0.0f, fingerSeen_ = 50.0f, fingerRest_ = 0.0f;
    float engineLevel_ = 0.0f, engineHz_ = 42.0f, enginePhase_ = 0.0f, engineLow_ = 0.0f;
    float engineSmooth_ = 0.001f, engineTone_ = 0.1f, noiseWant_ = 0.0f, noiseLevel_ = 0.0f, noiseLow_ = 0.0f;
    int   engineCount_ = 0;
    uint32_t noise_ = 12345u;
    float sr_ = 44100.0f;
    int   tickSamples_ = 88, untilTick_ = 0, untilShow_ = 0, quiet_ = 0;
    uint32_t clock_ = 0;
    int   seen_ = kSeenNone, seenLeft_ = 0;
    bool  running_ = false;
    float knob_[kPaddles] = { 0.5f, 0.5f, 0.5f };
    float wheel_[kPaddles] = { -1.0f, -1.0f, -1.0f };   // where a wheel wants the paddle, -1 = nothing to do
    Touch touch_;                         // the finger on the strip (pitch bend)

    float phase_ = 0.0f, phaseInc_ = 0.0f, level_ = 0.0f, fade_ = 0.01f;
    float beepL_ = 0.8f, beepR_ = 0.8f;
    int   beepLeft_ = 0, fanfare_ = 0;
    const float* tune_ = nullptr;         // notes still to come
    int   tuneLeft_ = 0;
    int   poDot_ = 0, poDots_ = 0;              // the dot that moves next; how many lie behind the ball
    float tuneSeconds_ = 0.1f, slide_ = 0.0f;   // slide: Hz per second
};

MPC_PLUGIN_ENTRY(VintageGames)
