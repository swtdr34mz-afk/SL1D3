#pragma once
// How the fader moves: by hand, by a timed glide (a pad), or by a hardware fader that has to
// "pick up" first. Plus the tempo of an incoming MIDI clock, to time glides in beats and bars.

#include <cstdint>

namespace swtd::sl1d3
{
    // The fader position, 0 (A) .. 1 (B), with an optional glide over time.
    class Motion
    {
    public:
        double position() const noexcept { return pos; }
        double target() const noexcept   { return gliding ? to : pos; }
        bool isGliding() const noexcept  { return gliding; }
        double progress() const noexcept { return gliding ? progressNow : 0.0; }

        void set (double x) noexcept;                                   // jump there, ends a glide
        void glideTo (double x, double durationMs, double nowMs) noexcept;   // 0 ms = jump
        void delayedGlide (double x, double durationMs, double startMs) noexcept; // starts later (quantised)
        bool isWaiting (double nowMs) const noexcept { return gliding && nowMs < startTime; }
        void tick (double nowMs) noexcept;

    private:
        double pos = 0.0, from = 0.0, to = 0.0;
        double startTime = 0.0, duration = 0.0, progressNow = 0.0;
        bool gliding = false;
    };

    // Soft takeover for a hardware fader: after a glide or a mouse move, the hardware fader is
    // somewhere else. It only takes over again once it reaches (or passes) the current position,
    // so the sound never jumps.
    class Pickup
    {
    public:
        static constexpr double catchWindow = 0.03;

        // Returns the new position, or -1 while not caught.
        double feed (double hardware, double current) noexcept;
        void release() noexcept { caught = false; }
        bool isCaught() const noexcept { return caught; }
        double hardwarePosition() const noexcept { return last; }   // -1 = not seen yet

    private:
        bool caught = false;
        double last = -1.0;
    };

    // Tempo from incoming MIDI clock (24 ticks per quarter note), bar position after Start.
    class ClockFollower
    {
    public:
        void tick (double nowMs) noexcept;
        void start (double nowMs) noexcept { running = true; ticks = -1; startedAt = nowMs; }   // the first tick after Start is the downbeat
        void cont() noexcept               { running = true; }
        void stop() noexcept               { running = false; }

        bool isPresent (double nowMs) const noexcept { return count >= 24 && nowMs - lastTick < 500.0; }
        bool isRunning (double nowMs) const noexcept { return running && isPresent (nowMs); }
        double bpm() const noexcept { return avg > 0.0 ? 60000.0 / (avg * 24.0) : 0.0; }

        // Time of the next beat (quantum = 1) or bar (quantum = 4) after nowMs, while running.
        // Returns nowMs when there is no running clock.
        double nextBoundary (double nowMs, int beatsPerQuantum) const noexcept;
        int64_t ticksSinceStart() const noexcept { return running ? (ticks < 0 ? 0 : ticks) : -1; }

    private:
        double lastTick = -1.0e9, avg = 0.0, startedAt = 0.0;
        int count = 0;
        int64_t ticks = 0;
        bool running = false;
    };
}
