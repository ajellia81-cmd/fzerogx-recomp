// This game's answers to the headset frontend's questions (gcn-recomp/runtime/vr_game.h),
// and its per-frame work on the guest thread: when to be in stereo, how to reach the
// game's own first-person camera, and the motion telemetry. See docs/dev/vr.md.
//
// Stereo -- the world around the viewer, six degrees of freedom -- for a live race: the
// player's own (not the title's demo), from the grid through the countdown to the end, and
// not paused (race_live in race.h). The theater panel for everything else: menus, the
// course flyover, the pause menu, the retired and results screens. The frontend holds a
// change for two frames before following it.
//
// First person is the game's: its race camera has a cockpit view, D-Up from the default
// view and D-Down back. The right thumbstick click asks for one or the other
// (set_first_person); the guest frame hook compares what was asked with the camera the game
// is in and, in a live race, taps the D-pad until they agree, a tap at a time. It reads the
// game's camera rather than counting taps, so a D-pad press of the player's own, or a race
// that starts in another view, is simply followed; and it never taps outside a live race,
// where the D-pad moves menu cursors. The tap reaches the game through map_pad, which the
// headset frontends call with each controller state they build.
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "gx/render.h"
#include "gx/render_gl.h"
#include "hw/pad.h"
#include "motion.h"
#include "race.h"
#include "vr_game.h"
#if defined(FZGX_IOS_FRONTEND) || defined(FZGX_IOS_INPUT_PROBE)
#include "../ios/guest_state.h"
#include "../ios/scene_context.h"
#include "recomp.h"
#include "runtime.h"
#include <cstring>
#include <cmath>
#include <unordered_set>
#include <unordered_map>
#include <mutex>
#include <string>
#endif

