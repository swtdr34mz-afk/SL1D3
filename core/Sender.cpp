#include "Sender.h"

#include <algorithm>

namespace swtd::sl1d3
{
    void Sender::setPortCount (int n)
    {
        if (n < 0) n = 0;
        ports.resize ((size_t) n);
    }

    void Sender::setPortSpeed (int port, bool fast)
    {
        if (port < 0) return;
        if ((size_t) port >= ports.size()) ports.resize ((size_t) port + 1);
        ports[(size_t) port].rate = fast ? fastBytesPerMs : dinBytesPerMs;
    }

    void Sender::setParams (const std::vector<Param>& params, const std::vector<int>& portIndex)
    {
        std::vector<Slot> next;
        next.reserve (params.size());
        for (size_t i = 0; i < params.size(); ++i)
        {
            Slot s;
            s.param = params[i];
            s.port = i < portIndex.size() ? portIndex[i] : -1;
            for (auto& old : list)
                if (old.param.sameTarget (s.param) && old.port == s.port)
                {
                    s.sent = old.sent;
                    s.target = old.target;
                    s.changedAt = old.changedAt;
                    break;
                }
            next.push_back (s);
            if (s.port >= 0 && (size_t) s.port >= ports.size()) ports.resize ((size_t) s.port + 1);
        }
        list = std::move (next);
    }

    void Sender::update (double x, double nowMs)
    {
        for (auto& s : list)
        {
            const int v = s.param.enabled ? valueAt (s.param, x) : s.target;
            if (v != s.target)
            {
                if (s.target == s.sent || s.sent < 0 || s.target < 0) s.changedAt = nowMs;   // newly pending
                s.target = v;
            }
        }
    }

    void Sender::assumeSent()
    {
        for (auto& s : list) s.sent = s.target;
    }

    void Sender::resendAll()
    {
        for (auto& s : list) s.sent = -1;
    }

    int Sender::pending() const
    {
        int n = 0;
        for (auto& s : list) n += (s.port >= 0 && s.target >= 0 && s.target != s.sent && s.param.enabled) ? 1 : 0;
        return n;
    }

    int Sender::tick (double nowMs, const Sink& sink)
    {
        for (auto& p : ports)
        {
            if (p.lastMs < 0.0) p.budget = p.rate * burstMs;
            else p.budget = std::min (p.rate * burstMs, p.budget + (nowMs - p.lastMs) * p.rate);
            p.lastMs = nowMs;
        }

        // Due parameters, oldest change first.
        due.clear();
        for (auto& s : list)
            if (s.port >= 0 && s.param.enabled && s.target >= 0 && s.target != s.sent)
                due.push_back (&s);
        std::stable_sort (due.begin(), due.end(), [] (const Slot* a, const Slot* b) { return a->changedAt < b->changedAt; });

        int sent = 0;
        uint8_t bytes[12];
        for (auto* s : due)
        {
            auto& p = ports[(size_t) s->port];
            const int n = encode (s->param, s->target, bytes);
            if (p.budget < (double) n) continue;
            if (! sink (s->port, bytes, n)) continue;
            p.budget -= (double) n;
            s->sent = s->target;
            ++sent;
        }
        return sent;
    }
}
