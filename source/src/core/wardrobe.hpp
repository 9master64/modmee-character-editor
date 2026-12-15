#pragma once
namespace modmee::wardrobe {
using Mask=unsigned long long;
constexpr Mask bit(int k) { return k>=0 && k<64 ? Mask{1}<<k : 0; }
constexpr Mask suits=bit(7)|bit(8)|bit(9)|bit(29);
constexpr Mask shirts=bit(0)|bit(1), sweaters=bit(2)|bit(3);
constexpr Mask tops=shirts|sweaters|bit(4)|bit(5)|bit(6);
constexpr Mask bottoms=bit(10)|bit(11)|bit(12)|bit(13)|bit(14);
constexpr Mask stacks=bit(22)|bit(23)|bit(24)|bit(25)|bit(36)|bit(37)|bit(38)|bit(39);
// Each row defines a symmetric conflict between two groups. A separate
// physical-slot check handles collisions specific to an individual kit.
struct Conflict { Mask first,second; };
constexpr Conflict conflicts[]={
    {suits,suits|tops|bottoms}, {bottoms,bottoms}, {shirts,shirts},
    {sweaters,sweaters}, {bit(6),shirts|sweaters}
};
constexpr Mask blocked(int kind) {
    const Mask selected=bit(kind);
    Mask result=0;
    for (auto rule:conflicts) {
        if (selected&rule.first) result|=rule.second;
        if (selected&rule.second) result|=rule.first;
    }
    return result&~selected;
}
constexpr bool stack(int k) { return (bit(k)&stacks)!=0; }
}
