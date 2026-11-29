#include "Motion.h"

#include <algorithm>
#include <cmath>

namespace swtd::sl1d3
{
    void Motion::set (double x) noexcept
    {
        pos = std::clamp (x, 0.0, 1.0);
        gliding = false;
    }

    void Motion::glideTo (double x, double durationMs, double nowMs) noexcept
    {
        delayedGlide (x, durationMs, nowMs);
        tick (nowMs);
    }

    void Motion::delayedGlide (double x, double durationMs, double startMs) noexcept
    {
        // A cut (0 ms) is a glide too, so a quantised cut still waits for its start time.
        x = std::clamp (x, 0.0, 1.0);
        from = pos;
        to = x;
        startTime = startMs;
        duration = durationMs <= 0.5 ? 0.0 : durationMs;
        progressNow = 0.0;
        gliding = true;
    }

    void Motion::tick (double nowMs) noexcept
    {
        if (! gliding || nowMs < startTime) return;
        const double t = duration <= 0.0 ? 1.0 : std::clamp ((nowMs - startTime) / duration, 0.0, 1.0);
        progressNow = t;
        pos = from + (to - from) * t;
        if (t >= 1.0) { pos = to; gliding = false; }
    }

    double Pickup::feed (double hw, double current) noexcept
    {
        hw = std::clamp (hw, 0.0, 1.0);
        const double prev = last;
        last = hw;
        if (caught) return hw;

        const bool close = std::abs (hw - current) <= catchWindow;
        const bool crossed = prev >= 0.0 && ((prev - current) * (hw - current) <= 0.0);
        if (close || crossed) { caught = true; return hw; }
        return -1.0;
    }

    void ClockFollower::tick (double nowMs) noexcept
    {
        const double dt = nowMs - lastTick;
        lastTick = nowMs;
        if (running) ++ticks;
        if (dt <= 0.0 || dt > 250.0) { count = 0; avg = 0.0; return; }   // gap: start measuring again
        // Smooth over about one beat; first values settle quickly.
        const double k = count < 24 ? 1.0 / (count + 1) : 1.0 / 24.0;
        avg = avg <= 0.0 ? dt : avg + (dt - avg) * k;
        if (count < 1000000) ++count;
    }

    double ClockFollower::nextBoundary (double nowMs, int beatsPerQuantum) const noexcept
    {
        if (! isRunning (nowMs) || avg <= 0.0 || beatsPerQuantum <= 0) return nowMs;
        const int64_t q = 24 * (int64_t) beatsPerQuantum;
        // Ticks counted so far are the clock's position; time per tick is avg.
        const double tickPos = (double) ticks + std::clamp ((nowMs - lastTick) / avg, 0.0, 1.0);
        const double nextTickIndex = std::ceil (tickPos / (double) q - 1.0e-6) * (double) q;
        // When we are within 1/8 of a beat after a boundary, it still counts as "on it".
        if (tickPos - std::floor (tickPos / (double) q) * (double) q < 3.0) return nowMs;
        return nowMs + (nextTickIndex - tickPos) * avg;
    }
}
