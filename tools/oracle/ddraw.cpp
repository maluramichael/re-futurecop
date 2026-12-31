// Stand-in ddraw.dll for a run of the original that shows nothing and makes no sound (see run.py, docs/oracle.md).
// DirectDraw is replaced by surfaces in memory, and the pictures written out are the ones the game drew into them:
// nothing is ever read from a screen. Sound, message boxes, the cursor, DirectShow and registry writes are switched
// off by patching the imports of the game's exe. The game draws in software; Direct3D is not replaced.
//   ORACLE_OUT    folder for pictures and logs
//   ORACLE_STEPS  steps separated by ";" (wait, shot, click, key, mission, weapons, lock, run, place, onto, ahead,
//                 set, watch, combat, mute, peek, actors, corners, glows, showers, fragments), the process ends after
//                 the last one
// All addresses and offsets below belong to FCopLAPD.exe of the CD of 1998-10-29 (run.py checks its SHA256).
#include <windows.h>

#include <mmsystem.h>

#include <ddraw.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {

std::string g_out = ".";
HWND g_window = nullptr;
int g_width = 1024, g_height = 768;

void say(const char* format, ...) {
    FILE* f = std::fopen((g_out + "\\oracle.log").c_str(), "a");
    if (!f) return;
    va_list args;
    va_start(args, format);
    std::vfprintf(f, format, args);
    va_end(args);
    std::fputc('\n', f);
    std::fclose(f);
}

// --- lockstep: the clock of the game advances one step per presented picture, keys and a log per step ---
LONGLONG kTick = 1;  // counts of the performance counter per 1/300 s
volatile bool g_lockstep = false;
volatile LONG g_left = 0;  // steps still to run
LONGLONG g_now = 0;
int g_calls = 0, g_step = 0;
bool g_held[256] = {};
FILE* g_trace = nullptr;

BOOL WINAPI virtual_counter(LARGE_INTEGER* out) {
    if (++g_calls > 20000) {  // a wait without a picture
        g_calls = 0;
        g_now += kTick;
    }
    out->QuadPart = g_now;
    return TRUE;
}
SHORT WINAPI held_key(int vk) { return g_held[vk & 255] ? static_cast<SHORT>(0x8000) : 0; }

template <class T> T at(DWORD address) {
    T v = {};
    SIZE_T got = 0;
    ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address), &v, sizeof(v), &got);
    return v;
}

// Every foot soldier (actor class 26 or 27) of the step: what it does and which animation it shows. A spawner
// gives all its soldiers one number, the object's address tells them apart.
void record_soldiers() {
    static FILE* f = nullptr;
    if (!f) {
        f = std::fopen((g_out + "\\soldiers.csv").c_str(), "w");
        std::fputs("step,object,number,class,health,x,y,z,flags,mode,track,frame\n", f);
    }
    for (DWORD a = at<DWORD>(0x50e400), n = 0; a && n < 2000; a = at<DWORD>(a), ++n) {
        const int kind = at<BYTE>(a + 0x16);
        if (kind != 26 && kind != 27) continue;
        std::fprintf(f, "%d,%08lx,%d,%d,%d,%d,%d,%d,%08lx,%d,%d,%d\n", g_step, a, at<WORD>(a + 0x14), kind, at<short>(a + 0x1c),
                     at<int>(a + 0x50), at<int>(a + 0x54), at<int>(a + 0x58), at<DWORD>(a + 0x24),
                     at<BYTE>(a + (kind == 26 ? 0x15f : 0xdc)), at<BYTE>(a + 0xd9), at<short>(a + 0xd4));
    }
    std::fflush(f);
}

// Every spawner (table 0x4a2fbc) at the first step and again whenever it made or lost an actor or was switched: ticks
// until its next one, how many of its actors live, how many are left to make (-1 without end), flag 1 is off.
void record_spawners() {
    static FILE* f = nullptr;
    static std::map<DWORD, std::array<int, 3>> before;
    if (!f) {
        f = std::fopen((g_out + "\\spawners.csv").c_str(), "w");
        std::fputs("step,number,class,interval,wait,alive,most,left,flags\n", f);
    }
    const DWORD table = at<DWORD>(0x4a2fbc);
    const int count = table ? at<int>(table) : 0;
    for (int i = 0; i < count && i < 128; ++i) {
        const DWORD s = at<DWORD>(at<DWORD>(table + 4 + i * 4) + 4), act = at<DWORD>(s + 0x28);
        const std::array<int, 3> now = {at<short>(s + 0x16), at<short>(s + 0x12), at<WORD>(s + 0x10)};
        const auto old = before.find(s);
        if (old != before.end() && old->second == now) continue;
        before[s] = now;
        std::fprintf(f, "%d,%d,%d,%d,%d,%d,%d,%d,%04x\n", g_step, at<int>(act), at<BYTE>(act + 4), at<short>(s + 0xc),
                     at<short>(s + 0x14), now[0], at<short>(s + 0xe), now[1], now[2]);
    }
    std::fflush(f);
}

// The actors of the watch step, one row per actor and step: where it is, how fast (+0x84), how fast it wants to be
// (+0x10e), what is left of its braking (+0x11c) and its way. Copies of a spawner share the number.
std::vector<int> g_watch;
FILE* g_actors = nullptr;
FILE* g_brakes = nullptr;

// skip passes over that many actors of the number.
DWORD actor_of(int number, int skip = 0) {
    DWORD a = at<DWORD>(0x50e400);
    for (int n = 0; a && n < 2000 && (at<WORD>(a + 0x14) != number || skip--); a = at<DWORD>(a), ++n) {}
    return a;
}

void record_watched() {
    if (!g_actors) return;
    for (DWORD a = at<DWORD>(0x50e400), n = 0; a && n < 2000; a = at<DWORD>(a), ++n) {
        const int number = at<WORD>(a + 0x14);
        bool watched = false;
        for (const int w : g_watch) watched = watched || w == number;
        if (!watched) continue;
        std::fprintf(g_actors, "%d,%d,%08lx,%d,%d,%d,%d,%d,%d,%d,%d,%d,%08lx,%08lx,%d,%d,%d,%d,%08lx,%d,%d,%d,%d,%d,%d,%d,%d\n",
                     g_step, number, a, at<BYTE>(a + 0x16), at<int>(a + 0x50), at<int>(a + 0x54), at<int>(a + 0x58),
                     at<int>(a + 0x5c), at<int>(a + 0x60), at<int>(a + 0x64), at<int>(a + 0x68), at<short>(a + 0x6c),
                     at<DWORD>(a + 0x24), at<DWORD>(a + 0x118), at<int>(a + 0x84), at<short>(a + 0x10c),
                     at<short>(a + 0x10e), at<short>(a + 0x11c), at<DWORD>(a + 0xdc), at<short>(a + 0x120),
                     at<short>(a + 0x122), at<short>(a + 0x124), at<int>(a + 0xf8), at<short>(a + 0xfc), at<int>(a + 0x78),
                     at<int>(a + 0x7c), at<int>(a + 0x80));
    }
    std::fflush(g_actors);
    if (g_brakes) std::fflush(g_brakes);
}

// BrakeForObstacle (0x4248f0): the obstacle (+0x88) is gone again before the picture, so its calls are logged.
using Brake = void(__cdecl*)(DWORD, DWORD);
Brake g_brake = nullptr;
void __cdecl watched_brake(DWORD message, DWORD a) {
    const DWORD o = at<DWORD>(a + 0x88);
    const int gap = at<short>(a + 0x90), target = at<short>(a + 0x10e), timer = at<short>(a + 0x11c);
    const int other = o ? at<short>(o + 0x11c) : 0;
    g_brake(message, a);
    std::fprintf(g_brakes, "%d,%d,%08lx,%d,%08lx,%d,%d,%d,%d,%d,%d,%d\n", g_step, at<WORD>(a + 0x14), a,
                 o ? at<WORD>(o + 0x14) : -1, o, gap, target, at<short>(a + 0x10e), timer, at<short>(a + 0x11c), other,
                 o ? at<short>(o + 0x11c) : 0);
}