#if defined(FZGX_IOS_FRONTEND) || defined(FZGX_IOS_INPUT_PROBE)
static thread_local uint8_t ios_ordered_draw_tag=0;
static void ios_submit_ui_tag(uint8_t tag){
    // Stamp CPU-recorded GPU bytes; the host decoder consumes their metadata
    // in draw order, including RAM FIFOs and inlined display lists.
    gx::set_draw_tag(tag);
}
extern "C" unsigned fzgx_native_canvas_begin(unsigned owner){
    (void)owner;
    const unsigned previous=ios_ordered_draw_tag;
    bool generic=owner==0x8184D0A0u || owner==0x8184D10Cu ||
        owner==0x8184D2ACu || owner==0x8184D4C8u ||
        owner==0x818403D4u || owner==0x818408E8u;
    if(!(previous&0x40) || !generic){
        // Gameplay widgets and the original card/text-window system have
        // independent canvases, even when both appear in the same frame.
        bool window=(owner>=0x818B0000u && owner<=0x818C3374u) ||
            owner==0x8184D0A0u || owner==0x8184D10Cu ||
            owner==0x8184D2ACu || owner==0x8184D4C8u ||
            owner==0x81962164u || owner==0x819623A4u ||
            owner==0x819E29BCu || owner==0x819E2CB8u || owner==0x819E3A94u ||
            owner==0x819F53B0u || owner==0x81A23D64u ||
            owner==0x81A2CC64u || owner==0x81A2CEECu || owner==0x81A2D1A0u;
        ios_ordered_draw_tag=uint8_t((previous&~0xc0u)|0x40|(window?0x80:0));
    }
#if defined(FZGX_IOS_INPUT_PROBE)
    static thread_local std::unordered_set<unsigned> entered;
    if(entered.insert(owner).second)fprintf(stderr,"Native UI canvas scope entered: %08x\n",owner);
#endif
    if(ios_ordered_draw_tag!=previous)ios_submit_ui_tag(ios_ordered_draw_tag);
    return previous;
}
extern "C" void fzgx_native_canvas_end(unsigned previous){
    if(ios_ordered_draw_tag==previous)return;
    ios_ordered_draw_tag=uint8_t(previous);
    ios_submit_ui_tag(ios_ordered_draw_tag);
}
// The original engine collects text bounds between its window-begin and
// window-finish calls. This semantic state covers every caller, including
// title/card error paths that do not pass through a named modal dispatcher.
extern "C" unsigned fzgx_ui_sprite_begin(){
    const unsigned previous=ios_ordered_draw_tag;
    const uint32_t base=g_rel_base[6];
    if(base && (LD32(base+0x4BA30u) || LD32(base+0x4BA44u)))
        return fzgx_native_canvas_begin(0x8184D0A0u);
    return previous;
}
// Original immediate submission is independent of the sorted menu scene.
extern "C" unsigned fzgx_ui_immediate_begin(){
    const unsigned previous=ios_ordered_draw_tag;
    if(previous&0x40)return previous;
    const uint32_t base=g_rel_base[6];
    if(base && !LD8(base+0x4BA10u))return fzgx_native_canvas_begin(0);
    return previous;
}
#if defined(FZGX_IOS_INPUT_PROBE)
extern "C" void fzgx_trace_ui_text(void* opaque){
    if(!getenv("FZGX_TRACE_UI_TEXT"))return;
    const CPU* cpu=static_cast<CPU*>(opaque);
    unsigned address=cpu->r[3];
    if(address<0x80000000u || address>=0x83ffff00u)return;
    std::string text;
    for(unsigned i=0;i<180;++i){
        unsigned ch=LD8(address+i);
        if(!ch)break;
        if(ch>=32 && ch<127)text+=char(ch);else text+=' ';
    }
    if(text.size()<4)return;
    static thread_local std::unordered_set<std::string> seen;
    if(seen.size()<1200 && seen.insert(text).second){
        fprintf(stderr,"UI text: %s\n",text.c_str());
        const unsigned base=g_rel_base[6], data=g_rel_base[5];
        const unsigned settings=base+0x4B9CCu;
        const unsigned font=LD16(settings+12), row=data+0x1AEA8u+font*56u;
        fprintf(stderr,"Text owner=%08x font=%u size=%ux%u scale=%g,%g compensation=%u queued=%u\n",cpu->lr,font,unsigned(LD8(row+4)),unsigned(LD8(row+5)),LDF32(settings+28),LDF32(settings+32),unsigned(LD8(settings+69)),unsigned(LD8(settings+68)));
    }
}
#endif
// A composite of original pixel artwork uses local sizes on the menu canvas.
// Nesting (badge -> glow) must apply one correction to each copied record.
static thread_local unsigned ios_bitmap_group=0;
extern "C" unsigned fzgx_bitmap_group_begin(){unsigned previous=ios_bitmap_group;ios_bitmap_group=1;return previous;}
extern "C" void fzgx_bitmap_group_end(unsigned previous){ios_bitmap_group=previous;}
extern "C" void fzgx_bitmap_record(unsigned address){
#if defined(FZGX_IOS_RAW_2D)
    (void)address;
    return;
#endif
    if(ios_bitmap_group && (ios_ordered_draw_tag&0xc0u)==0x80u)
        STF32(address+16,LDF32(address+16)*.75f);
}
static std::mutex ios_ui_queue_mutex;
static std::unordered_map<unsigned,uint8_t> ios_ui_queue;
extern "C" void fzgx_ui_queue_record(unsigned address,void* opaque){
#if defined(FZGX_IOS_INPUT_PROBE)
    if(getenv("FZGX_TRACE_UI_QUEUES") && fzgx::race_read().paused){
        const CPU* cpu=static_cast<CPU*>(opaque);
        unsigned sp=cpu->r[1];char trace[512];unsigned at=0;
        at+=snprintf(trace+at,sizeof(trace)-at,"UI enqueue native=%u chain=",unsigned(bool(ios_ordered_draw_tag&0x40)));
        for(unsigned depth=0;depth<12 && at+16<sizeof(trace);++depth){
            if(sp<0x80000000u || sp>=0x84000000u)break;
            unsigned next=LD32(sp);
            if(next<=sp || next>=0x84000000u)break;
            at+=snprintf(trace+at,sizeof(trace)-at,"%08x,",LD32(next+4));sp=next;
        }
        static thread_local std::unordered_set<std::string> seen;
        if(seen.size()<80 && seen.insert(trace).second)fprintf(stderr,"%s\n",trace);
    }
#endif
#if defined(FZGX_IOS_INPUT_PROBE)
    if(getenv("FZGX_TRACE_UI_QUEUES") && address>=0x80000000u && address<0x83ffff00u &&
       (LD32(address+48)&0x400000u) && std::fabs(LDF32(address+12))<.001f && LDF32(address+8)>400){
        const CPU* cpu=static_cast<CPU*>(opaque);unsigned sp=cpu->r[1];std::string trace;
        for(unsigned depth=0;depth<12;++depth){
            if(sp<0x80000000u || sp>=0x83ffff00u)break;
            unsigned next=LD32(sp);if(next<=sp || next>=0x83ffff00u)break;
            char part[32];snprintf(part,sizeof(part),"%08x,",LD32(next+4));trace+=part;sp=next;
        }
        static std::unordered_set<std::string> seen;
        if(seen.size()<30 && seen.insert(trace).second)fprintf(stderr,"Direct footer enqueue chain=%s\n",trace.c_str());
    }
#endif
#if defined(FZGX_IOS_INPUT_PROBE)
    if(getenv("FZGX_TRACE_UI_QUEUES") && address>=0x80000000u && address<0x83ffff00u){
        const float x=LDF32(address+4), y=LDF32(address+8);
        if((std::fabs(x-68.f)<4 || std::fabs(x-572.f)<4) && std::fabs(y-57.f)<12){
            const CPU* cpu=static_cast<CPU*>(opaque); unsigned sp=cpu->r[1]; std::string trace;
            for(unsigned depth=0;depth<10;++depth){
                if(sp<0x80000000u || sp>=0x83ffff00u)break;
                unsigned next=LD32(sp);if(next<=sp || next>=0x83ffff00u)break;
                char part[32];snprintf(part,sizeof(part),"%08x,",LD32(next+4));trace+=part;sp=next;
            }
            char prefix[160];snprintf(prefix,sizeof(prefix),"Emblem enqueue id=%08x flags=%08x x=%.2f y=%.2f scale=%.3f,%.3f chain=",LD32(address),LD32(address+48),x,y,LDF32(address+16),LDF32(address+20));
            trace=prefix+trace;
            static std::unordered_set<std::string> seen;
            if(seen.size()<60 && seen.insert(trace).second)fprintf(stderr,"%s\n",trace.c_str());
        }
    }
#endif
    std::lock_guard<std::mutex> lock(ios_ui_queue_mutex);
    // Queue records use a fixed guest pool. Overwrite even zero ownership and
    // retain slots through consumption, avoiding per-frame erase/reallocation.
    ios_ui_queue[address]=ios_ordered_draw_tag&0xc0;
}
extern "C" unsigned fzgx_ui_queue_draw(unsigned address){
    uint8_t native=0;
    {std::lock_guard<std::mutex> lock(ios_ui_queue_mutex);
        auto it=ios_ui_queue.find(address);
        if(it!=ios_ui_queue.end())native=it->second;
    }
#if defined(FZGX_IOS_INPUT_PROBE)
    if(native&0x40){static unsigned reported=0;if(reported++<3)fprintf(stderr,"Native queued UI consumed: %08x\n",address);}
#endif
    const unsigned previous=ios_ordered_draw_tag;
    ios_ordered_draw_tag=uint8_t((previous&~0xc0u)|native);
    if(ios_ordered_draw_tag!=previous)ios_submit_ui_tag(ios_ordered_draw_tag);
    return previous;
}
#endif

