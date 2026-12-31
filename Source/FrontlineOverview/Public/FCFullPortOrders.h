#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>

namespace FCFullPortOrder
{
struct Point { double X = 0.0, Y = 0.0; };
struct Bounds { Point Min{-19000.0, -19000.0}, Max{19000.0, 19000.0}; };
enum class Pattern { Grid, Row, Column };
enum class Pace { Move, March };
struct Waypoint { Point Pos; Pace Travel = Pace::Move; bool IsCommandEnd = true; bool IsTrafficVia = false; };
struct ScreenItem { unsigned Id = 0; Point Pos; };
struct Queue
{
    static constexpr std::size_t Capacity = 8;
    // Eight player-issued commands as before; Shilna may expand one command into more internal segments.
    static constexpr std::size_t RoutedCapacity = 64;
    std::array<Waypoint, RoutedCapacity> Items{};
    std::size_t Count = 0;
    // Additional complete orders, only when a verified vehicle itinerary
    // overflows the active window. Copies used by sweeps share immutable plans.
    // The host still sends the final destination, never the internal geometry.
    std::shared_ptr<const Queue> Following{};
    void Clear() { Count = 0; Following.reset(); }
    const Waypoint& Destination() const
    {
        const Queue* Part = this;
        while (Part->Following) Part = Part->Following.get();
        return Part->Items[Part->Count - 1];
    }
    std::size_t Commands() const
    {
        std::size_t N = 0;
        for (auto Part = this; Part; Part = Part->Following.get())
            for (std::size_t I=0; I<std::min(Part->Count,Part->Items.size()); ++I)
                if (Part->Items[I].IsCommandEnd) ++N;
        return N;
    }
    void Pop()
    {
        if (!Count) return;
        for (std::size_t I = 1; I < Count; ++I) Items[I - 1] = Items[I];
        --Count;
    }
};
inline bool Finite(Point P) { return std::isfinite(P.X) && std::isfinite(P.Y); }
inline bool Valid(Bounds B) { return Finite(B.Min) && Finite(B.Max) && B.Min.X < B.Max.X && B.Min.Y < B.Max.Y; }
inline Point Add(Point A, Point B) { return {A.X + B.X, A.Y + B.Y}; }
inline Point Sub(Point A, Point B) { return {A.X - B.X, A.Y - B.Y}; }
inline Point Scale(Point A, double S) { return {A.X * S, A.Y * S}; }
inline double Length(Point A) { return std::hypot(A.X, A.Y); }
inline bool InRect(Point P, Point A, Point B)
{
    return Finite(P) && Finite(A) && Finite(B) &&
        P.X >= std::min(A.X, B.X) && P.X <= std::max(A.X, B.X) &&
        P.Y >= std::min(A.Y, B.Y) && P.Y <= std::max(A.Y, B.Y);
}
inline bool Fits(Point P, Bounds B) { return Valid(B) && InRect(P, B.Min, B.Max); }
inline bool IsDrag(Point A, Point B) { return Finite(A) && Finite(B) && Length(Sub(A, B)) >= 7.0; }
inline unsigned Pick(const ScreenItem* Items, std::size_t N, Point Cursor, double Radius)
{
    if (!Items || !Finite(Cursor) || !(Radius >= 0.0) || !std::isfinite(Radius)) return 0;
    unsigned Id = 0;
    double Best = Radius;
    for (std::size_t I = 0; I < N; ++I)
    {
        if (!Items[I].Id || !Finite(Items[I].Pos)) continue;
        const double Distance = Length(Sub(Cursor, Items[I].Pos));
        if (Distance < Best || (Distance == Best && (!Id || Items[I].Id < Id)))
        {
            Best = Distance;
            Id = Items[I].Id;
        }
    }
    return Id;
}
inline std::size_t Columns(std::size_t N, Pattern P)
{
    if (!N || P == Pattern::Column) return 1;
    if (P == Pattern::Row) return N;
    return static_cast<std::size_t>(std::ceil(std::sqrt(static_cast<double>(N))));
}
inline Point Target(std::size_t I, std::size_t N, Point Center, Bounds Area, Pattern P, double Spacing)
{
    if (!N || I >= N || !Finite(Center) || !Valid(Area) || !std::isfinite(Spacing)) return Center;
    const std::size_t C = Columns(N, P), R = (N + C - 1) / C;
    const std::size_t Row = I / C, InRow = std::min(C, N - Row * C);
    const double XSlots = static_cast<double>(C - 1), YSlots = static_cast<double>(R - 1);
    double Gap = std::max(0.0, Spacing);
    if (XSlots > 0.0) Gap = std::min(Gap, (Area.Max.X - Area.Min.X) / XSlots);
    if (YSlots > 0.0) Gap = std::min(Gap, (Area.Max.Y - Area.Min.Y) / YSlots);
    const double HalfX = XSlots * Gap * 0.5, HalfY = YSlots * Gap * 0.5;
    const double CenterX = std::clamp(Center.X, Area.Min.X + HalfX, std::max(Area.Min.X + HalfX, Area.Max.X - HalfX));
    const double CenterY = std::clamp(Center.Y, Area.Min.Y + HalfY, std::max(Area.Min.Y + HalfY, Area.Max.Y - HalfY));
    return {std::clamp(CenterX + (static_cast<double>(I % C) - static_cast<double>(InRow - 1) * 0.5) * Gap, Area.Min.X, Area.Max.X),
            std::clamp(CenterY + (static_cast<double>(Row) - YSlots * 0.5) * Gap, Area.Min.Y, Area.Max.Y)};
}
inline bool Issue(Queue& Q, Point P, Pace Travel, bool Append, Bounds Area)
{
    if (!Fits(P, Area)) return false;
    if (Append && Q.Count && Length(Sub(Q.Items[Q.Count - 1].Pos, P)) <= 0.1 &&
        Q.Items[Q.Count - 1].Travel == Travel) return true;
    if (Append && Q.Count >= Queue::Capacity) return false;
    if (!Append) Q.Clear();
    Q.Items[Q.Count++] = {P, Travel};
    return true;
}
inline Point Advance(Queue& Q, Point P, double Seconds, double BaseSpeed)
{
    if (!Finite(P) || !(Seconds > 0.0) || !std::isfinite(Seconds) || !(BaseSpeed > 0.0) || !std::isfinite(BaseSpeed)) return P;
    double Time = Seconds;
    while (Q.Count && Time > 0.0)
    {
        const Waypoint Next = Q.Items[0];
        const Point Delta = Sub(Next.Pos, P);
        const double Distance = Length(Delta);
        const double Speed = BaseSpeed * (Next.Travel == Pace::March ? 1.35 : 1.0);
        if (Distance <= Speed * Time + 1.e-8)
        {
            P = Next.Pos;
            Time -= Distance / Speed;
            Q.Pop();
        }
        else
        {
            P = Add(P, Scale(Delta, Speed * Time / Distance));
            Time = 0.0;
        }
    }
    return P;
}
}