// The walker keeps where it was in several places, and is pushed back from a wall between there and here: every copy
// of its position (object and movement block) and the four corners of its body go along.
void take_walker_along(DWORD p, int x, int z) {
    const DWORD m = at<DWORD>(p + 0xac);
    const int from_x = at<int>(p + 0x50), from_z = at<int>(p + 0x58);
    for (const DWORD part : {p, m})
        for (int i = 0; i < 0x2A0; i += 4) {
            int& value = *reinterpret_cast<int*>(part + i);
            if (value == from_x) value = x;
            if (value == from_z) value = z;
        }
    for (int k = 0; k < 4; ++k) {
        *reinterpret_cast<short*>(m + 0xec + 8 * k) += static_cast<short>((x >> 8) - (from_x >> 8));
        *reinterpret_cast<short*>(m + 0xf0 + 8 * k) += static_cast<short>((z >> 8) - (from_z >> 8));
    }
}

void jump(BYTE* at_, const void* to) {
    at_[0] = 0xE9;
    const DWORD rel = static_cast<DWORD>(reinterpret_cast<const BYTE*>(to) - (at_ + 5));
    std::memcpy(at_ + 1, &rel, 4);
}

void hook_at(DWORD address, const void* to, void** original) {
    BYTE* from = reinterpret_cast<BYTE*>(address);  // the first instructions there are 6 bytes long
    BYTE* back = static_cast<BYTE*>(VirtualAlloc(nullptr, 16, MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    std::memcpy(back, from, 6);
    jump(back + 6, from + 6);
    *original = back;
    DWORD old = 0;
    VirtualProtect(from, 6, PAGE_EXECUTE_READWRITE, &old);
    jump(from, to);
    from[5] = 0x90;
}

void watch_braking() {
    g_actors = std::fopen((g_out + "\\actors.csv").c_str(), "w");
    g_brakes = std::fopen((g_out + "\\brakes.csv").c_str(), "w");
    std::fputs("step,number,object,class,x,y,z,cx,cy,cz,radius,half,flags,state,speed,base,target,timer,net,goal,next,"
               "last,along,length,dirx,diry,dirz\n", g_actors);
    std::fputs("step,number,object,obstacle,other,gap,target_before,target,timer_before,timer,other_timer_before,"
               "other_timer\n", g_brakes);
    // push ebp; mov ebp,esp; sub esp,0x14
    hook_at(0x4248F0, reinterpret_cast<const void*>(watched_brake), reinterpret_cast<void**>(&g_brake));
}

// The combat step: every hit points change of the vehicles, turrets and aircraft (+0x1c), every 25 steps where the
// vehicles are, and every shot of an actor. A turret is two actors in the list, the gun and its base.
FILE* g_combat = nullptr;
FILE* g_shots = nullptr;

bool fights(int kind) { return kind == 5 || kind == 8 || kind == 9 || kind == 28 || kind == 36 || kind == 37; }

void record_combat() {
    if (!g_combat) return;
    static std::map<DWORD, int> before;
    std::map<DWORD, int> now;
    for (DWORD a = at<DWORD>(0x50e400), n = 0; a && n < 2000; a = at<DWORD>(a), ++n) {
        const int kind = at<BYTE>(a + 0x16), health = at<short>(a + 0x1c);
        if (!fights(kind)) continue;
        now[a] = health;
        const auto old = before.find(a);
        if (old != before.end() && old->second == health && ((kind != 5 && kind != 28) || g_step % 25)) continue;
        std::fprintf(g_combat, "%d,%08lx,%d,%d,%d,%d,%d,%d,%08lx\n", g_step, a, at<WORD>(a + 0x14), kind,
                     at<BYTE>(a + 0x18), health, at<int>(a + 0x50), at<int>(a + 0x58), at<DWORD>(a + 0x24));
    }
    for (const auto& entry : before)
        if (!now.count(entry.first)) std::fprintf(g_combat, "%d,%08lx,0,0,0,gone,0,0,0\n", g_step, entry.first);
    before = now;
    std::fflush(g_combat);
    std::fflush(g_shots);
}

// FireEnemyWeapon (0x44d960): a gun block (+0x18 its target) of an actor lets a shot go, the low byte tells whether.
// The mute step: actors of these (class, team) pairs no longer fire, so that one fight can be watched alone.
std::vector<std::pair<int, int>> g_mute;
using Fire = int(__cdecl*)(DWORD, DWORD, DWORD, char);
Fire g_fire = nullptr;
int __cdecl watched_fire(DWORD block, DWORD a, DWORD other, char may) {
    for (const auto& muted : g_mute)
        if (at<BYTE>(a + 0x16) == muted.first && at<BYTE>(a + 0x18) == muted.second) return 0;
    const DWORD target = at<DWORD>(block + 0x18);
    const int result = g_fire(block, a, other, may);
    if (may)
        std::fprintf(g_shots, "%d,%d,%08lx,%d,%d,%08lx,%d\n", g_step, at<WORD>(a + 0x14), a, at<BYTE>(a + 0x16),
                     target ? at<WORD>(target + 0x14) : -1, target, result & 0xff);
    return result;
}

void watch_combat() {
    g_combat = std::fopen((g_out + "\\combat.csv").c_str(), "w");
    g_shots = std::fopen((g_out + "\\shots.csv").c_str(), "w");
    std::fputs("step,object,number,class,team,health,x,z,flags\n", g_combat);
    std::fputs("step,number,object,class,target,target_object,fired\n", g_shots);
    // sub esp,0x88
    hook_at(0x44D960, reinterpret_cast<const void*>(watched_fire), reinterpret_cast<void**>(&g_fire));
}

// The glows step: every point of every glow (class 87, list 0x4a1384), newest first: place, velocity, size (512 a
// cell), colour stage and colour. An emitter with flag 0x2000 makes no more points.
FILE* g_glows = nullptr;

void record_glows() {
    if (!g_glows) return;
    for (DWORD e = at<DWORD>(0x4a1384), n = 0; e && n < 200; e = at<DWORD>(e), ++n) {
        int i = 0;
        for (DWORD p = at<DWORD>(e + 0x68); p && i < 40; p = at<DWORD>(p), ++i)
            std::fprintf(g_glows, "%d,%08lx,%04x,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", g_step, e, at<WORD>(e + 0x8e), i,
                         at<int>(p + 4), at<int>(p + 8), at<int>(p + 0xc), at<short>(p + 0x1c), at<short>(p + 0x1e),
                         at<short>(p + 0x20), at<short>(p + 0x10), at<BYTE>(p + 0x14), at<BYTE>(p + 0x15),
                         at<BYTE>(p + 0x16), at<BYTE>(p + 0x17));
    }
    std::fflush(g_glows);
}

// The showers step: every point of every shower (class 94, list 0x4a137c): effect, the place of its actor, then place
// (from there) and speed in 512ths of a cell, life in ticks, size in pixels and colour.
FILE* g_showers = nullptr;

void record_showers() {
    if (!g_showers) return;
    for (DWORD e = at<DWORD>(0x4a137c), n = 0; e && n < 200; e = at<DWORD>(e), ++n) {
        int i = 0;
        for (DWORD p = at<DWORD>(e + 0x68); p && i < 700; p = at<DWORD>(p), ++i)
            std::fprintf(g_showers, "%d,%08lx,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", g_step, e,
                         at<BYTE>(at<DWORD>(e + 0x20) + 0x14), i, at<int>(e + 0x28), at<int>(e + 0x2c),
                         at<int>(e + 0x30), at<short>(p + 4), at<short>(p + 6), at<short>(p + 8), at<short>(p + 0xc),
                         at<short>(p + 0xe), at<short>(p + 0x10), at<WORD>(p + 0x18) & 0x1fff, at<WORD>(p + 0x18) >> 13,
                         at<BYTE>(p + 0x15), at<BYTE>(p + 0x16), at<BYTE>(p + 0x17));
    }
    std::fflush(g_showers);
}

// The fragments step: every part of every model that flies apart limb by limb (handler 0x429910): the place and the
// middle of the actor, how deep the floor is under the middle, how many parts still fly, then offset, speed, turn, fall
// (0 landed) and spin of the part, and which faces show (a bit each).
FILE* g_fragments = nullptr;

void record_fragments() {
    if (!g_fragments) return;
    for (DWORD a = at<DWORD>(0x50e400), n = 0; a && n < 2000; a = at<DWORD>(a), ++n) {
        if (at<DWORD>(a + 4) != 0x429910 || !at<DWORD>(a + 0xc8)) continue;
        for (int i = 0; i < at<BYTE>(a + 0xa2); ++i) {
            const DWORD p = at<DWORD>(a + 0xc8) + i * 20;
            std::fprintf(g_fragments, "%d,%08lx,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", g_step, a, at<short>(a + 0x70),
                         at<int>(a + 0x50), at<int>(a + 0x54), at<int>(a + 0x58), at<int>(a + 0x5c), at<int>(a + 0x60),
                         at<int>(a + 0x64), at<short>(a + 0xa4), at<BYTE>(a + 0xa1), i);
            for (int value = 0; value < 9; ++value) std::fprintf(g_fragments, ",%d", at<short>(p + value * 2));
            std::fprintf(g_fragments, ",%d,%d,%08lx%08lx%08lx%08lx\n", at<signed char>(p + 18), at<signed char>(p + 19),
                         at<DWORD>(a + 0xb4), at<DWORD>(a + 0xb0), at<DWORD>(a + 0xac), at<DWORD>(a + 0xa8));
        }
    }
    std::fflush(g_fragments);
}

void record() {
    const DWORD p = at<DWORD>(0x511fd0), c = at<DWORD>(0x511f48);
    if (!g_trace) {
        g_trace = std::fopen((g_out + "\\trace.csv").c_str(), "w");
        std::fputs("step,ticks,x,y,z,heading,vx,vy,vz,air,anim,form,transform,view,level,camx,camy,camz,campitch,camyaw,"
                   "height,legs_track,legs_frame,body_track,body_frame,health,radius,cx,cy,cz,preset,mode\n", g_trace);
    }
    if (!p) return;
    const DWORD m = at<DWORD>(p + 0xac), legs = at<DWORD>(p + 0xdc);
    std::fprintf(g_trace, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", g_step,
                 at<int>(0x511f58), at<int>(p + 0x50), at<int>(p + 0x54), at<int>(p + 0x58), at<short>(p + 0xb0),
                 at<int>(m + 0x15c), at<int>(m + 0x160), at<int>(m + 0x164), at<BYTE>(p + 0xb9), at<BYTE>(p + 0xbb),
                 at<BYTE>(m + 0xad), at<int>(m + 0xbc), at<BYTE>(m + 0xa4), at<BYTE>(m + 0xa6), at<int>(c),
                 at<int>(c + 4), at<int>(c + 8), at<int>(c + 0x1c), at<int>(c + 0x20), at<int>(m + 0xd4),
                 at<BYTE>(legs + 0xa0 + 0x11), at<short>(legs + 0xa0 + 0xc), at<BYTE>(p + 0xc8 + 0x11),
                 at<short>(p + 0xc8 + 0xc), at<short>(p + 0x1c), at<int>(p + 0x68), at<int>(p + 0x5c), at<int>(p + 0x60), at<int>(p + 0x64),
                 static_cast<signed char>(at<BYTE>(m + 0x311)), at<int>(at<DWORD>(0x511f80) + 0x5c));
    std::fflush(g_trace);
    record_soldiers();
    record_spawners();
    record_watched();
    record_combat();
    record_glows();
    record_showers();
    record_fragments();
    static bool boxed = false;
    if (boxed) return;
    boxed = true;
    FILE* b = std::fopen((g_out + "\\boxes.txt").c_str(), "w");
    for (DWORD a = at<DWORD>(0x4a05ac), n = 0; a && n < 2000; a = at<DWORD>(a + 0x24), ++n)
        std::fprintf(b, "x %.3f z %.3f hx %.3f hz %.3f flags %02x\n", at<short>(a) * 256 / 8192.0, at<short>(a + 4) * 256 / 8192.0,
                     at<short>(a + 12) * 16 / 8192.0, at<short>(a + 16) * 16 / 8192.0, at<BYTE>(a + 20));
    std::fclose(b);
}

// The state of the game (0x511fb8): 4 plays, 6 is a dead walker's restart, 11 the end of a mission, 13 the result screen.
// Behind it script variables 16 and 17: at 11 the mission is won when they are equal.
void record_state() {
    static int last = -1;
    const int state = at<int>(0x511fb8);
    const DWORD settings = at<DWORD>(0x511f80);
    if (state == last) return;
    say("state %d -> %d after step %d, variables 16 and 17: %d %d", last, state, g_step,
        settings ? at<int>(settings + 0x40) : -1, settings ? at<int>(settings + 0x44) : -1);
    last = state;
}

int g_message = -1;

// The queue of the radio: a ring of eight entries of 8 bytes, the message number first. Without a sound device only the
// first message of a mission is loaded and shown, all later ones wait for ever, so the step "message" puts another one
// in its place.
void record_radio() {
    static int last = 0;
    const int queued = at<short>(0x4a01c8), first = at<short>(0x4a01ca);
    const auto entry = [&](int n) { return reinterpret_cast<short*>(0x4a01cc + ((first + n) & 7) * 8); };
    if (g_message >= 0 && queued > 0 && at<int>(0x4a0400) == -1) {
        *entry(0) = static_cast<short>(g_message);
        g_message = -1;
    }
    for (int n = last; n < queued; ++n) say("radio message %d queued after step %d", *entry(n), g_step);
    last = queued;
}

// Every change of what the walker is locked on to (movement block +0x6c), with the time of the level (0x511ee4), which
// also counts before the lock step.
void record_target() {
    static DWORD last = 0;
    const DWORD p = at<DWORD>(0x511fd0), a = p ? at<DWORD>(at<DWORD>(p + 0xac) + 0x6c) : 0;
    if (a == last) return;
    last = a;
    say("target %d class %d flags %08lx team %d at %d %d %d, walker at %d %d heading %d, after step %d, level time %d",
        a ? at<WORD>(a + 0x14) : -1, a ? at<BYTE>(a + 0x16) : -1, a ? at<DWORD>(a + 0x24) : 0, a ? at<BYTE>(a + 0x18) : -1,
        a ? at<int>(a + 0x50) : 0, a ? at<int>(a + 0x54) : 0, a ? at<int>(a + 0x58) : 0, p ? at<int>(p + 0x50) : 0,
        p ? at<int>(p + 0x58) : 0, p ? at<short>(p + 0xb0) : 0, g_step, at<int>(0x511ee4));
}

// Called once per presented picture.
void presented() {
    record_state();
    record_radio();
    record_target();
    if (!g_lockstep || g_left <= 0) return;
    g_calls = 0;
    g_now += 8 * kTick;
    if (!at<DWORD>(0x511fd0)) return;  // a loading screen is no step: the run goes on with the next part of the mission
    record();
    ++g_step;
    InterlockedDecrement(&g_left);
    // Hold the game until the next keys are there, so that they count from the very next step.
    for (int i = 0; g_left <= 0 && i < 5000; ++i) Sleep(1);
}

struct Surface;
std::vector<Surface*> g_surfaces;
Surface* g_primary = nullptr;

void save(const std::string& path, const WORD* pixels, int pitch, int w, int h) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return;
    BITMAPFILEHEADER file = {0x4D42, 0, 0, 0, 54};
    BITMAPINFOHEADER info = {40, w, -h, 1, 32, BI_RGB};
    file.bfSize = 54 + w * h * 4;
    std::fwrite(&file, sizeof(file), 1, f);
    std::fwrite(&info, sizeof(info), 1, f);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const unsigned p = pixels[y * pitch + x];
            const unsigned r = p >> 11, g = (p >> 5) & 63, b = p & 31;
            const DWORD out = ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (b << 3 | b >> 2);
            std::fwrite(&out, 4, 1, f);
        }
    std::fclose(f);
}

