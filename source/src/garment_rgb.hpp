#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>

namespace clothing_rgb
{
struct Parameter
{
    uint32_t key, value;
    uint8_t layer, part;
    uint16_t reserved;
    bool operator==(const Parameter &) const = default;
};
static_assert(sizeof(Parameter) == 12);
constexpr uint32_t tile = 0xf574261b;
inline bool usable(const Parameter &p)
{
    return p.key == tile && (p.value >> 24) && (p.layer <= 3 || p.layer == 255) && (p.part < 8 || p.part == 255);
}
inline uint32_t unpack(uint32_t v)
{
    return ((v & 255) << 16) | (v & 0xff00) | ((v >> 16) & 255);
}
struct Garment
{
    uintptr_t actor{}, handler{}, appearance{}, list{}, render{}, piece{}, textureList{}, preset{}, table{}, colours{};
    uint32_t slot{}, size{}, item{}, place{}, flags{};
    uint8_t wear{}, blend{};
    bool operator==(const Garment &) const = default;
};
struct Snapshot
{
    Garment g;
    uint32_t offset{};
    std::vector<Parameter> params;
    bool operator==(const Snapshot &) const = default;
};
struct Preview
{
    Snapshot base;
    uint32_t offset{}, rgb{};
    bool matches(const Snapshot &s) const { return base.g == s.g && base.params == s.params && offset == s.offset; }
};
// A session entry belongs to a story actor and exactly one combination of
// equipped item, clothing slot and original colours. It cannot follow the list index.
struct Choice
{
    uint32_t who;
    Snapshot source;
    uint32_t rgb;
    bool restore;
    Snapshot world;
    Snapshot doll;
    // Retain the last confirmed world state even while editing another colour.
    // Recolour followed by Restore in one visit must still undo the earlier dye.
    bool pending = true;
    // Avoid fighting rapid, repeated outfit changes. A later F5 visit must still work.
    int retries = 0;
    double since = -1;
    bool allow(double now)
    {
        if (since < 0 || now < since || now - since >= 5)
        {
            since = now;
            retries = 0;
        }
        return retries < 4;
    }
};
inline bool sameDesign(const Snapshot &a, const Snapshot &b)
{
    // The editor and world can stream different meshes and material tables for
    // the same item. Their pointers are checked locally before each request.
    return a.g.item && a.g.item != 0xffffffffu && a.g.item == b.g.item && a.g.place == b.g.place &&
           a.g.flags == b.g.flags && a.params == b.params;
}

// The copy and the player can have different slot numbers. Never guess when
// two pieces share the same model and preset.
inline const Snapshot *uniqueMatch(const std::vector<Snapshot> &all, const Snapshot &design)
{
    const Snapshot *result = nullptr;
    for (auto &item : all)
        if (sameDesign(item, design))
        {
            if (result)
                return nullptr;
            result = &item;
        }
    return result;
}
// Only the request argument and its colour array are copied. Never edit the
// original preset, its texture references or a shared renderer allocation.
struct Copy
{
    alignas(16) std::array<uint8_t, 0x1d8> preset{};
    alignas(16) std::array<uint8_t, 0x100> table{};
    std::vector<Parameter> params;
    Copy() = default;
    Copy(const Copy &) = delete;
    Copy &operator=(const Copy &) = delete;
    template <class Read> bool prepare(const Snapshot &s, uint32_t rgb, Read read)
    {
        if (rgb > 0xffffff || !s.g.size || s.g.size > 512 || s.params.size() != s.g.size ||
            !read(s.g.preset, preset.data(), preset.size()) || !read(s.g.table, table.data(), table.size()))
            return false;
        auto same = [](const void *a, auto v) { return !memcmp(a, &v, sizeof v); };
        if (!same(preset.data() + 8, s.g.table) || !same(table.data() + 0x7c, s.g.size) ||
            !same(table.data() + 0x80, s.g.colours) || !same(table.data() + 4, s.g.flags))
            return false;
        params = s.params;
        bool found = false;
        for (auto &p : params)
            if (usable(p))
            {
                p.value = (p.value & 0xff000000) | unpack(rgb);
                found = true;
            }
        if (!found)
            return false;
        auto p = table.data();
        auto q = params.data();
        memcpy(preset.data() + 8, &p, sizeof p);
        memcpy(table.data() + 0x80, &q, sizeof q);
        return true;
    }
};
} // namespace clothing_rgb
