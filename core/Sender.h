#pragma once
// Sends the parameter values without choking a MIDI cable.
//
// A 5-pin DIN cable carries about 1000 control changes per second. Twenty parameters on one
// synth, moved by a fast fader, would queue up and arrive late. So every output port gets a
// byte budget per millisecond; each tick sends the newest value of the parameters that changed
// (oldest change first) as long as the budget allows. In-between values that never had a chance
// to go out are skipped, the last one always arrives.

#include "Morph.h"

#include <functional>
#include <vector>

namespace swtd::sl1d3
{
    class Sender
    {
    public:
        // Returns false if the message could not be sent right now (try again next tick).
        using Sink = std::function<bool (int port, const uint8_t* bytes, int size)>;

        static constexpr double dinBytesPerMs  = 2.8;    // 90 % of 31250 baud
        static constexpr double fastBytesPerMs = 40.0;   // USB devices
        static constexpr double burstMs = 6.0;            // how much budget may pile up

        struct Slot
        {
            Param param;
            int port = -1;          // output port index, -1 = not connected
            int target = -1;        // value it should have now
            int sent = -1;          // last value sent, -1 = unknown
            double changedAt = 0.0;
        };

        // New set of parameters. Parameters that address the same thing as before keep their
        // last sent value, so editing the list does not resend everything.
        void setParams (const std::vector<Param>& params, const std::vector<int>& portIndex);
        void setPortSpeed (int port, bool fast);
        void setPortCount (int n);

        // Compute targets for fader position x.
        void update (double x, double nowMs);

        // Treat the current targets as already sent (switching to another morph: the devices
        // are where the last one left them).
        void assumeSent();
        // Forget what was sent: everything goes out again.
        void resendAll();

        // Send what is due. Returns the number of messages sent.
        int tick (double nowMs, const Sink& sink);

        const std::vector<Slot>& slots() const { return list; }
        int pending() const;

    private:
        struct PortState { double budget = 0.0, lastMs = -1.0, rate = dinBytesPerMs; };
        std::vector<Slot> list;
        std::vector<PortState> ports;
        std::vector<Slot*> due;   // kept between ticks: no allocation while running
    };
}