struct Clipper : IDirectDrawClipper {
    STDMETHOD(QueryInterface)(REFIID, void**) { return E_NOINTERFACE; }
    STDMETHOD_(ULONG, AddRef)() { return 1; }
    STDMETHOD_(ULONG, Release)() { return 1; }
    STDMETHOD(GetClipList)(LPRECT, LPRGNDATA, LPDWORD) { return DD_OK; }
    STDMETHOD(GetHWnd)(HWND* w) { *w = g_window; return DD_OK; }
    STDMETHOD(Initialize)(LPDIRECTDRAW, DWORD) { return DD_OK; }
    STDMETHOD(IsClipListChanged)(BOOL* changed) { *changed = FALSE; return DD_OK; }
    STDMETHOD(SetClipList)(LPRGNDATA, DWORD) { return DD_OK; }
    STDMETHOD(SetHWnd)(DWORD, HWND) { return DD_OK; }
} g_clipper;

DDPIXELFORMAT pixel_format() {
    DDPIXELFORMAT f = {sizeof(DDPIXELFORMAT), DDPF_RGB};
    f.dwRGBBitCount = 16;
    f.dwRBitMask = 0xF800;
    f.dwGBitMask = 0x07E0;
    f.dwBBitMask = 0x001F;
    return f;
}

