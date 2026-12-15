# Modmee private rebuild, second integration

This candidate extends the private 43e4c4f branch. The 0.36.4 binary interface and file names remain in place. The review archive contains the changes, offline results and Windows checks. No public release or in-game validation is implied.

## Changes in this build

* **Saving**. The editor stages and validates a complete profile before applying a saved slot or changing Undo. It checks flush, close, re-read and replacement before advancing a saved revision. Each destination gets its own temporary file. After a failed replacement the script keeps a verified snapshot for that path and retries when the character is active. Unreadable live profiles pause autosave. Slots remain available for saving to a different file.
* **Menu and controller**. A value-only event in `core/menu.hpp` records the actor session, tab, action, argument, row kind and relevant preview or material identity. Rebuilding the menu can invalidate a queued slider, button, delete or colour event. A held controller reset checks the same binding. Closing and releasing Compare remain available.
* **Faces and presentation**. A donor face needs the last equipped variant of each requested head, eye and optional teeth slot. A loading row cannot authorize Keep. Keep checks the live inventory again. Slider-only choices remain local. The 1.0.2.1 adapter checks a head's attachment on both sides of a read. Renderer retry tracks the full actor, character, copy, load and visit.
* **Bodies and full looks**. The body picker freezes its requested list separately from the mutable collection. A rollback starts a separate delivery. Copy Everything defers character saves during selection and restores the body, skin zones and walk it changed on cancellation if those values still belong to the draft. Jason invalidates a pending collection on wardrobe edits. Lucia's queued path checks request acceptance, ownership, expiry and the built collection. The late reselect fallback checks explicit non-default garment variants. Empty and truncated collections cannot authorize a wardrobe write.
* **Importer**. Python checks the manifest, all three mesh hashes, slot kit, five texture keys, bank length and CRC before publishing or selecting. Installation reserves the slot, publishes the directory then the module and finally changes selection. An ordinary failure reverses publication in the temporary staging area. This assumes a closed game and an unmodified plugin directory during install.

## Boundaries

The architecture is still incremental. Existing Windows UI drawing, native game hooks, mesh deformation, garment rendering, import conversion, shop integration and long-running story loops remain in use. The new core controls specific decisions inside them. There is no claim of complete replacement, live feature parity or compatibility with another game version.

Profile comments delimit new files. The reader accepts legacy text, which lacks an end marker and cannot always reveal truncation. The format is editable and has no checksum. Existing readers still interpret individual cosmetic fields. A failed write before a complete temporary file exists leaves the previous file intact, but unsaved edits can be lost on exit or handoff. Pending snapshots are session-local. The importer rollback covers ordinary errors, not interruption by power loss or a second program changing the slot. Old hand-made packs missing manifests may need conversion before reselection.

## Live test plan

Use a disposable profile with the existing game dependencies and independent saves. Keep the installed copy unchanged until the candidate is accepted.

1. Save two distinct looks and reload. Run the Basketball Casual double selection 0.61 seconds apart, then a different NPC, undo and restart. Record requested, built and worn inventories alongside front and side screenshots. Check that the last confirmed selection survives a refused or partial request.
2. Change Lucia's haircut, dye and two tattoos in one region. Cancel and purchase separately. Remove one tattoo, switch protagonists, inspect the companion before playing her and reload. Confirm shop persistence and visible geometry.
3. While browsing faces and bodies, press Keep during loading, switch copies, reopen, undo and cancel. Check hair under hats, seams, face redraw and unchanged sliders. Hold controller reset across a page change. Verify walk and skin after a cancelled whole look.
4. Test a self-owned imported model through check, installation, selection, handoff, cancellation and return. Observe texture resolution, clipping, device reset and retained resources over repeated switches. Compare frame times with 0.36.4 on the same machine.
5. Exercise disk failures in a disposable folder. Check the previous profile, the error note and successful retry. Repeat when switching actors and with an incomplete saved slot.

## First integration at 43e4c4f

This private build keeps the 0.36.4 plugin interface and file names. It replaces the first part of the editor behind those interfaces. It does not replace the whole editor, and it has not been tested in the game.

