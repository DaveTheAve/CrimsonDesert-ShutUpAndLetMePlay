# Validation — 2.0.4

## Release validation

Build ID: **`2.0.4-relocation-and-cache-r1`**.
Target executable file version: **1.0.0.3850**.
SHA-256: `08d72c2b1a7c938c50ff17b328b7f6719ccf84cefd58c67ae8d0e68676a4f954`.
PE timestamp: `0x6B0D18E9`; image size: `0x142F3000`.

The executable is a local test input, not distributed. The complete Windows game was not launched by the test harnesses. The maintainer subsequently confirmed the 2.0.4 test build works in game on 1.0.0.3850. No new diagnostic pair or route-specific observations accompanied that confirmation. The release preserves the exact tested ASI.

## Root cause and changes

Two VEX-encoded RIP-relative float loads in the otherwise unchanged cinematic appearance function had incomplete masks: each fourth displacement byte was still fixed to the old binary. Both displacement high bytes changed in 3850. Consequently 2.0.3 rejected valid cinematic code at startup. These masks are corrected, with a repeated-reference consistency check for the shared duration and game manager. The full reviewed instruction bodies otherwise match after normalization. This is distinct from a changed hook ABI or renamed PE section.

The new interaction-dialogue update, current-entry, advancement, completion and cache getter genuinely changed. The 3850 cache holds already-loaded database pointers at offset `0x20` in 48-byte entries; the table and count reside at store offsets `0x18` and `0x20`. The new reader observes only loaded records and does not invoke the lazy loader from UI callbacks. The new update entry's first 15 bytes home arguments without modifying RSP or nonvolatile registers. The existing zero-operation unwind trampoline is suitable for this entry; the 3663 16-byte trampoline remains separate.

## Stronger update tolerance

- **Instruction-aware signature masks.** All 26 stored modern function masks are audited using GNU objdump in the game-file-free suite. External RIP-relative and relative control-flow operands must have all four bytes masked; internal branches, object fields and unrelated immediates remain exact. The audit checks the four deliberately relaxed input branch displacements against the separately validated input contract. The mod itself does not require objdump or a disassembler at runtime. This prevents partial-displacement masks from silently reappearing in future maintenance.
- **Linked native dependencies.** The modern dialogue resolver follows validated update calls to current, advance and finish, and checks their complete masked shapes, native boundaries and unwind metadata. It also verifies shared cache/store/fallback references. The sequence resolver follows the actual native input call to its actor helper, sequence endpoint and completion thunk. A duplicate unreferenced helper body no longer disables an otherwise verified route. Core entry discovery still rejects ambiguous matches.
- **Coordinated field shifts.** Both reviewed sequence families can tolerate bounded, consistent phase/result field changes across the Skip and finish methods and an aligned facade-member shift. All other instructions are exact after relocation normalization, and native helper and completion links and unwind records still must match. The mod never dereferences those bookkeeping members. An inconsistent shift disables only the sequence route. Existing keyguide setter/reader field recovery is preserved.
- **Isolated feature dependencies.** Existing core/optional separation remains in place: invalid NPC or sequence contracts need not disable a valid cinematic path. Invalid shared input preserves validated cinematic prompt support. Core widget identity, native mode, actual Skip branch, expected style, instruction and unwind safeguards remain mandatory. No guessed offsets, fuzzy signatures or arbitrary-address fallback.

The new code still relies on reviewed native instruction shapes, object contracts and hook ABIs. A future update changing those semantics may require a new profile. This is safer than blindly treating an unknown executable as compatible.

The source also includes `tools/inspect_compatibility.cpp`, a bounded, non-executing PE inspector that reuses the actual route resolvers. It provides a faster way to identify the failing native contract when a new executable arrives, without requiring repeated gameplay diagnostic builds.

## Execution and packaging results

| Executable file version | Compiled-ASI scenarios passed | Matching JSON/log pairs |
| --- | ---: | ---: |
| 1.0.0.3850 | 52 | 52 |
| 1.0.0.3663 | 52 | 52 |
| 1.0.0.3479 | 52 | 52 |
| 1.0.0.2949 | 59 | 56 |
| 1.0.0.2944 | 59 | 56 |

