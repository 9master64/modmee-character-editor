# Modmee rebuild, first working section

This private build keeps the 0.36.4 plugin interface and file names. It replaces the first part of the editor behind those interfaces. It does not replace the whole editor, and it has not been tested in the game.

## Architecture

The game-independent C++20 headers live in `source/src/core`. The standalone test only needs a C++20 compiler and the standard library. Run it from the checkout with `clang++ -std=c++20 -Isource/src tests/core.cpp -o /tmp/modmee-core-test && /tmp/modmee-core-test`.

* `appearance.hpp` resolves single-occupant layers. Order matters inside one slot. A change of variant is significant even when the piece ID stays the same. Each host maps its own slot identifiers.
* `preview.hpp` holds the pre-preview snapshot, accepts menu events and returns the next action. Saving during a preview reads the committed snapshot for its owner. The host retains control of game calls and its draft.
* `delivery.hpp` freezes each submitted draft under an owner key. Native acceptance moves it into readback. Only a matching observation for the current key can confirm delivery. A pending observation leaves the request open. The host releases collections and decides which confirmed operations can persist.
* `wardrobe.hpp` defines symmetric category conflicts, including suits and layered garments. Physical slot and kit checks remain in the adapter. Stacked decorations can share a region.
* `profile.hpp` parses a complete saved row before replacing state. Invalid rows leave the supplied state alone. The host still owns whole-file I/O. A file interrupted during writing can still be incomplete.

## Integration

The wardrobe binds a ticket to an actor, character, body, load, generation and request sequence. A mutable UI cache cannot change the outfit against which a delivery is checked. Jason's look and restore paths use the same delivery protocol with the player or editor copy, load and visit. The companion uses the native dress event and per-handle state. Changes to a queued outfit, handle, active profile or dress event invalidate old work. A stale or timed-out companion collection loses its cache reference and waits for fresh evidence. There is no loop reapplying an old look.

The game still owns the final render. Confirmation means the requested layers are present in the reported inventory. It cannot establish morph weights, visible strands, tattoo projection, mesh clipping or purchase persistence. Some native records may normalize a state or omit a displayed layer. The stricter checks may reject those looks. Preserve any failing case and compare its requested, built and equipped rows before relaxing a rule.

## Reference checks

The following projects informed separate tests and decisions. No external executable or source tree is required at runtime.

* [Kerosene](https://github.com/ACDevkit/Kerosene/tree/ed2c0613067c97b11d9ae04e0d80580c20121819) supplies an offline comparison for categories, kit variations and named slots. Modmee's original catalogue shares ancestry with this project, so agreement is a compatibility check. Use `python tools/check_appearance_reference.py PATH_TO_KEROSENE`. This reads text and JSON only. We retain Modmee's fit policy and catalogue indices. Two formerly unnamed category 42 records migrate to tattoos while retaining previous selections.
* [Chomp](https://github.com/dhannyell/chomp/blob/3f60906c858a8ca0eed33a88ed75327efd563e2c/crates/chomp-vfs/src/characters.rs) distinguishes the outfit's shape and colour presets from the visible pieces. Modmee checks available shape and colour records separately. The historical face constant identifies the eyes slot.
* [SixNG](https://github.com/holdmysocks/SixNG/blob/9e3d3a557b955dde3de81055cb379f2f63e112c9/crates/sixng-core/src/pedlook.rs) describes multiple variations for a model. A model name alone cannot prove that the intended variation was delivered.
* [OpenSix](https://github.com/cyberpulse2077/OpenSix/releases) reports partial hairstyles in name-based assembly. The editor checks the parts recorded by its native kit probe. These are inventory items, a different level of data from strand geometry.
* [forge9](https://github.com/nineforge0/forge9/blob/4381033b41de3bcddb2ef2c267ceaa14a5ccf5e6/src/formats/wardrobe.rs) distinguishes a part from its texture bindings. Tests vary state under the same ID. No archive replacement or texture streaming changes are included.

## Validation and migration

Run `python -B tools/check_editor.py --all -j 5` with the project dependencies. The standalone suite runs with synthetic values and the baked adult table. When available, the separate local capture at `../deepdive-places/a/modmee_places.txt` also exercises complete outfits. Do not distribute that capture.

Before replacing the current build, check a disposable profile in game. Compare a successful NPC switch, rapid Basketball Casual selections, a second look, a failed transfer and a restart. For Lucia, compare initial companion appearance, haircut and dye changes, two tattoos on the same region, individual removal, shop cancellation, purchase and a reload. Check both the F5 copy and the played actor.

The remaining migration includes the native request and renderer adapters, face and body controls, importer and custom assets, menu and input dispatch, and whole-profile persistence. Keep the current implementation as a reference during each migration. Replay the same inputs through both, record intended differences, and compare the result in game before retiring the old path.
