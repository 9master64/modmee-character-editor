// Cosmetics travel separately from donor identity and native clothing.
// All inputs are snapshots. Never learn a purchase from a mirror or timer.
#include "core/document.hpp"
namespace lucia_style {
using Row = std::vector<Item>;
constexpr int cut=31, dye=32, ink=38;
bool known(Item i, int k)
{
    const auto* p=wd_piece_of_item(i.h);
    return i.h && p && p->cat==k && wd_kind_of(i.h)==k && wd_usable(*p) &&
           !std::binary_search(std::begin(zt::CHILD_ITEMS),std::end(zt::CHILD_ITEMS),i.h) && !story_body::essential(story_body::place(i.h));
}
Item single(const Row& row, int k)
{
    Item found{};
    for (auto i:row) {
        if (wd_kind_of(i.h)!=k) continue;
        if (!known(i,k) || (found.h && found!=i)) return {};
        found=i;
    }
    return found;
}
void put(Row& row, Item i, int k)
{
    if (!known(i,k)) return;
    std::erase_if(row,[&](Item old) {
        if (old.h==i.h) return true;
        // Tattoos can share a projection region. Remove only an exact ID
        // above, or an explicitly removed tattoo in the saved profile.
        return k!=ink && wd_kind_of(old.h)==k && !story_body::essential(story_body::place(old.h));
    });
    row.push_back(i);
}
struct Baseline {
    uintptr_t actor=0;
    uint32_t load=0;
    Row initial;
    void observe(uintptr_t p,uint32_t generation,const Row& row) {
        if (p && (actor!=p || load!=generation)) *this={p,generation,row};
    }
    Row preview(uintptr_t p,uint32_t generation,const Row& incoming,Row selected,const WearSet& saved) const {
        if (!p || p!=actor || load!=generation || selected.empty()) return selected;
        auto novel=[&](Item i,int k) {
            if (!i.h || std::find(initial.begin(),initial.end(),i)!=initial.end()) return false;
            const auto b=saved.base.find(k);
            return b==saved.base.end() || std::find(b->second.begin(),b->second.end(),i)==b->second.end();
        };
        for (int k:{cut,dye}) {
            const Item i=single(incoming,k);
            if (novel(i,k)) put(selected,i,k);
        }
        for (auto i:incoming)
            if (known(i,ink) && novel(i,ink) && !wd_item_in(saved.tattoo_off,i.h))
                put(selected,i,ink);
        return selected;
    }
};
// Read only the native cosmetics rows. No alternate-body, face, previous
// wardrobe, clothing, or in-progress editor state is shared with a companion.
struct Profile {
    WearSet picks;
    bool removals_hold(const Row& shown) const {
        if (!picks.has(ink)) return true;
        const bool clear=picks.kinds.at(ink).empty() && !picks.partial(ink);
        return std::none_of(shown.begin(),shown.end(),[&](Item i) {
            return wd_item_in(picks.tattoo_off,i.h) || (clear && known(i,ink));
        });
    }
    void read(FILE* file) {
        modmee::Document document;
        document.read_stream(file,WD_N);
        read(document);
    }
    void read(const modmee::Document& document) {
        picks={};
        for (const auto& row:document.lines) {
            const char* line=row.c_str();
            if (!row.starts_with("wear 31 ") && !row.starts_with("wear 32 ") &&
                !row.starts_with("wear 38 ") && row!="wear 38" &&
                !row.starts_with("wear 42 ") && !row.starts_with("wearoff 38 ")) continue;
            wd_read_line(line,picks);
            picks.kinds.erase(42); // ignore unrelated legacy rows
        }
    }
    Row companion(Row selected,const Row& native) const {
        for (int k:{cut,dye}) {
            if (picks.has(k)) {
                const auto& v=picks.kinds.at(k);
                if (v.size()==1) put(selected,v.front(),k);
            } else {
                const auto i=single(native,k);
                if (i.h) put(selected,i,k);
            }
        }
        if (picks.has(ink)) {
            const auto& chosen=picks.kinds.at(ink);
            const bool none=chosen.empty() && !picks.partial(ink);
            std::erase_if(selected,[&](Item i) {
                return known(i,ink) && (none || wd_item_in(picks.tattoo_off,i.h));
            });
            if (none) return selected;
        }
        for (auto i:native)
            if (known(i,ink) && !wd_item_in(picks.tattoo_off,i.h)) put(selected,i,ink);
        if (picks.has(ink)) for (auto i:picks.kinds.at(ink)) put(selected,i,ink);
        return selected;
    }
};
} // namespace lucia_style
