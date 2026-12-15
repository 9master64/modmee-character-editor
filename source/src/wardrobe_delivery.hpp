#pragma once

// One request replaces the *whole* outfit. Per-slot tickets would allow an old
// outfit to overwrite an unrelated edit. A ticket never owns a game resource.
namespace wardrobe {
struct Target {
    uintptr_t actor;
    uint32_t character, owner, load;
    bool npc, cross;
    bool operator==(const Target&) const = default;
    bool same_session(const Target& other) const {
        return character == other.character && owner == other.owner && load == other.load &&
               npc == other.npc && cross == other.cross;
    }
};
struct Ticket {
    Target target{};
    uint32_t revision{};
    uint64_t sequence{};
    bool operator==(const Ticket&) const = default;
};

class Delivery {
public:
    enum class Phase { Idle, Loading, AwaitingRead, Matched, Diverged, Failed };

    Ticket begin(Target target, uint32_t revision) {
        ticket = {target, revision, ++serial};
        phase = Phase::Loading;
        return ticket;
    }
    void reset() {
        phase = Phase::Idle;
        ticket = {};
    }
    bool belongs_to(Target target) const { return phase != Phase::Idle && target == ticket.target; }
    bool current(Ticket id, Target target, uint32_t revision) const {
        return phase == Phase::Loading && id == ticket && belongs_to(target) && ticket.revision == revision;
    }
    bool complete(Ticket id, bool accepted) {
        if (phase != Phase::Loading || id != ticket) return false;
        phase = accepted ? Phase::AwaitingRead : Phase::Failed;
        return true;
    }
    void observe(bool matches) {
        if (awaiting()) phase = matches ? Phase::Matched : Phase::Diverged;
    }
    bool awaiting() const { return phase == Phase::AwaitingRead; }
    Phase state() const { return phase; }
private:
    uint64_t serial = 0; // never reset when a copy leaves
    Ticket ticket{};
    Phase phase = Phase::Idle;
};
}