void note(const char* what) {
    static int n = 0;
    if (g_lockstep && n < 12) { ++n; say("present by %s at step %d", what, g_step); }
}

void trace_call(const char* what, const void* surface, const void* other) {
    static int n = 0;
    if (g_lockstep && n < 60) { ++n; say("%s on %p from %p (primary %p)", what, surface, other, (void*)g_primary); }
}

struct Surface : IDirectDrawSurface {
    int w, h, pitch;  // pitch in pixels
    DWORD caps;
    HDC dc;
    WORD* bits = nullptr;
    Surface* back = nullptr;
    int key = -1;

    Surface(int width, int height, DWORD c) : w(width), h(height), pitch((width + 1) & ~1), caps(c) {
        struct {
            BITMAPINFOHEADER header;
            DWORD masks[3];
        } info = {{40, pitch, -height, 1, 16, BI_BITFIELDS}, {0xF800, 0x07E0, 0x001F}};
        dc = CreateCompatibleDC(nullptr);
        void* memory = nullptr;
        SelectObject(dc, CreateDIBSection(dc, reinterpret_cast<BITMAPINFO*>(&info), DIB_RGB_COLORS, &memory, nullptr, 0));
        bits = static_cast<WORD*>(memory);
        g_surfaces.push_back(this);
    }

    void describe(LPDDSURFACEDESC d) {
        std::memset(d, 0, sizeof(*d));
        d->dwSize = sizeof(*d);
        d->dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_LPSURFACE;
        d->dwWidth = w;
        d->dwHeight = h;
        d->lPitch = pitch * 2;
        d->lpSurface = bits;
        d->ddsCaps.dwCaps = caps;
        d->ddpfPixelFormat = pixel_format();
    }

    void copy(RECT to, Surface* from, RECT area, bool keyed) {
        const int dw = to.right - to.left, dh = to.bottom - to.top;
        const int sw = area.right - area.left, sh = area.bottom - area.top;
        if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
        std::vector<WORD> line(static_cast<size_t>(dw));
        for (int y = 0; y < dh; ++y) {
            const int ty = to.top + y, sy = area.top + static_cast<int>(static_cast<long long>(y) * sh / dh);
            if (ty < 0 || ty >= h || sy < 0 || sy >= from->h) continue;
            for (int x = 0; x < dw; ++x) {
                const int tx = to.left + x, sx = area.left + static_cast<int>(static_cast<long long>(x) * sw / dw);
                if (tx < 0 || tx >= w || sx < 0 || sx >= from->w) continue;
                const WORD p = from->bits[sy * from->pitch + sx];
                if (!keyed || p != from->key) bits[ty * pitch + tx] = p;
            }
        }
    }

    STDMETHOD(QueryInterface)(REFIID id, void**) {
        say("surface QueryInterface %08lx", id.Data1);
        return E_NOINTERFACE;
    }
    STDMETHOD_(ULONG, AddRef)() { return 1; }
    STDMETHOD_(ULONG, Release)() { return 0; }
    STDMETHOD(AddAttachedSurface)(LPDIRECTDRAWSURFACE) { return DD_OK; }
    STDMETHOD(AddOverlayDirtyRect)(LPRECT) { return DD_OK; }
    STDMETHOD(Blt)(LPRECT to, LPDIRECTDRAWSURFACE from, LPRECT area, DWORD flags, LPDDBLTFX fx) {
        trace_call("Blt", this, from);
        const RECT all = {0, 0, w, h};
        const RECT target = to ? *to : all;
        if (flags & DDBLT_COLORFILL) {
            for (int y = target.top < 0 ? 0 : target.top; y < target.bottom && y < h; ++y)
                for (int x = target.left < 0 ? 0 : target.left; x < target.right && x < w; ++x)
                    bits[y * pitch + x] = static_cast<WORD>(fx->dwFillColor);
        } else if (from) {
            Surface* s = static_cast<Surface*>(from);
            const RECT whole = {0, 0, s->w, s->h};
            copy(target, s, area ? *area : whole, (flags & DDBLT_KEYSRC) != 0);
        }
        if (this == g_primary && from) { note("blt"); presented(); }
        return DD_OK;
    }
    STDMETHOD(BltBatch)(LPDDBLTBATCH, DWORD, DWORD) { return DDERR_UNSUPPORTED; }
    STDMETHOD(BltFast)(DWORD x, DWORD y, LPDIRECTDRAWSURFACE from, LPRECT area, DWORD trans) {
        trace_call("BltFast", this, from);
        Surface* s = static_cast<Surface*>(from);
        const RECT whole = {0, 0, s->w, s->h};
        const RECT a = area ? *area : whole;
        const RECT to = {static_cast<LONG>(x), static_cast<LONG>(y), static_cast<LONG>(x) + a.right - a.left,
                         static_cast<LONG>(y) + a.bottom - a.top};
        copy(to, s, a, (trans & DDBLTFAST_SRCCOLORKEY) != 0);
        if (this == g_primary) { note("bltfast"); presented(); }
        return DD_OK;
    }
    STDMETHOD(DeleteAttachedSurface)(DWORD, LPDIRECTDRAWSURFACE) { return DD_OK; }
    STDMETHOD(EnumAttachedSurfaces)(LPVOID, LPDDENUMSURFACESCALLBACK) { return DD_OK; }
    STDMETHOD(EnumOverlayZOrders)(DWORD, LPVOID, LPDDENUMSURFACESCALLBACK) { return DD_OK; }
    STDMETHOD(Flip)(LPDIRECTDRAWSURFACE, DWORD) {
        if (back) {
            std::swap(dc, back->dc);
            std::swap(bits, back->bits);
        }
        note("flip");
        presented();
        return DD_OK;
    }
    STDMETHOD(GetAttachedSurface)(LPDDSCAPS, LPDIRECTDRAWSURFACE* out) {
        if (!back) return DDERR_NOTFOUND;
        *out = back;
        return DD_OK;
    }
    STDMETHOD(GetBltStatus)(DWORD) { return DD_OK; }
    STDMETHOD(GetCaps)(LPDDSCAPS c) { c->dwCaps = caps; return DD_OK; }
    STDMETHOD(GetClipper)(LPDIRECTDRAWCLIPPER*) { return DDERR_NOCLIPPERATTACHED; }
    STDMETHOD(GetColorKey)(DWORD, LPDDCOLORKEY) { return DDERR_NOCOLORKEY; }
    STDMETHOD(GetDC)(HDC* out) { *out = dc; return DD_OK; }
    STDMETHOD(GetFlipStatus)(DWORD) { return DD_OK; }
    STDMETHOD(GetOverlayPosition)(LPLONG, LPLONG) { return DDERR_UNSUPPORTED; }
    STDMETHOD(GetPalette)(LPDIRECTDRAWPALETTE*) { return DDERR_NOPALETTEATTACHED; }
    STDMETHOD(GetPixelFormat)(LPDDPIXELFORMAT f) { *f = pixel_format(); return DD_OK; }
    STDMETHOD(GetSurfaceDesc)(LPDDSURFACEDESC d) { describe(d); return DD_OK; }
    STDMETHOD(Initialize)(LPDIRECTDRAW, LPDDSURFACEDESC) { return DD_OK; }
    STDMETHOD(IsLost)() { return DD_OK; }
    STDMETHOD(Lock)(LPRECT area, LPDDSURFACEDESC d, DWORD, HANDLE) {
        GdiFlush();
        if (this == g_primary) presented();  // the software renderer locks the screen once per picture
        describe(d);
        if (area) d->lpSurface = bits + area->top * pitch + area->left;
        return DD_OK;
    }
    STDMETHOD(ReleaseDC)(HDC) { return DD_OK; }
    STDMETHOD(Restore)() { return DD_OK; }
    STDMETHOD(SetClipper)(LPDIRECTDRAWCLIPPER) { return DD_OK; }
    STDMETHOD(SetColorKey)(DWORD, LPDDCOLORKEY k) { key = k ? static_cast<int>(k->dwColorSpaceLowValue) : -1; return DD_OK; }
    STDMETHOD(SetOverlayPosition)(LONG, LONG) { return DDERR_UNSUPPORTED; }
    STDMETHOD(SetPalette)(LPDIRECTDRAWPALETTE) { return DD_OK; }
    STDMETHOD(Unlock)(LPVOID) { return DD_OK; }
    STDMETHOD(UpdateOverlay)(LPRECT, LPDIRECTDRAWSURFACE, LPRECT, DWORD, LPDDOVERLAYFX) { return DDERR_UNSUPPORTED; }
    STDMETHOD(UpdateOverlayDisplay)(DWORD) { return DDERR_UNSUPPORTED; }
    STDMETHOD(UpdateOverlayZOrder)(DWORD, LPDIRECTDRAWSURFACE) { return DDERR_UNSUPPORTED; }
};

