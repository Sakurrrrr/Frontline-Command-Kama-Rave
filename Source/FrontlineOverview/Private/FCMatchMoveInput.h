#pragma once
// Shared keyboard interpretation for fictional board-game movement controls.
// A move can independently be a fast march, queued, or both.
namespace FCMatchMoveInput {
struct Intent { bool FastMarch, Append; };
inline constexpr Intent Resolve(bool Ctrl,bool Alt,bool Shift){return {Ctrl||Alt,Shift};}
}
