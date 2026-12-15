// Native outfit queue for the main Lucia look path. The handle identifies
// the game object. The key distinguishes visits and edits on that object.
struct LookBackend1021 {
    struct Key {
        uintptr_t actor;
        uint32_t who, load, wardrobe;
        uint64_t model, head;
        double visit, selection;
        bool copy, cross, enabled;
        bool operator==(const Key&) const = default;
    };
    using Row=std::vector<Item>;
    modmee::Delivery<Key,Row> delivery;
    Key current() const;
    bool begin(uint32_t c,const Row& wanted) {
        const auto key=current();
        if (!key.actor || wanted.empty() || !internal_request(c)) return false;
        delivery.begin(key,wanted);
        return true;
    }
    enum class Decision { Wait, Discard, Apply };
    Decision poll(bool sameHandle,double elapsed,bool loaded) const {
        if (!sameHandle || !delivery.loading() || !(current()==delivery.key()) ||
            elapsed<0 || elapsed>30.0) return Decision::Discard;
        return loaded ? Decision::Apply : Decision::Wait;
    }
    // No inventory evidence from a different selection can settle this one.
    bool confirmed(const Row& intended,const Row& worn) {
        if (intended.empty() || worn.empty() || story_body::LookProof::from(intended).mismatch(worn))
            return false;
        const auto key=current();
        if (delivery.awaiting() && key==delivery.key())
            return delivery.observe(key,modmee::readback(!story_body::LookProof::from(delivery.expected()).mismatch(worn),false));
        return !delivery.loading() || !(key==delivery.key());
    }
    bool apply(vise::NativeHandle ped, uint32_t collection, const std::pair<uint64_t,uint64_t>& request) {
        const auto key=current();
        if (!delivery.loading() || !(key==delivery.key())) return false;
        bool complete=false;
        const auto built=coll_items(collection,&complete);
        const bool valid=complete && !built.empty() && wd_preview_complete(delivery.expected(),built) &&
                         story_collection_ok(ped,collection) && key==current();
        const bool ok=valid && apply_request(ped,request);
        delivery.accept(key,ok);
        return ok;
    }
} g_look_backend;