struct Draw : IDirectDraw {
    STDMETHOD(QueryInterface)(REFIID id, void**) {
        say("ddraw QueryInterface %08lx", id.Data1);
        return E_NOINTERFACE;
    }
    STDMETHOD_(ULONG, AddRef)() { return 1; }
    STDMETHOD_(ULONG, Release)() { return 0; }
    STDMETHOD(Compact)() { return DD_OK; }
    STDMETHOD(CreateClipper)(DWORD, LPDIRECTDRAWCLIPPER* out, IUnknown*) { *out = &g_clipper; return DD_OK; }
    STDMETHOD(CreatePalette)(DWORD, LPPALETTEENTRY, LPDIRECTDRAWPALETTE*, IUnknown*) { return DDERR_UNSUPPORTED; }
    STDMETHOD(CreateSurface)(LPDDSURFACEDESC d, LPDIRECTDRAWSURFACE* out, IUnknown*) {
        const DWORD caps = (d->dwFlags & DDSD_CAPS) ? d->ddsCaps.dwCaps : 0;
        const bool primary = (caps & DDSCAPS_PRIMARYSURFACE) != 0;
        const int w = (d->dwFlags & DDSD_WIDTH) && !primary ? d->dwWidth : g_width;
        const int h = (d->dwFlags & DDSD_HEIGHT) && !primary ? d->dwHeight : g_height;
        say("CreateSurface %dx%d caps %08lx", w, h, caps);
        Surface* s = new Surface(w, h, caps);
        if ((d->dwFlags & DDSD_BACKBUFFERCOUNT) && d->dwBackBufferCount) s->back = new Surface(w, h, DDSCAPS_BACKBUFFER);
        if (primary) g_primary = s;
        *out = s;
        return DD_OK;
    }
    STDMETHOD(DuplicateSurface)(LPDIRECTDRAWSURFACE, LPDIRECTDRAWSURFACE*) { return DDERR_UNSUPPORTED; }
    STDMETHOD(EnumDisplayModes)(DWORD, LPDDSURFACEDESC, LPVOID context, LPDDENUMMODESCALLBACK callback) {
        const int modes[3][2] = {{640, 480}, {800, 600}, {1024, 768}};
        for (const auto& m : modes) {
            DDSURFACEDESC d = {sizeof(d), DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT};
            d.dwWidth = m[0];
            d.dwHeight = m[1];
            d.lPitch = m[0] * 2;
            d.ddpfPixelFormat = pixel_format();
            if (callback(&d, context) == DDENUMRET_CANCEL) break;
        }
        return DD_OK;
    }
    STDMETHOD(EnumSurfaces)(DWORD, LPDDSURFACEDESC, LPVOID, LPDDENUMSURFACESCALLBACK) { return DD_OK; }
    STDMETHOD(FlipToGDISurface)() { return DD_OK; }
    STDMETHOD(GetCaps)(LPDDCAPS driver, LPDDCAPS hel) {
        for (LPDDCAPS c : {driver, hel})
            if (c) std::memset(reinterpret_cast<char*>(c) + 4, 0, c->dwSize - 4);
        return DD_OK;
    }
    STDMETHOD(GetDisplayMode)(LPDDSURFACEDESC d) {
        std::memset(d, 0, sizeof(*d));
        d->dwSize = sizeof(*d);
        d->dwWidth = g_width;
        d->dwHeight = g_height;
        d->lPitch = g_width * 2;
        d->ddpfPixelFormat = pixel_format();
        return DD_OK;
    }
    STDMETHOD(GetFourCCCodes)(LPDWORD n, LPDWORD) { *n = 0; return DD_OK; }
    STDMETHOD(GetGDISurface)(LPDIRECTDRAWSURFACE*) { return DDERR_NOTFOUND; }
    STDMETHOD(GetMonitorFrequency)(LPDWORD f) { *f = 60; return DD_OK; }
    STDMETHOD(GetScanLine)(LPDWORD line) { *line = 0; return DD_OK; }
    STDMETHOD(GetVerticalBlankStatus)(LPBOOL blank) { *blank = TRUE; return DD_OK; }
    STDMETHOD(Initialize)(GUID*) { return DD_OK; }
    STDMETHOD(RestoreDisplayMode)() { return DD_OK; }
    STDMETHOD(SetCooperativeLevel)(HWND window, DWORD flags) {
        say("SetCooperativeLevel %08lx", flags);
        g_window = window;
        return DD_OK;
    }
    STDMETHOD(SetDisplayMode)(DWORD w, DWORD h, DWORD bpp) {
        say("SetDisplayMode %lux%lux%lu (kept in memory)", w, h, bpp);
        g_width = w;
        g_height = h;
        return DD_OK;
    }
    STDMETHOD(WaitForVerticalBlank)(DWORD, HANDLE) { Sleep(2); return DD_OK; }
} g_draw;

// --- imports of the exe that would be seen or heard, or write outside the run ---

BOOL WINAPI no_sound(LPCSTR, HMODULE, DWORD) { return TRUE; }
int WINAPI no_box(HWND, LPCSTR text, LPCSTR title, UINT) {
    say("MessageBox %s: %s", title ? title : "", text ? text : "");
    static int boxes = 0;
    if (++boxes > 3) TerminateProcess(GetCurrentProcess(), 3);
    return IDOK;
}
HRESULT WINAPI no_dsound(const GUID*, void**, IUnknown*) { return E_FAIL; }
HRESULT WINAPI no_dsound_list(void*, void*) { return S_OK; }
HRESULT WINAPI no_com(REFCLSID id, IUnknown*, DWORD, REFIID, void** out) {
    say("CoCreateInstance %08lx refused", id.Data1);
    *out = nullptr;
    return E_FAIL;
}
LONG WINAPI no_reg_create(HKEY, LPCSTR, DWORD, LPSTR, DWORD, REGSAM, LPSECURITY_ATTRIBUTES, PHKEY, LPDWORD) {
    return ERROR_ACCESS_DENIED;
}
LONG WINAPI no_reg_set(HKEY, LPCSTR, DWORD, DWORD, const BYTE*, DWORD) { return ERROR_SUCCESS; }
int WINAPI no_cursor(BOOL) { return 0; }
BOOL WINAPI no_clip(const RECT*) { return TRUE; }
BOOL WINAPI no_cursor_pos(int, int) { return TRUE; }