All five executable SHA-256 hashes matched the reference manifest. **274 compiled-ASI scenarios, 268 paired reports and four additional native-harness runs passed with zero failures (278 total cases).** The six intentional no-output cases from the old suites do not generate diagnostic pairs. Each original-reference native harness passed 8,087 cutscene assertions (303 prompt repairs verified) and 704 NPC-dialogue assertions.

On 3850, the core success scenario passed **18,108 assertions**, including native keyguide initialization, 51 cutscene repairs, 50 hide/reappear cycles and deactivation. Native input and the sequence actor-helper dispatch were exercised for normal cutscenes and both fixed-row dialogue modes, with downstream effects mocked. Interaction tests execute actual native cache lookup/current-entry/advance/update methods, including ordered events, response-choice stops, stale/changed contexts, and 100 entries across seven bounded updates. Invalid cache fixtures fail closed. The actual sequence endpoint is validated statically but its final effects are mocked.

New regression scenarios on each of the three modern references:

- Relocate the two appearance-duration references across different high displacement bytes: cutscenes and independently validated dialogue remain available.
- Relocate only one of those references: core activation is rejected.
- Duplicate unreferenced interaction-current and sequence-helper function bodies: the verified native call targets continue to work.
- Shift the sequence phase/result/facade fields coherently: validated native hold forwarding remains available.
- Shift only one phase reference: sequence support is rejected; native NPC dialogue remains available.

The sequence-layout shift tests exercise the compiled resolver, input and dispatch to the mocked final endpoint, not the execution of modified native sequence-completion internals.

**61 game-file-free tooling tests**, including all 26 modern signature masks, passed. Synthetic PE/image scanner tests passed **24,095 assertions**, including 12,000 deterministic comparisons against the exhaustive search oracle. The read-only inspection tool verified all five reference executables and rejected empty and truncated input. Source allowlist, PE version and imports, repeat build identity, harness compilation, ZIP CRC/member checksums and artwork preservation passed. An independently extracted source archive rebuilt the exact same ASI with LLVM 17.

Delivered ASI: **226,816 bytes**, SHA-256 `68c33c426d5512de36de73022c6930ba8cf4a80fa022a3fe5149ccd8ba32d732`. Local build uses LLVM 17; different toolchains are not assumed to produce identical bytes. No hosted CI or publication workflow was triggered.

## Unwind and test boundaries

The input trampoline saves RBX then pushes four nonvolatile registers. The 3663 dialogue-update trampoline also pushes four registers, but its RBX home slot and copied length differ. The 3479 and 3850 dialogue-update entries only home arguments and leave RSP and nonvolatile registers unchanged across their 15-byte copied entries. The partial-prologue unit model checks every instruction offset and a body offset, using a fixed establisher-frame base for SAVE operations and adjusting RSP only for completed PUSH operations. RBX saves are described at the completed copied frame; before that point RBX remains unmodified. This models the documented unwind rules, not an actual Windows kernel unwind.

Reference semantics: Microsoft x64 exception handling documentation and the .NET AMD64 unwinder implementation. No live Windows loader, kernel, renderer, physical input device or audio system is exercised by these Linux tests. Actor acquisition/handle release, voice stopping, final conversation/sequence completion and quest-event recipients use explicit mocks. Tests verify dispatch and event ordering, not complete quest consequences or rendered pixels. Sequence-specific response choices remain controlled by the game's native sequence logic.

The maintainer confirmed this build works in game on 1.0.0.3850. Earlier in-game confirmation of the 2.0.2 keyguide fix applies to file version 1.0.0.3479. Epic-store runtime compatibility is not claimed without its actual executable/run.

## Diagnostics

Both files identify build **`2.0.4-relocation-and-cache-r1`**. In addition to existing per-route counters, the resolver reports the native input owner/length, Skip helper, shared-input validation and installation status, selected dialogue cache layout, and copied dialogue-update entry length. `enabled` describes that route, not every route in the mod.

The two files must agree on build ID, session and revision. Native style checks and forwarded holds are not proof of visible prompts or completed quests. No live object addresses or private installation paths are added to public diagnostics.
