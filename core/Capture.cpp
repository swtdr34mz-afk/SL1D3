#include "Capture.h"

#include <algorithm>

namespace swtd::sl1d3
{
    bool Capture::isCapturable (int cc) noexcept
    {
        if (cc < 0 || cc > 119) return false;              // 120..127: channel mode messages
        if (cc == 0 || cc == 32) return false;             // bank select
        if (cc == 6 || cc == 38) return false;             // data entry (part of NRPN/RPN)
        if (cc >= 96 && cc <= 101) return false;           // data inc/dec, (N)RPN numbers
        if (cc == 64 || cc == 66 || cc == 67) return false; // sustain, sostenuto, soft pedal
        return true;
    }

    void Capture::note (const std::string& port, int channel, Kind kind, int number, int value)
    {
        Key k { port, channel, (int) kind, number };
        auto it = touched.find (k);
        if (it == touched.end())
        {
            Entry e;
            e.t = { port, channel, kind, number, value, value, 1 };
            e.order = order++;
            touched.emplace (k, e);
            return;
        }
        it->second.t.last = value;
        ++it->second.t.count;
    }

    void Capture::feed (const std::string& port, const uint8_t* b, int size)
    {
        if (! active || size < 3 || (b[0] & 0xF0) != 0xB0) return;
        const int ch = (b[0] & 0x0F) + 1, cc = b[1] & 0x7F, v = b[2] & 0x7F;
        auto& st = nrpn[{ port, ch }];

        switch (cc)
        {
            case 99: st.msb = v; st.isNrpn = true; st.valueMsb = -1; return;
            case 98: st.lsb = v; st.isNrpn = true; st.valueMsb = -1; return;
            case 101: case 100: st.isNrpn = false; st.valueMsb = -1; return;   // RPN: not ours
            case 6:
                if (st.isNrpn && st.msb >= 0 && st.lsb >= 0)
                {
                    st.valueMsb = v;
                    note (port, ch, Kind::nrpn, (st.msb << 7) | st.lsb, v << 7);
                }
                return;
            case 38:
                if (st.isNrpn && st.msb >= 0 && st.lsb >= 0 && st.valueMsb >= 0)
                    note (port, ch, Kind::nrpn, (st.msb << 7) | st.lsb, (st.valueMsb << 7) | v);
                return;
            default: break;
        }

        if (isCapturable (cc)) note (port, ch, Kind::cc, cc, v);
    }

    std::vector<Capture::Touched> Capture::result() const
    {
        std::vector<const Entry*> list;
        for (auto& [k, e] : touched) list.push_back (&e);
        std::sort (list.begin(), list.end(), [] (auto* x, auto* y) { return x->order < y->order; });
        std::vector<Touched> out;
        for (auto* e : list) out.push_back (e->t);
        return out;
    }

    int Capture::apply (std::vector<Param>& params, size_t maxParams)
    {
        int added = 0;
        for (const auto& t : result())
        {
            auto it = std::find_if (params.begin(), params.end(), [&] (const Param& p)
            {
                return p.port == t.port && p.channel == t.channel && p.kind == t.kind && p.number == t.number;
            });

            if (it != params.end())
            {
                (side == Side::a ? it->a : it->b) = t.last;
                continue;
            }
            if (params.size() >= maxParams) continue;

            Param p;
            p.port = t.port;
            p.channel = t.channel;
            p.kind = t.kind;
            p.number = t.number;
            p.a = side == Side::a ? t.last : t.first;
            p.b = side == Side::b ? t.last : t.first;
            params.push_back (p);
            ++added;
        }
        active = false;
        touched.clear();
        nrpn.clear();
        return added;
    }
}