// The disc question: the game wants a CD drive with the label of its disc. The run plays the own disc image from
// a copy of its files, so the drive the copy is on answers to it.
char g_drive = 'C';
DWORD WINAPI one_drive() { return 1u << (g_drive - 'A'); }
UINT WINAPI as_cd(LPCSTR) { return DRIVE_CDROM; }
BOOL WINAPI disc_label(LPCSTR, LPSTR label, DWORD size, LPDWORD, LPDWORD, LPDWORD, LPSTR, DWORD) {
    lstrcpynA(label, "FCOP_CD", size);
    return TRUE;
}
HANDLE WINAPI watched_open(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD how, DWORD flags,
                           HANDLE other) {
    const HANDLE file = CreateFileA(path, access, share, sa, how, flags, other);
    const DWORD error = GetLastError();
    say("open %s%s", path, file == INVALID_HANDLE_VALUE ? " (missing)" : "");
    SetLastError(error);
    return file;
}
LONG WINAPI watched_query(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type, LPBYTE data, LPDWORD size) {
    say("registry %s", name ? name : "");
    return RegQueryValueExA(key, name, reserved, type, data, size);
}

void hook(const char* dll, const char* name, const void* replacement) {
    BYTE* base = reinterpret_cast<BYTE*>(GetModuleHandleA(nullptr));
    const auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    const auto* imports = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(
        base + nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);
    for (; imports->Name; ++imports) {
        if (lstrcmpiA(reinterpret_cast<const char*>(base + imports->Name), dll) != 0) continue;
        auto* names = reinterpret_cast<IMAGE_THUNK_DATA*>(base + imports->OriginalFirstThunk);
        auto* slots = reinterpret_cast<IMAGE_THUNK_DATA*>(base + imports->FirstThunk);
        for (; names->u1.AddressOfData; ++names, ++slots) {
            if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal)) continue;
            const auto* by = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + names->u1.AddressOfData);
            if (std::strcmp(reinterpret_cast<const char*>(by->Name), name) != 0) continue;
            DWORD old = 0;
            VirtualProtect(slots, sizeof(*slots), PAGE_READWRITE, &old);
            slots->u1.Function = reinterpret_cast<DWORD_PTR>(replacement);
            VirtualProtect(slots, sizeof(*slots), old, &old);
            return;
        }
    }
    say("import %s!%s not found", dll, name);
}

void shot(const std::string& name) {
    GdiFlush();
    for (size_t i = 0; i < g_surfaces.size(); ++i) {
        const Surface* s = g_surfaces[i];
        if (s->w >= 640 && s->h >= 480)
            save(g_out + "\\" + name + "-" + std::to_string(i) + ".bmp", s->bits, s->pitch, s->w, s->h);
    }
    // What the window would show: its client area of the primary surface.
    RECT client = {};
    POINT at = {0, 0};
    if (g_primary && g_window && GetClientRect(g_window, &client) && ClientToScreen(g_window, &at) && at.x >= 0 &&
        at.y >= 0 && at.x + client.right <= g_primary->w && at.y + client.bottom <= g_primary->h && client.right > 0)
        save(g_out + "\\" + name + ".bmp", g_primary->bits + at.y * g_primary->pitch + at.x, g_primary->pitch,
             client.right, client.bottom);
    say("shot %s, window %ldx%ld", name.c_str(), client.right, client.bottom);
}