### Original architecture

The game-independent C++20 headers live in `source/src/core`. The standalone test only needs a C++20 compiler and the standard library. Run it from the checkout with `clang++ -std=c++20 -Isource/src tests/core.cpp -o /tmp/modmee-core-test && /tmp/modmee-core-test`.

* `appearance.hpp` resolves single-occupant layers. Order matters inside one slot. A change of variant is significant even when the piece ID stays the same. Each host maps its own slot identifiers.
* `preview.hpp` holds the pre-preview snapshot, accepts menu events and returns the next action. Saving during a preview reads the committed snapshot for its owner. The host retains control of game calls and its draft.
* `delivery.hpp` freezes each submitted draft under an owner key. Native acceptance moves it into readback. Only a matching observation for the current key can confirm delivery. A pending observation leaves the request open. The host releases collections and decides which confirmed operations can persist.
* `wardrobe.hpp` defines symmetric category conflicts, including suits and layered garments. Physical slot and kit checks remain in the adapter. Stacked decorations can share a region.
* `profile.hpp` parses a complete saved row before replacing state. Invalid rows leave the supplied state alone. The host still owns whole-file I/O. A file interrupted during writing can still be incomplete.

### Original integration

The wardrobe binds a ticket to an actor, character, body, load, generation and request sequence. A mutable UI cache cannot change the outfit against which a delivery is checked. Jason's look and restore paths use the same delivery protocol with the player or editor copy, load and visit. The companion uses the native dress event and per-handle state. Changes to a queued outfit, handle, active profile or dress event invalidate old work. A stale or timed-out companion collection loses its cache reference and waits for fresh evidence. There is no loop reapplying an old look.

The game still owns the final render. Confirmation means the requested layers are present in the reported inventory. It cannot establish morph weights, visible strands, tattoo projection, mesh clipping or purchase persistence. Some native records may normalize a state or omit a displayed layer. The stricter checks may reject those looks. Preserve any failing case and compare its requested, built and equipped rows before relaxing a rule.

## Reference checks

The following projects informed separate tests and decisions. No external executable or source tree is required at runtime.

* [Kerosene](https://github.com/ACDevkit/Kerosene/tree/ed2c0613067c97b11d9ae04e0d80580c20121819) supplies an offline comparison for categories, kit variations and named slots. Modmee's original catalogue shares ancestry with this project, so agreement is a compatibility check. Use `python tools/check_appearance_reference.py PATH_TO_KEROSENE`. This reads text and JSON only. We retain Modmee's fit policy and catalogue indices. Two formerly unnamed category 42 records migrate to tattoos while retaining previous selections.
* [Chomp](https://github.com/dhannyell/chomp/blob/3f60906c858a8ca0eed33a88ed75327efd563e2c/crates/chomp-vfs/src/characters.rs) distinguishes the outfit's shape and colour presets from the visible pieces. Modmee checks available shape and colour records separately. The historical face constant identifies the eyes slot.
* [SixNG](https://github.com/holdmysocks/SixNG/blob/9e3d3a557b955dde3de81055cb379f2f63e112c9/crates/sixng-core/src/pedlook.rs) describes multiple variations for a model. A model name alone cannot prove that the intended variation was delivered.
* [OpenSix](https://github.com/cyberpulse2077/OpenSix/releases) reports partial hairstyles in name-based assembly. The editor checks the parts recorded by its native kit probe. These are inventory items, a different level of data from strand geometry.
* [forge9](https://github.com/nineforge0/forge9/blob/4381033b41de3bcddb2ef2c267ceaa14a5ccf5e6/src/formats/wardrobe.rs) distinguishes a part from its texture bindings. Tests vary state under the same ID. No archive replacement or texture streaming changes are included.

## Offline validation

Run `python -B tools/check_editor.py --all -j 5` with the project dependencies. The standalone suite runs with synthetic values and the baked adult table. When available, the separate local capture at `../deepdive-places/a/modmee_places.txt` also exercises complete outfits. Do not distribute that capture.