namespace {

// The latest answer, for the render thread: decided on the guest thread from one
// consistent frame of the game's memory.
std::atomic<bool> g_stereo{false};

// What the viewer asked for: -1 nothing yet (no headset, or not asked), 0 the game's chase
// camera, 1 first person.
std::atomic<int> g_want_fp{-1};

// A D-pad tap in progress: the button, held until the frame count passes `until`.
std::atomic<uint16_t> g_tap_button{0};
std::atomic<uint32_t> g_tap_until{0};

constexpr uint32_t kTapFrames = 4;      // held this many game frames
constexpr uint32_t kTapSettle = 20;     // and no other until this many after it ends
constexpr int kTapTries = 3;            // taps that change nothing before giving up on a request

// Frames a race must have been live before stereo comes back after it was not. A quit from
// the pause menu unpauses the race for about 30 frames before the race ends, which would
// otherwise blink into stereo on the way out; resuming costs the same wait.
constexpr uint32_t kResumeFrames = 45;

// FZGX_VRLOG=1: each tap, each change of the stereo answer and of the race fields it is
// decided from. FZGX_FP=0/1 asks for the chase or first-person camera from the start, as
// the right stick click would: with no headset the taps are only logged (the desktop does
// not call map_pad), which shows what a headset would do.
bool log() {
    static const bool on = getenv("FZGX_VRLOG") != nullptr;
    return on;
}

void guest_frame(uint32_t frame) {
#ifdef FZGX_IOS_FRONTEND
    ios_guest::motor.store(pad_motor(0),std::memory_order_relaxed);
#endif
    static const bool preset = [] {
        if (const char* e = getenv("FZGX_FP")) g_want_fp.store(atoi(e) ? 1 : 0);
        return true;
    }();
    (void)preset;
    const fzgx::Race race = fzgx::race_read();
#if defined(FZGX_IOS_FRONTEND) || defined(FZGX_IOS_INPUT_PROBE)
    unsigned modes=0;
    for(unsigned k=0;k<g_recomp_rel_count;++k){
        const auto& m=g_recomp_rels[k];bool linked=false;
        for(unsigned s=0;s<m.count;++s)linked|=g_rel_base[k*REL_MAX_SECTIONS+m.sections[s].index]!=0;
        if(!linked)continue;
        modes|=ios_guest::module_mask(m.name);
    }
#if defined(FZGX_IOS_INPUT_PROBE)
    const uint32_t mainBase=g_rel_base[6];
    if(mainBase){
        const unsigned selection=LD16(mainBase+0x8B3A0u);
        const unsigned cursor=LD16(mainBase+0x8B42Cu);
        static unsigned oldSelection=~0u,oldCursor=~0u;
        if(selection!=oldSelection || cursor!=oldCursor){
            fprintf(stderr,"Guest selection state: frame=%u selection=%u cursor=%u modules=%u\n",frame,selection,cursor,modes);
            oldSelection=selection;oldCursor=cursor;
        }
    }
#endif
    ios_guest::modules.store(modes,std::memory_order_relaxed);
    ios_guest::phase.store(race.linked?race.state:-1,std::memory_order_relaxed);
#endif
    const bool race_live = fzgx::race_live(race);
    static fzgx::Race last;
    if (log() && (race.state != last.state || race.player_race != last.player_race || race.paused != last.paused ||
                  !race.machine != !last.machine))
        fprintf(stderr, "[vr] frame %u: state %d, player race %d, paused %d, machine %08X\n", frame, race.state,
                race.player_race, race.paused, race.machine);
    last = race;
    // From the grid on a fresh race stereo comes at once; after a pause, only once the race
    // has stayed live for kResumeFrames.
    static uint32_t live_since = 0;
    static bool was_live = false, was_paused = false;
    if (race_live && !was_live) live_since = frame;
    if (!race_live && race.paused) was_paused = true;
    if (!race.player_race) was_paused = false;
    was_live = race_live;
    const bool live = race_live && (!was_paused || frame - live_since >= kResumeFrames);
    if (live) was_paused = false;
    if (log() && live != g_stereo.load(std::memory_order_relaxed))
        fprintf(stderr, "[vr] frame %u: %s (state %d, player race %d, paused %d)\n", frame, live ? "stereo" : "theater",
                race.state, race.player_race, race.paused);
    g_stereo.store(live, std::memory_order_relaxed);
#if defined(FZGX_IOS_FRONTEND) || defined(FZGX_IOS_INPUT_PROBE)
    ios_ordered_draw_tag=ios_context::encode(modes,race.linked?race.state:-1,live);
    // Same original display-mode test used by the game's shared coordinate
    // compensation helper: modes 1 and 2 use a wide authored canvas.
#if defined(FZGX_IOS_INPUT_PROBE)
    // Read-only original bitmap evidence, kept inside encrypted route logs.
    if(const uint32_t data=g_rel_base[5]){
        static bool dumped=false;
        const uint32_t entry=data+0xFCD4u+150u*40;
        if(!dumped && LD32(entry)==1){
            const uint32_t bank=LD32(entry+32);
            if(bank>=0x80000000u && bank<0x83fff000u){
                dumped=true;
                fprintf(stderr,"Original replay bank header:");
                for(unsigned j=0;j<16;++j)fprintf(stderr,"%02x",LD8(bank+j));
                fprintf(stderr,"\n");
                const uint32_t table=LD32(bank+4);
                if(table>=0x80000000u && table<0x83fff000u){
                    const uint32_t image=table+7*16;
                    fprintf(stderr,"Original replay bitmap descriptor:");
                    for(unsigned j=0;j<16;++j)fprintf(stderr,"%02x",LD8(image+j));
                    fprintf(stderr,"\n");
                    const uint32_t pixels=LD32(image);
                    if(pixels>=0x80000000u && pixels<0x83fff000u){
                        fprintf(stderr,"Original replay bitmap data:");
                        for(unsigned j=0;j<256;++j)fprintf(stderr,"%02x",LD8(pixels+j));
                        fprintf(stderr,"\n");
                    }
                }
            }
        }
    }
#endif
    const uint32_t canvasBase=g_rel_base[6];
    const unsigned displayMode=canvasBase?LD32(canvasBase+0x6F5F0u):0;
    if(displayMode==1 || displayMode==2)ios_ordered_draw_tag|=0x80;
#if defined(FZGX_IOS_INPUT_PROBE)
    static unsigned previousDisplay=~0u;
    if(previousDisplay!=displayMode){
        fprintf(stderr,"Guest authored canvas: frame=%u display_mode=%u wide=%u\n",frame,displayMode,unsigned(bool(ios_ordered_draw_tag&0x80)));
        previousDisplay=displayMode;
    }
#endif
    gx::set_draw_tag(ios_ordered_draw_tag);
#endif

    // Bring the game's camera to what was asked, in a live race only.
    static uint32_t next_tap = 0;
    static int tries = 0, tries_for = -1;
    const int want = g_want_fp.load(std::memory_order_relaxed);
    const bool fp = race.camera == 0;
    if (want != tries_for || (want == 1) == fp) {
        tries = 0;   // a new request, or this one met
        tries_for = want;
    }
    if (live && race.state == fzgx::kRacing && want >= 0 && race.camera >= 0 && frame >= next_tap &&
        tries < kTapTries) {
        if (want == 1 && !fp) {
            g_tap_button.store(PAD_UP, std::memory_order_relaxed);
        } else if (want == 0 && fp) {
            g_tap_button.store(PAD_DOWN, std::memory_order_relaxed);
        } else {
            g_tap_button.store(0, std::memory_order_relaxed);
        }
        if (const uint16_t b = g_tap_button.load(std::memory_order_relaxed)) {
            g_tap_until.store(frame + kTapFrames, std::memory_order_relaxed);
            next_tap = frame + kTapFrames + kTapSettle;
            if (++tries == kTapTries && log()) fprintf(stderr, "[vr] the camera has not followed; giving up\n");
            if (log()) fprintf(stderr, "[vr] frame %u: camera %d, %s asked: D-%s\n", frame, race.camera,
                               want ? "first person" : "chase", b == PAD_UP ? "Up" : "Down");
        }
    }

    fzgx::motion_frame(race);
}

bool wants_stereo(const gx::Batch&) { return g_stereo.load(std::memory_order_relaxed); }

// Called on every change of view: with on=false whenever the view leaves stereo too, which
// a pause does. Nothing is tapped then (not live); the frontend asks again on the way back.
void set_first_person(bool on, const VrConfig&) { g_want_fp.store(on ? 1 : 0, std::memory_order_relaxed); }

void map_pad(PadState& p) {
    const uint16_t b = g_tap_button.load(std::memory_order_relaxed);
    if (b && gx::g_frames_submitted.load(std::memory_order_relaxed) < g_tap_until.load(std::memory_order_relaxed))
        p.buttons |= b;
}

void config_defaults(VrConfig& c) {
    // A game unit is a metre by the speedometer (a unit a second is 3.6 of its km/h), so
    // the world is drawn life-size until the headset says otherwise.
    c.units_per_metre = 1.0f;
}

// The machines' shadows: a quad under each machine, computed by the game in view space and
// pulled along the lines of sight towards the camera, so that it is drawn over the track
// without fighting it. In stereo it floated about halfway up the machine. Put back by
// `shadow_push` units (vr.txt), a distance chosen by eye: the pull measured at about 1.5 to 3
// units against the machines in one frame (docs/dev/vr.md).
void config_loaded(const VrConfig& c) { gx::render_set_push_out(c.get("shadow_push", 2.0f)); }

// A shadow is the only perspective draw seen whose only texture is a copy of part of the
// frame (each machine's shadow, rendered as the race loads).
int eye_filter(const gx::PixelState&, const gx::EyeDrawFacts& f) {
    if (f.ortho || f.indirect || !f.samples_copy || f.samples_fullscreen_copy) return gx::EyeKeep;
    for (uint64_t h : f.tex_hash)
        if (h) return gx::EyeKeep;
    return gx::EyePushOut;
}

const bool installed = [] {
    vr::GameHooks h;
    h.config_defaults = config_defaults;
    h.config_loaded = config_loaded;
    h.eye_filter = eye_filter;
    h.wants_stereo = wants_stereo;
    h.set_first_person = set_first_person;
    h.map_pad = map_pad;
    // Boost (Y) on the right grip, the spin attack (Z) on the left. The player never needs
    // the D-pad, the left grip's otherwise: the camera taps above are the hook's own.
    h.grip_right = PAD_Y;
    h.grip_left = PAD_Z;
    vr::set_game_hooks(h);
    gx::set_guest_frame_hook(guest_frame);
    return true;
}();

}  // namespace