DWORD WINAPI drive(void*) {
    const char* steps = std::getenv("ORACLE_STEPS");
    std::string all = steps ? steps : "wait 10000;shot end";
    all += ';';
    int mission = 0;
    for (size_t from = 0, to; (to = all.find(';', from)) != std::string::npos; from = to + 1) {
        const std::string step = all.substr(from, to - from);
        int x = 0, y = 0, z = 0, w = 0, f = 0, s = 0, o = 0;
        char name[64] = {};
        if (std::sscanf(step.c_str(), "wait %d", &x) == 1) {
            Sleep(x);
        } else if (std::sscanf(step.c_str(), "shot %63s", name) == 1) {
            shot(name);
        } else if (std::sscanf(step.c_str(), "click %d %d", &x, &y) == 2) {
            const LPARAM at = MAKELPARAM(x, y);
            PostMessageA(g_window, WM_MOUSEMOVE, 0, at);
            Sleep(100);
            PostMessageA(g_window, WM_LBUTTONDOWN, MK_LBUTTON, at);
            Sleep(150);
            PostMessageA(g_window, WM_LBUTTONUP, 0, at);
            say("click %d %d", x, y);
        } else if (step.compare(0, 4, "lock") == 0) {
            // "lock early" right after the click on START does not wait for the mission: the next run begins with its
            // very first step.
            const bool early = step == "lock early";
            // On a busy machine a mission, or the second part of one, takes long to load.
            for (int i = 0; !early && i < 600 && !at<DWORD>(0x511fd0); ++i) Sleep(100);
            if (!early && !at<DWORD>(0x511fd0)) {
                say("no mission");
                TerminateProcess(GetCurrentProcess(), 4);
            }
            // The picked entry, now that the menu cannot reset it any more: only with entry 6 does the win of LAX1 go on
            // to LAX2 (0x40a670).
            if (mission) *reinterpret_cast<BYTE*>(0x511e01) = static_cast<BYTE>(mission - 1);
            LARGE_INTEGER c, f;
            QueryPerformanceCounter(&c);
            QueryPerformanceFrequency(&f);
            kTick = f.QuadPart / 300;
            if (!g_lockstep) g_now = c.QuadPart;
            g_lockstep = true;
            // Sound is refused, so releasing a sound that was never made must do nothing.
            DWORD old = 0;
            VirtualProtect(reinterpret_cast<void*>(0x431A10), 1, PAGE_EXECUTE_READWRITE, &old);
            *reinterpret_cast<BYTE*>(0x431A10) = 0xC3;
            hook("KERNEL32.dll", "QueryPerformanceCounter", reinterpret_cast<const void*>(virtual_counter));
            hook("USER32.dll", "GetAsyncKeyState", reinterpret_cast<const void*>(held_key));
            for (int i = 0; i < 14; ++i)
                say("key %d: player0 type %d code %d", i, at<int>(0x511c20 + i * 8), at<int>(0x511c24 + i * 8));
            if (early) continue;
            const DWORD p = at<DWORD>(0x511fd0);
            say("%s, player %08lx at %d %d %d heading %d", reinterpret_cast<const char*>(0x4cdb00), p, at<int>(p + 0x50),
                at<int>(p + 0x54), at<int>(p + 0x58), at<short>(p + 0xb0));
        } else if (step.compare(0, 4, "run ") == 0) {
            // run <steps> [vk vk ...]: that many steps with these keys held
            std::memset(g_held, 0, sizeof(g_held));
            const char* rest = step.c_str() + 4;
            char* end = nullptr;
            const long n = std::strtol(rest, &end, 10);
            for (rest = end; *rest; rest = end) {
                const long vk = std::strtol(rest, &end, 10);
                if (end == rest) break;
                g_held[vk & 255] = true;
            }
            g_left = n;
            for (int i = 0, loading = 0; g_left > 0 && i < 3000 && loading < 60000; Sleep(1))
                ++(at<DWORD>(0x511fd0) ? i : loading);
            if (g_left > 0) say("run stalled, %ld steps left, now %lld calls %d", g_left, g_now, g_calls);
        } else if ((f = std::sscanf(step.c_str(), "place %d %d %d %d", &x, &y, &z, &o)) >= 3) {
            // place <x> <z> <heading> [<height>]: without a height the walker keeps its own
            const DWORD p = at<DWORD>(0x511fd0);
            if (p) {
                if (f == 4) *reinterpret_cast<int*>(p + 0x54) = o;
                *reinterpret_cast<int*>(p + 0x50) = x;
                *reinterpret_cast<int*>(p + 0x58) = y;
                *reinterpret_cast<short*>(p + 0xb0) = static_cast<short>(z);
                const DWORD m = at<DWORD>(p + 0xac);
                std::memset(reinterpret_cast<void*>(m + 0x15c), 0, 12);
                say("place %d %d %d", x, y, z);
            }
        } else if (std::sscanf(step.c_str(), "onto %d %d %d", &x, &y, &z) == 3) {
            // onto <actor number> <dx> <dz>: the walker goes to where that actor is now, plus the offset
            const DWORD p = at<DWORD>(0x511fd0);
            DWORD a = at<DWORD>(0x50e400);
            for (int n = 0; a && n < 2000 && at<WORD>(a + 0x14) != x; a = at<DWORD>(a), ++n) {}
            if (p && a) {
                *reinterpret_cast<int*>(p + 0x50) = at<int>(a + 0x50) + y;
                *reinterpret_cast<int*>(p + 0x58) = at<int>(a + 0x58) + z;
                std::memset(reinterpret_cast<void*>(at<DWORD>(p + 0xac) + 0x15c), 0, 12);
                say("onto %d: %d %d", x, at<int>(a + 0x50) + y, at<int>(a + 0x58) + z);
            } else {
                say("onto %d: no such actor", x);
            }
        } else if (std::sscanf(step.c_str(), "variable %d %d", &x, &y) == 2 && x >= 0 && x < 57) {
            // variable <n> <value>: a variable of the mission scripts, 16 and 17 decide how the mission ends
            *reinterpret_cast<int*>(at<DWORD>(0x511f80) + 4 * x) = y;
            say("variable %d = %d", x, y);
        } else if (std::sscanf(step.c_str(), "countdown %d", &x) == 1) {
            // countdown <ticks>: what the scripts set to end the mission, 1/300 s
            *reinterpret_cast<int*>(0x511fc0) = x;
            say("countdown %d", x);
        } else if (std::sscanf(step.c_str(), "message %d", &x) == 1) {
            // message <n>: the first radio message of the mission is this one instead; before the click on START
            g_message = x;
            say("message %d", x);
        } else if (step == "combat") {
            if (!g_combat) watch_combat();
            say("combat");
        } else if (step == "glows") {
            if (!g_glows) {
                g_glows = std::fopen((g_out + "\\glows.csv").c_str(), "w");
                std::fputs("step,glow,flags,point,x,y,z,vx,vy,vz,size,stage,red,green,blue\n", g_glows);
            }
            say("glows");
        } else if (step == "showers") {
            if (!g_showers) {
                g_showers = std::fopen((g_out + "\\showers.csv").c_str(), "w");
                std::fputs("step,shower,effect,point,x,y,z,px,py,pz,vx,vy,vz,life,size,red,green,blue\n", g_showers);
            }
            say("showers");
        } else if (step == "fragments") {
            if (!g_fragments) {
                g_fragments = std::fopen((g_out + "\\fragments.csv").c_str(), "w");
                std::fputs("step,object,frame,x,y,z,mx,my,mz,floor,flying,part,dx,dy,dz,vx,vy,vz,turn,tip,fall,spin_turn,"
                           "spin_tip,faces\n", g_fragments);
            }
            say("fragments");
        } else if (std::sscanf(step.c_str(), "mute %d %d", &x, &y) == 2) {
            // mute <class> <team>: after combat
            g_mute.push_back({x, y});
            say("mute %d %d", x, y);
        } else if (step.compare(0, 6, "watch ") == 0) {
            // watch <actor number> ...: these actors to actors.csv and every braking to brakes.csv, step by step
            const char* rest = step.c_str() + 6;
            char* end = nullptr;
            for (long n; n = std::strtol(rest, &end, 10), end != rest; rest = end) g_watch.push_back(n);
            if (!g_actors) watch_braking();
            say("watch %d actors", static_cast<int>(g_watch.size()));
        } else if (std::sscanf(step.c_str(), "ahead %d %d %d %d", &w, &f, &s, &o) >= 3) {
            // ahead <actor> <forward> <side> [<other>]: the walker, or the other actor, goes to that far in front of
            // the actor and to its right, in original units
            const DWORD a = actor_of(w), moved = o ? actor_of(o) : at<DWORD>(0x511fd0);
            if (a && moved) {
                const long long dx = at<int>(a + 0x78), dz = at<int>(a + 0x80);
                const int to_x = at<int>(a + 0x50) + static_cast<int>((dx * f - dz * s) >> 16);
                const int to_z = at<int>(a + 0x58) + static_cast<int>((dz * f + dx * s) >> 16);
                *reinterpret_cast<int*>(moved + 0x60) += at<int>(a + 0x54) - at<int>(moved + 0x54);
                *reinterpret_cast<int*>(moved + 0x54) = at<int>(a + 0x54);
                *reinterpret_cast<int*>(moved + 0x5c) += to_x - at<int>(moved + 0x50);
                *reinterpret_cast<int*>(moved + 0x64) += to_z - at<int>(moved + 0x58);
                if (!o) {
                    take_walker_along(moved, to_x, to_z);
                    std::memset(reinterpret_cast<void*>(at<DWORD>(moved + 0xac) + 0x15c), 0, 12);
                }
                *reinterpret_cast<int*>(moved + 0x50) = to_x;
                *reinterpret_cast<int*>(moved + 0x58) = to_z;
                say("ahead of %d: %d %d (direction %lld %lld)", w, to_x, to_z, dx, dz);
            } else {
                say("ahead %d: no such actor", w);
            }
        } else if ((f = 0, std::sscanf(step.c_str(), "set %d %x %d %d %d", &x, &y, &z, &o, &f)) >= 4) {
            // set <actor> <offset hex> <bytes 1, 2 or 4> <value> [<skip>]: writes into the actor's object
            const DWORD a = actor_of(x, f);
            if (a) std::memcpy(reinterpret_cast<void*>(a + y), &o, static_cast<size_t>(z));
            say("set %d %x %d: %s", x, y, o, a ? "done" : "no such actor");
        } else if ((f = 0, std::sscanf(step.c_str(), "peek %d %x %d %d", &x, &y, &z, &f)) >= 3) {
            // peek <actor number> <offset hex> <count> [<skip>]: bytes of that actor's object to oracle.log. skip
            // passes over that many actors of the number: a turret is its base and then its gun.
            const DWORD a = actor_of(x, f);
            std::string bytes;
            char hex[4];
            for (int i = 0; a && i < z && i < 256; ++i) {
                std::snprintf(hex, sizeof(hex), " %02x", at<BYTE>(a + y + i));
                bytes += hex;
            }
            say("peek %d %x:%s", x, y, a ? bytes.c_str() : " no such actor");
        } else if (std::sscanf(step.c_str(), "middle %d", &x) == 1) {
            // middle <actor number>: every actor of that number, with its place (+0x50) and the middle it is aimed at
            // (+0x5c), and whether the walker has locked on to it (+0x6c of its data)
            const DWORD locked = at<DWORD>(at<DWORD>(at<DWORD>(0x511fd0) + 0xac) + 0x6c);
            say("locked on %d class %d", locked ? at<WORD>(locked + 0x14) : 0, locked ? at<BYTE>(locked + 0x16) : 0);
            for (int skip = 0; const DWORD a = actor_of(x, skip); ++skip)
                say("middle %d class %d flags %08lx health %d at %d %d %d middle %d %d %d ahead %d %d %d frame %d%s", x,
                    at<BYTE>(a + 0x16), at<DWORD>(a + 0x24), at<short>(a + 0x1c), at<int>(a + 0x50), at<int>(a + 0x54),
                    at<int>(a + 0x58), at<int>(a + 0x5c), at<int>(a + 0x60), at<int>(a + 0x64), at<int>(a + 0x78),
                    at<int>(a + 0x7c), at<int>(a + 0x80), at<short>(a + 0x70), a == locked ? " locked" : "");
        } else if (step == "floors") {
            // floors: the actors on the program's floor list (0x4a39c8), each with its place and the boxes of its model
            // (boxes a frame, x, y, z, half sizes in 1/512 cell) to oracle.log
            const DWORD count = at<DWORD>(0x4a3020);
            const DWORD p = at<DWORD>(0x511fd0), ref = at<DWORD>(p + 0xc4);
            // +0xf2 is how high it floats over its floor: 0 as walker, 4096 as hover
            say("floors: %lu, walker at %d %d %d, carried by %d, floating %d", count, at<int>(p + 0x50),
                at<int>(p + 0x54), at<int>(p + 0x58), ref ? at<WORD>(ref + 0x14) : 0, at<short>(p + 0xf2));
            for (DWORD i = 0; i < count && i < 24; ++i) {
                const DWORD a = at<DWORD>(0x4a39c8 + i * 8), boxes = at<DWORD>(at<DWORD>(a + 0x28) + 0x34);
                say("floor %d class %d at %d %d %d frame %d radius %d boxes %d", at<WORD>(a + 0x14), at<BYTE>(a + 0x16),
                    at<int>(a + 0x50), at<int>(a + 0x54), at<int>(a + 0x58), at<short>(a + 0x70), at<short>(a + 0x6e),
                    at<int>(boxes));
                std::string words;
                for (int w = 0x2c; w < 0x68; w += 4) words += " " + std::to_string(at<int>(a + w));
                say(" matrix:%s", words.c_str());
                for (int k = 0; k < at<int>(boxes) && k < 8; ++k) {
                    const DWORD b = boxes + 8 + at<short>(a + 0x70) * 16 + k * at<int>(boxes + 4);
                    say(" box %d: %d %d %d half %d %d %d", k, at<short>(b), at<short>(b + 2), at<short>(b + 4),
                        at<short>(b + 6), at<short>(b + 8), at<short>(b + 10));
                }
            }
        } else if (std::sscanf(step.c_str(), "actors %63s", name) == 1) {
            // actors <name>: every actor of the active list to <name>.csv, radar is its colour and shape byte
            FILE* f = std::fopen((g_out + "\\" + name + ".csv").c_str(), "w");
            if (f) {
                std::fputs("object,number,class,health,flags,radar,x,y,z\n", f);
                for (DWORD a = at<DWORD>(0x50e400), n = 0; a && n < 2000; a = at<DWORD>(a), ++n)
                    std::fprintf(f, "%08lx,%d,%d,%d,%08lx,%d,%d,%d,%d\n", a, at<WORD>(a + 0x14), at<BYTE>(a + 0x16),
                                 at<short>(a + 0x1c), at<DWORD>(a + 0x24), at<BYTE>(a + 0x23), at<int>(a + 0x50),
                                 at<int>(a + 0x54), at<int>(a + 0x58));
                std::fclose(f);
            }
        } else if (step == "corners") {
            const DWORD m = at<DWORD>(at<DWORD>(0x511fd0) + 0xac);
            for (int k = 0; k < 4; ++k)
                say("corner %d: %d %d %d", k, at<short>(m + 0xec + 8 * k), at<short>(m + 0xee + 8 * k),
                    at<short>(m + 0xf0 + 8 * k));
        } else if (std::sscanf(step.c_str(), "mission %d", &x) == 1) {
            // mission <n>: START loads mission n (1 to 8) instead of the first one, also a locked one. The menu has a
            // table of 24 byte entries, the n-th one is copied over the first. Before the click on START.
            const DWORD table = 0x4882E0;  // Crime War, 8 entries
            DWORD old = 0;
            VirtualProtect(reinterpret_cast<void*>(table), 24, PAGE_READWRITE, &old);
            std::memcpy(reinterpret_cast<void*>(table), reinterpret_cast<const void*>(table + (x - 1) * 24), 24);
            mission = x;
            say("mission %d", x);
        } else if (std::sscanf(step.c_str(), "weapons %d %d %d", &x, &y, &z) == 3) {
            // weapons <gun> <heavy> <special>: 0 to 4 in the order of the menu, also the locked ones. The menu reads
            // the pictures of these three widgets when it starts the mission.
            const int chosen[3] = {x, y, z};
            const DWORD widgets[3] = {0x487C48, 0x487C5C, 0x487C70};
            for (int i = 0; i < 3; ++i) *reinterpret_cast<short*>(widgets[i] + 0xE) = static_cast<short>(chosen[i]);
            say("weapons %d %d %d", x, y, z);
        } else if (std::sscanf(step.c_str(), "key %d", &x) == 1) {
            PostMessageA(g_window, WM_KEYDOWN, x, 0);
            Sleep(150);
            PostMessageA(g_window, WM_KEYUP, x, 0);
            say("key %d", x);
        }
    }
    say("done");
    TerminateProcess(GetCurrentProcess(), 0);
    return 0;
}

}  // namespace

