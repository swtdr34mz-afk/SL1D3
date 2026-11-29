// SL1D3 core tests: curves, encoding, capture, port matching, glide, pickup, clock, sender.

#include "Capture.h"
#include "Morph.h"
#include "Motion.h"
#include "Sender.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace swtd::sl1d3;

static int failures = 0, checks = 0;

template <typename T> static std::string str (const T& v) { return std::to_string (v); }
static std::string str (const std::string& v) { return "\"" + v + "\""; }

#define CHECK(cond) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { ++checks; auto _a = (a); auto _b = (b); if (! (_a == _b)) { ++failures; \
    std::printf ("FAIL %s:%d  %s == %s  (%s vs %s)\n", __FILE__, __LINE__, #a, #b, str (_a).c_str(), str (_b).c_str()); } } while (0)

static void curves()
{
    for (int c = 0; c < numCurves; ++c)
    {
        CHECK (std::abs (shape ((Curve) c, 0.0)) < 1e-9);
        CHECK (std::abs (shape ((Curve) c, 1.0) - 1.0) < 1e-9);
        double prev = 0.0;
        for (int i = 0; i <= 100; ++i)   // never goes backwards
        {
            const double v = shape ((Curve) c, i / 100.0);
            CHECK (v + 1e-12 >= prev);
            prev = v;
        }
    }
    CHECK (shape (Curve::early, 0.25) > 0.5);
    CHECK (shape (Curve::late, 0.75) < 0.5);
    CHECK_EQ (shape (Curve::jump, 0.49), 0.0);
    CHECK_EQ (shape (Curve::jump, 0.5), 1.0);
    CHECK (std::abs (shape (Curve::smooth, 0.5) - 0.5) < 1e-9);
}

static void values()
{
    Param p;
    p.a = 20; p.b = 100;
    CHECK_EQ (valueAt (p, 0.0), 20);
    CHECK_EQ (valueAt (p, 1.0), 100);
    CHECK_EQ (valueAt (p, 0.5), 60);
    CHECK_EQ (valueAt (p, -3.0), 20);
    CHECK_EQ (valueAt (p, 7.0), 100);

    // Going down works too.
    p.a = 127; p.b = 0;
    CHECK_EQ (valueAt (p, 0.5), 64);

    // Window: reverb opens only in the last third.
    p.a = 0; p.b = 90; p.from = 2.0f / 3.0f; p.to = 1.0f;
    CHECK_EQ (valueAt (p, 0.5), 0);
    CHECK_EQ (valueAt (p, 2.0 / 3.0), 0);
    CHECK_EQ (valueAt (p, 1.0), 90);
    CHECK (valueAt (p, 0.84) > 40 && valueAt (p, 0.84) < 50);

    // Reversed window is the same window.
    p.from = 1.0f; p.to = 2.0f / 3.0f;
    CHECK_EQ (valueAt (p, 1.0), 90);

    // Zero-width window = switch at that point.
    p.from = p.to = 0.25f;
    CHECK_EQ (valueAt (p, 0.2), 0);
    CHECK_EQ (valueAt (p, 0.25), 90);

    // Values outside the range are clamped.
    Param q; q.a = -5; q.b = 500;
    CHECK_EQ (valueAt (q, 0.0), 0);
    CHECK_EQ (valueAt (q, 1.0), 127);
    q.kind = Kind::nrpn;
    CHECK_EQ (valueAt (q, 1.0), 500);
}

static void encoding()
{
    uint8_t b[12] = {};
    Param p; p.channel = 3; p.number = 74;
    CHECK_EQ (encode (p, 99, b), 3);
    CHECK_EQ ((int) b[0], 0xB2); CHECK_EQ ((int) b[1], 74); CHECK_EQ ((int) b[2], 99);

    p.channel = 16; p.kind = Kind::cc14; p.number = 1;
    CHECK_EQ (encode (p, 8192 + 5, b), 6);
    CHECK_EQ ((int) b[0], 0xBF); CHECK_EQ ((int) b[1], 1); CHECK_EQ ((int) b[2], 64);
    CHECK_EQ ((int) b[3], 0xBF); CHECK_EQ ((int) b[4], 33); CHECK_EQ ((int) b[5], 5);

    p.channel = 1; p.kind = Kind::nrpn; p.number = 300;   // 300 = 2 * 128 + 44
    CHECK_EQ (encode (p, 16383, b), 12);
    CHECK_EQ ((int) b[1], 99); CHECK_EQ ((int) b[2], 2);
    CHECK_EQ ((int) b[4], 98); CHECK_EQ ((int) b[5], 44);
    CHECK_EQ ((int) b[7], 6);  CHECK_EQ ((int) b[8], 127);
    CHECK_EQ ((int) b[10], 38); CHECK_EQ ((int) b[11], 127);

    // Channel out of range is clamped, never a different status byte.
    p.kind = Kind::cc; p.channel = 40;
    encode (p, 1, b);
    CHECK_EQ ((int) b[0], 0xBF);
}

static void names()
{
    Param p; p.number = 74;
    CHECK_EQ (displayName (p), std::string ("Cutoff"));
    p.number = 23;
    CHECK_EQ (displayName (p), std::string ("CC 23"));
    p.kind = Kind::nrpn; p.number = 1000;
    CHECK_EQ (displayName (p), std::string ("NRPN 1000"));
    p.name = "Wavefolder";
    CHECK_EQ (displayName (p), std::string ("Wavefolder"));
}

static void portMatching()
{
    CHECK_EQ (normalisePortName ("MIDIIN2 (minilogue xd)"), std::string ("minilogue xd"));
    CHECK_EQ (normalisePortName ("MIDIOUT2 (minilogue xd)"), std::string ("minilogue xd"));
    CHECK_EQ (normalisePortName ("Digitakt MIDI 1"), std::string ("digitakt 1"));
    CHECK_EQ (normalisePortName ("Peak MIDI In"), std::string ("peak"));

    std::vector<std::string> outs { "MIDIOUT2 (minilogue xd)", "Digitakt", "Peak MIDI Out", "Microsoft GS Wavetable Synth" };
    CHECK_EQ (matchOutputForInput ("MIDIIN2 (minilogue xd)", outs), 0);
    CHECK_EQ (matchOutputForInput ("Digitakt", outs), 1);
    CHECK_EQ (matchOutputForInput ("Peak MIDI In", outs), 2);
    CHECK_EQ (matchOutputForInput ("Arturia KeyStep 37", outs), -1);
    CHECK_EQ (matchOutputForInput ("", outs), -1);

    // Linux ALSA names that only share the device part.
    std::vector<std::string> alsa { "minilogue xd:minilogue xd _ SOUND 24:1", "Digitakt:Digitakt MIDI 1 28:0" };
    CHECK_EQ (matchOutputForInput ("minilogue xd:minilogue xd _ KBD/KNOB 24:0", alsa), 0);

    // Two equally good candidates: no guess.
    std::vector<std::string> twins { "Volca Bass A", "Volca Bass B" };
    CHECK_EQ (matchOutputForInput ("Volca Bass", twins), -1);
}

static void capture()
{
    Capture c;
    std::vector<Param> params;

    // Not capturing: nothing happens.
    const uint8_t cut[3] = { 0xB0, 74, 40 };
    c.feed ("Peak", cut, 3);
    CHECK_EQ (c.numTouched(), 0);

    // Scene A: cutoff turned from 40 down to 12, resonance touched once.
    c.begin (Side::a);
    for (int v = 40; v >= 12; v -= 4) { const uint8_t m[3] = { 0xB0, 74, (uint8_t) v }; c.feed ("Peak", m, 3); }
    { const uint8_t m[3] = { 0xB0, 74, 12 }; c.feed ("Peak", m, 3); }
    { const uint8_t m[3] = { 0xB1, 71, 30 }; c.feed ("Peak", m, 3); }
    // Ignored: sustain pedal, bank select, all notes off, notes.
    { const uint8_t m[3] = { 0xB0, 64, 127 }; c.feed ("Peak", m, 3); }
    { const uint8_t m[3] = { 0xB0, 0, 1 };    c.feed ("Peak", m, 3); }
    { const uint8_t m[3] = { 0xB0, 123, 0 };  c.feed ("Peak", m, 3); }
    { const uint8_t m[3] = { 0x90, 60, 100 }; c.feed ("Peak", m, 3); }
    CHECK_EQ (c.numTouched(), 2);
    CHECK_EQ (c.apply (params), 2);
    CHECK (! c.isActive());
    CHECK_EQ ((int) params.size(), 2);
    CHECK_EQ (params[0].number, 74);   // first touched comes first
    CHECK_EQ (params[0].a, 12);
    CHECK_EQ (params[0].b, 40);        // where the knob was before
    CHECK_EQ (params[1].channel, 2);

    // Scene B: cutoff opened to 120, plus an NRPN on another synth.
    c.begin (Side::b);
    { const uint8_t m[3] = { 0xB0, 74, 120 }; c.feed ("Peak", m, 3); }
    const uint8_t nrpn[] = { 0xB4, 99, 1, 0xB4, 98, 10, 0xB4, 6, 64, 0xB4, 38, 3 };
    for (int i = 0; i < 12; i += 3) c.feed ("Hydra", nrpn + i, 3);
    CHECK_EQ (c.apply (params), 1);
    CHECK_EQ (params[0].a, 12);
    CHECK_EQ (params[0].b, 120);
    CHECK_EQ ((int) params.size(), 3);
    CHECK (params[2].kind == Kind::nrpn);
    CHECK_EQ (params[2].number, 138);
    CHECK_EQ (params[2].b, (64 << 7) | 3);
    CHECK_EQ (params[2].a, 64 << 7);
    CHECK_EQ (params[2].channel, 5);

    // Limit is respected.
    c.begin (Side::a);
    for (int cc = 1; cc < 30; ++cc) { const uint8_t m[3] = { 0xB0, (uint8_t) cc, 1 }; c.feed ("X", m, 3); }
    c.apply (params, 10);
    CHECK_EQ ((int) params.size(), 10);

    // Cancel keeps everything as it was.
    c.begin (Side::a);
    { const uint8_t m[3] = { 0xB0, 74, 1 }; c.feed ("Peak", m, 3); }
    c.cancel();
    CHECK_EQ (params[0].a, 12);
}

static void motion()
{
    Motion m;
    CHECK_EQ (m.position(), 0.0);
    m.glideTo (1.0, 1000.0, 0.0);
    CHECK (m.isGliding());
    m.tick (500.0);
    CHECK (std::abs (m.position() - 0.5) < 1e-9);
    CHECK (std::abs (m.target() - 1.0) < 1e-9);
    m.tick (1500.0);
    CHECK_EQ (m.position(), 1.0);
    CHECK (! m.isGliding());

    // A cut is instant.
    m.glideTo (0.0, 0.0, 2000.0);
    CHECK_EQ (m.position(), 0.0);
    CHECK (! m.isGliding());

    // Quantised: waits for its start time, then runs.
    m.delayedGlide (1.0, 100.0, 3000.0);
    m.tick (2990.0);
    CHECK (m.isWaiting (2990.0));
    CHECK_EQ (m.position(), 0.0);
    m.tick (3050.0);
    CHECK (std::abs (m.position() - 0.5) < 1e-9);

    // A hand move stops the glide.
    m.set (0.3);
    CHECK (! m.isGliding());
    CHECK_EQ (m.position(), 0.3);
}

static void pickup()
{
    Pickup p;
    // Not caught at first: hardware at 0.8, app at 0.2.
    CHECK_EQ (p.feed (0.8, 0.2), -1.0);
    CHECK_EQ (p.feed (0.6, 0.2), -1.0);
    // Within the window: caught.
    CHECK (p.feed (0.22, 0.2) >= 0.0);
    CHECK (p.isCaught());
    CHECK_EQ (p.feed (0.5, 0.22), 0.5);

    // After a glide it lets go; a fast move that jumps over the position also catches.
    p.release();
    CHECK_EQ (p.feed (0.1, 0.9), -1.0);
    CHECK_EQ (p.feed (0.5, 0.9), -1.0);
    CHECK_EQ (p.feed (1.0, 0.9), 1.0);
}

static void clockFollower()
{
    ClockFollower c;
    CHECK (! c.isPresent (0.0));
    const double tick = 60000.0 / (120.0 * 24.0);   // 120 BPM
    double t = 0.0;
    for (int i = 0; i < 48; ++i) { c.tick (t); t += tick; }
    CHECK (c.isPresent (t));
    CHECK (std::abs (c.bpm() - 120.0) < 0.01);
    CHECK (! c.isRunning (t));
    CHECK_EQ (c.nextBoundary (t, 4), t);   // not running: now

    // Start, then 1.5 beats of ticks.
    c.start (t);
    for (int i = 0; i < 37; ++i) { c.tick (t); t += tick; }   // ticks 0..36 sent, now just before tick 37
    CHECK (c.isRunning (t - tick * 0.5));
    const double now = t - tick;   // exactly at tick 36 = 1.5 beats
    const double nextBeat = c.nextBoundary (now, 1);
    CHECK (std::abs ((nextBeat - now) - 12.0 * tick) < 1.0);    // half a beat to beat 3
    const double nextBar = c.nextBoundary (now, 4);
    CHECK (std::abs ((nextBar - now) - 60.0 * tick) < 1.0);     // 2.5 beats to the next bar

    // Silence: clock gone.
    CHECK (! c.isPresent (t + 1000.0));
}

static void sender()
{
    std::vector<Param> params (3);
    params[0].number = 74; params[0].a = 0; params[0].b = 127;
    params[1].number = 71; params[1].a = 10; params[1].b = 10;   // does not move
    params[2].number = 91; params[2].a = 0; params[2].b = 100; params[2].from = 0.5f;

    Sender s;
    s.setParams (params, { 0, 0, 1 });
    std::vector<std::vector<uint8_t>> out;
    auto sink = [&] (int port, const uint8_t* b, int n) { out.push_back ({ (uint8_t) port, b[1], b[2], (uint8_t) n }); return true; };

    s.update (0.0, 0.0);
    CHECK_EQ (s.pending(), 3);       // nothing is known yet: everything goes out once
    CHECK_EQ (s.tick (0.0, sink), 3);
    CHECK_EQ (s.pending(), 0);

    // Only what changes is sent.
    out.clear();
    s.update (0.25, 1.0);
    CHECK_EQ (s.tick (1.0, sink), 1);
    CHECK_EQ ((int) out[0][1], 74);
    CHECK_EQ ((int) out[0][2], 32);

    // Editing the list keeps what was sent.
    params[0].name = "Filter";
    s.setParams (params, { 0, 0, 1 });
    s.update (0.25, 2.0);
    CHECK_EQ (s.pending(), 0);

    // DIN budget: 40 parameters on one port, a hard jump. Not all fit into one millisecond,
    // but all arrive within ~50 ms, each with its final value, and never above the cable rate.
    std::vector<Param> many (40);
    for (int i = 0; i < 40; ++i) { many[(size_t) i].number = i + 1; many[(size_t) i].a = 0; many[(size_t) i].b = 127; }
    Sender d;
    d.setParams (many, std::vector<int> (40, 0));
    d.update (0.0, 0.0);
    d.assumeSent();
    d.update (1.0, 0.0);
    out.clear();
    int total = 0, bytes = 0;
    double ms = 0.0;
    for (; ms <= 60.0 && d.pending() > 0; ms += 1.0) total += d.tick (ms, sink);
    for (auto& m : out) bytes += m[3];
    CHECK_EQ (total, 40);
    CHECK (ms < 50.0);
    CHECK (bytes <= (int) (Sender::dinBytesPerMs * (ms + Sender::burstMs)) + 3);
    for (auto& m : out) CHECK_EQ ((int) m[2], 127);

    // Fast port: everything at once.
    Sender f;
    f.setParams (many, std::vector<int> (40, 0));
    f.setPortSpeed (0, true);
    f.update (1.0, 0.0);
    CHECK_EQ (f.tick (0.0, sink), 40);

    // A busy output (sink says no) keeps the value pending.
    Sender busy;
    busy.setParams (params, { 0, 0, 1 });
    busy.update (1.0, 0.0);
    CHECK_EQ (busy.tick (0.0, [] (int, const uint8_t*, int) { return false; }), 0);
    CHECK_EQ (busy.pending(), 3);

    // Not connected (-1): never sent, never counted as pending.
    Sender nc;
    nc.setParams (params, { -1, -1, -1 });
    nc.update (1.0, 0.0);
    CHECK_EQ (nc.pending(), 0);
    CHECK_EQ (nc.tick (0.0, sink), 0);

    // Disabled parameter stays quiet.
    params[0].enabled = false;
    Sender off;
    off.setParams (params, { 0, 0, 1 });
    off.update (1.0, 0.0);
    CHECK_EQ (off.pending(), 2);

    // Resend all.
    s.resendAll();
    CHECK_EQ (s.pending(), 3);
}

int main()
{
    curves();
    values();
    encoding();
    names();
    portMatching();
    capture();
    motion();
    pickup();
    clockFollower();
    sender();
    std::printf ("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
