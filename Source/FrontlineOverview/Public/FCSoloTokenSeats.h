#pragma once
// Solo-only game-board seat state. Coordinates here are in source-board units.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace FCSoloTokenSeats {
using Id = std::uint32_t;
enum class Kind { Other, Rider, Carrier };
enum class EventType { Seek, Boarded, Follow, Released, Cancelled };
struct Point { double X = 0, Y = 0; };
struct Token { Id Key; unsigned Side; Kind Type; Point Pos; Id Pending = 0, Parent = 0; };
struct Event { EventType Type; Id Subject, Carrier; Point Position; };
struct Events { std::vector<Event> Items; };

// Caller first validates the packed model id; the HQ token is never a carrier.
inline Kind Classify(unsigned packedModel, bool headquarters) {
    if (headquarters) return Kind::Other;
    const unsigned k = (packedModel % 24u) / 3u;
    return k == 1u ? Kind::Rider : (k == 5u ? Kind::Carrier : Kind::Other);
}
inline bool Finite(Point p) { return std::isfinite(p.X) && std::isfinite(p.Y); }
inline Point ReleaseAt(Point p) { return {p.X, p.Y + (p.Y > 900.0 ? -32.0 : 32.0)}; }

class State {
    // Insertion order intentionally equals original stable spawn order for competing riders.
    std::vector<Token> All;
    Token* Edit(Id key) {
        for (auto& t : All) if (t.Key == key) return &t;
        return nullptr;
    }
    const Token* Occupant(Id carrier) const {
        if (carrier != 0) for (const auto& t : All) if (t.Parent == carrier) return &t;
        return nullptr;
    }
    static bool Fit(const Token* p, const Token* c) {
        return p && c && p != c && p->Side == c->Side && p->Type == Kind::Rider &&
               c->Type == Kind::Carrier && p->Parent == 0;
    }
    static void Seat(Token& p, const Token& c, Events& out) {
        p.Parent = c.Key; p.Pending = 0; p.Pos = c.Pos;
        out.Items.push_back({EventType::Boarded, p.Key, c.Key, c.Pos});
    }
public:
    bool Add(Id key, unsigned side, Kind kind, Point p) {
        if (!key || side > 1 || !Finite(p) || Find(key)) return false;
        All.push_back({key, side, kind, p}); return true;
    }
    const Token* Find(Id key) const {
        for (const auto& t : All) if (t.Key == key) return &t;
        return nullptr;
    }
    bool OnBoard(Id key) const { const auto* t = Find(key); return t && !t->Parent; }
    Id SeatTakenBy(Id carrier) const { const auto* p = Occupant(carrier); return p ? p->Key : 0; }
    bool Sample(Id key, Point p) {
        auto* t = Edit(key); if (!t || t->Parent || !Finite(p)) return false;
        t->Pos = p; return true;
    }
    // A false command has no side effects; accepted distant commands reserve no seat.
    bool Request(unsigned actingSide, Id rider, Id carrier) {
        auto* p = Edit(rider); const auto* c = Find(carrier);
        if (!Fit(p, c) || p->Side != actingSide || Occupant(carrier)) return false;
        p->Pending = carrier; return true;
    }
    // Spawn-only: both board figures must have been registered in order; no purchase/money here.
    bool AttachAtSpawn(Id rider, Id carrier, Events& out) {
        auto* p = Edit(rider); const auto* c = Find(carrier);
        if (!Fit(p, c) || Occupant(carrier) || p->Pending) return false;
        Seat(*p, *c, out); return true;
    }
    bool Cancel(unsigned side, Id rider) {
        auto* p = Edit(rider);
        if (!p || p->Side != side || !p->Pending || p->Parent) return false;
        p->Pending = 0; return true;
    }
    // Sample all free figure positions first. Seek is an intent, not a second movement simulation.
    void Step(Events& out) {
        for (auto& p : All) {
            if (!p.Pending) continue;
            const auto* c = Find(p.Pending);
            if (!Fit(&p,c) || Occupant(p.Pending)) {
                out.Items.push_back({EventType::Cancelled,p.Key,p.Pending,p.Pos}); p.Pending=0; continue;
            }
            if (std::hypot(p.Pos.X-c->Pos.X,p.Pos.Y-c->Pos.Y) < 24.0) Seat(p,*c,out);
            else out.Items.push_back({EventType::Seek,p.Key,c->Key,c->Pos});
        }
        for (auto& p : All) if (p.Parent) {
            const auto* c=Find(p.Parent);
            if (c && (p.Pos.X != c->Pos.X || p.Pos.Y != c->Pos.Y)) {
                p.Pos=c->Pos; out.Items.push_back({EventType::Follow,p.Key,c->Key,p.Pos});
            }
        }
    }
    bool UnloadTo(unsigned side, Id carrier, Point checked, Events& out) {
        const auto* c=Find(carrier);
        if (!c || c->Side!=side || c->Type!=Kind::Carrier || !Finite(checked)) return false;
        auto* p=Edit(SeatTakenBy(carrier)); if (!p) return false;
        p->Parent=0; p->Pending=0; p->Pos=checked;
        out.Items.push_back({EventType::Released,p->Key,carrier,p->Pos}); return true;
    }
    bool Unload(unsigned side, Id carrier, Events& out) {
        const auto* c=Find(carrier);
        return c && UnloadTo(side,carrier,ReleaseAt(c->Pos),out);
    }
    bool Remove(Id key, Events& out) {
        const auto* t=Find(key); if (!t) return false;
        if (t->Type == Kind::Carrier) Unload(t->Side,key,out);
        for (auto& p : All) if (p.Pending == key) {
            out.Items.push_back({EventType::Cancelled,p.Key,key,p.Pos}); p.Pending=0;
        }
        All.erase(std::remove_if(All.begin(),All.end(),[key](const Token& v){return v.Key==key;}),All.end());
        return true;
    }
    void Reset() { All.clear(); }
};
} // namespace FCSoloTokenSeats