extern "C" HRESULT WINAPI DirectDrawCreate(GUID*, LPDIRECTDRAW* out, IUnknown*) {
    static bool started = false;
    if (!started) CloseHandle(CreateThread(nullptr, 0, drive, nullptr, 0, nullptr));
    started = true;
    *out = &g_draw;
    return DD_OK;
}

extern "C" HRESULT WINAPI DirectDrawEnumerateA(LPDDENUMCALLBACKA callback, LPVOID context) {
    char name[] = "Primary Display Driver", driver[] = "display";
    callback(nullptr, name, driver, context);
    return DD_OK;
}

LONG CALLBACK crashed(EXCEPTION_POINTERS* e) {
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) return EXCEPTION_CONTINUE_SEARCH;
    // A race of the game's own file reader: a read that ends after the reader was reset. Drop it.
    if (e->ContextRecord->Eip == 0x416C32 && e->ContextRecord->Ebx == 0) {
        e->ContextRecord->Eip = 0x416C06;  // the callback's way out
        *reinterpret_cast<BYTE*>(0x4a03d8) = 0;
        say("late read dropped");
        return EXCEPTION_CONTINUE_EXECUTION;
    }
    say("access violation at %p, data %08lx, step %d", e->ExceptionRecord->ExceptionAddress,
        static_cast<unsigned long>(e->ExceptionRecord->ExceptionInformation[1]), g_step);
    return EXCEPTION_CONTINUE_SEARCH;
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    if (const char* out = std::getenv("ORACLE_OUT")) g_out = out;
    // On several cores loading a mission sometimes spins for ever. Assumed cause: the game's file reader (0x415f30) is
    // a thread that shares its state with the game without a lock.
    DWORD_PTR cores = 0, all = 0;
    if (GetProcessAffinityMask(GetCurrentProcess(), &cores, &all))
        SetProcessAffinityMask(GetCurrentProcess(), cores & ~(cores >> 1));
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    AddVectoredExceptionHandler(1, crashed);
    char self[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, self, MAX_PATH);
    g_drive = static_cast<char>(self[0] & ~0x20);
    hook("KERNEL32.dll", "GetLogicalDrives", reinterpret_cast<const void*>(one_drive));
    hook("KERNEL32.dll", "GetDriveTypeA", reinterpret_cast<const void*>(as_cd));
    hook("KERNEL32.dll", "GetVolumeInformationA", reinterpret_cast<const void*>(disc_label));
    hook("KERNEL32.dll", "CreateFileA", reinterpret_cast<const void*>(watched_open));
    hook("ADVAPI32.dll", "RegQueryValueExA", reinterpret_cast<const void*>(watched_query));
    hook("WINMM.dll", "PlaySoundA", reinterpret_cast<const void*>(no_sound));
    hook("USER32.dll", "MessageBoxA", reinterpret_cast<const void*>(no_box));
    hook("USER32.dll", "ShowCursor", reinterpret_cast<const void*>(no_cursor));
    hook("USER32.dll", "ClipCursor", reinterpret_cast<const void*>(no_clip));
    hook("USER32.dll", "SetCursorPos", reinterpret_cast<const void*>(no_cursor_pos));
    hook("DSOUND.dll", "DirectSoundCreate", reinterpret_cast<const void*>(no_dsound));
    hook("DSOUND.dll", "DirectSoundEnumerateA", reinterpret_cast<const void*>(no_dsound_list));
    hook("ole32.dll", "CoCreateInstance", reinterpret_cast<const void*>(no_com));
    hook("ADVAPI32.dll", "RegCreateKeyExA", reinterpret_cast<const void*>(no_reg_create));
    hook("ADVAPI32.dll", "RegSetValueExA", reinterpret_cast<const void*>(no_reg_set));
    return TRUE;
}
