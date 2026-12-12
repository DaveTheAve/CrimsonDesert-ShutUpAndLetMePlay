# Validation — 2.0.5

## Release validation

Build ID: **`2.0.5-native-contracts-r1`**.
Target executable file version: **1.0.0.4014**.
Executable SHA-256: `99663eedd467a04b4c79dc1bd250003c9be49e39043eba853052efdb0c4ada8b`.
PE timestamp: `0x6B1B65C1`; image size: `0x1349D000`.

On 2026-12-12 the maintainer confirmed that the 2.0.5 test build works in game on 1.0.0.4014 and approved publication. No new route-specific observations or diagnostic pairs accompanied that confirmation. The release preserves the exact tested ASI. The previous 2.0.4 release was confirmed in game on 1.0.0.3850.

The executable is a local test input and is excluded from every deliverable. Static inspection does not execute it. The native isolation harnesses run selected reviewed routines with explicit mocks and never call the game's entry point.

## What changed in the game

The unchanged 2.0.4 resolver already verified the new normal-cutscene and shared-input routines. The previous complete relocation masks and input-owner checks survived this update. Two optional routes failed:

- The NPC dialogue database's row vector moved from `+0x110` to `+0x118`. The hooked update retained its length and calling convention, but used two equivalent base/index encodings. Native advancement and completion gained internal bookkeeping and changed register allocation; their complete bodies no longer matched the previous release.
- A float setting read only by the native sequence Skip routine moved from `+0x288` to `+0x290`. Its load, pointer chain, routine boundary, unwind data and completion relationship were otherwise unchanged.

## Compatibility changes

### NPC calling contracts and verified layout recovery

The complete hooked update and current-entry routine remain checked, with narrowly defined allowances for the row-vector member and the two reviewed equivalent instructions. The row-vector offset must agree at six independent native uses across update, current, advancement and completion. An independent native reader also confirms the count location and the 0x90-byte row stride before the mod uses that layout. Both short and near forms of its equivalent bounds branch are supported, and the rejection branch must skip the row access. The mod reads the recovered offset, rather than selecting one from a version number.

Advancement and completion are reached through the verified update's native calls and argument setup. They remain game-owned functions; the mod does not detour their entries or implement their internals. Validation preserves their argument-entry contract, frame/unwind description, complete epilogue, bounded executable extent, linked current-entry call and shared cache-read relationships. Changed internal body lengths no longer require copying an entire version-specific function into the mod. Fields directly interpreted by the mod retain separate native semantic checks, including the completion flag, history pointer/count/capacity and record kind. These checks follow their bounded native fragments when the body grows instead of assuming fixed byte positions.

The shared cache getter still requires its complete reviewed shape. Matching calls throughout the bounded native methods must agree on the getter, store and default database; partial agreement is rejected. Runtime eligibility only reads already-loaded cache records, validates memory and row bounds, and never invokes the cache's lazy-loading fallback from a UI callback.

### Native sequence settings

The one setting displacement may move within a bounded, four-byte-aligned member range. The mod never reads or writes that member itself. The actual load instruction, pointer chain, game modes consumed by the mod, control flow, completion callback, unwind metadata and existing cross-routine bookkeeping checks remain enforced.

### Independent routes and diagnostics

Normal cutscenes, NPC dialogue and sequence dialogue keep their existing independent validation. A rejected optional feature does not disable another valid route. Ambiguous hook discovery, incompatible hook instructions, mismatched field references or unreadable memory still reject the affected feature.

The JSON and text reports now include the verified NPC record-table offset, or an unavailable value when validation fails. The read-only compatibility inspector shows the same recovered offset.

## Verification results

### Compiled ASI and actual native routines

| Executable file version | Compiled-ASI scenarios passed | Matching JSON/log pairs |
| --- | ---: | ---: |
| 1.0.0.4014 | 52 | 52 |
| 1.0.0.3850 | 52 | 52 |
| 1.0.0.3663 | 52 | 52 |
| 1.0.0.3479 | 52 | 52 |

**208 scenarios and 208 paired reports passed.** Each reference executable matched its exact SHA-256 manifest entry. The matrix used an immutable copy of the final ASI; its hash matched the final build before and after testing.

The 4014 fixture executes the game's actual cinematic appearance/input, binding/cache methods, dialogue update/current/advancement and sequence actor-helper dispatch. It covers normal skipping, ordered dialogue events, native response-choice stops, stale/changed requests, bounded multi-frame advancement, invalid caches, both sequence modes, and route independence after validation failures. It explicitly confirms the new native context bookkeeping reset at `+0x78`. Final dialogue completion and sequence-endpoint effects are mocked, as described below.

The first 4014 matrix attempt stopped while setting up an ambiguous-signature fixture: its old synthetic duplicate address was outside the new, smaller executable's code section. The fixture now uses verified zero-filled executable padding that overlaps no native unwind range. The complete 4014 suite then passed. This correction changed only the test fixture; the delivered ASI was unchanged.

### Game-file-free and independent checks

- **64 tooling and contract tests passed.** These include both new behavioral harnesses and the existing instruction-mask audit for all 26 stored modern signatures.
- **35 adaptive-dialogue assertions passed** using synthetic executable images and the production resolver/record reader. They cover current and simulated future table offsets (`0x110`, `0x118`, `0x150`), short/near count guards, equivalent addressing, native body growth, row/count disagreement, changed directly consumed fields, broken cache/call relationships, incorrect unwind/epilogues, ambiguity and bounded record reads.
- **1,358 sequence-contract assertions passed**, covering all 128 supported aligned setting offsets in both existing sequence profiles and rejecting invalid operands, changed instructions, wrong callbacks, mismatched bookkeeping and damaged boundaries/unwind data.
- Existing synthetic PE/scanner tests passed **24,095 assertions**, including **12,000** comparisons against an exhaustive matching oracle.
- A separate reviewer ran **16 mutation checks against mapped 4014 bytes**, with no game-code execution. Changed argument setup, consumed fields, pointer/count consensus and an invalid bounds-branch destination were rejected; the supported equivalent encodings were accepted. Review closed with no remaining findings in the changed contract.

### Build, packaging and preserved content

LLVM **21.1.5** produced a Windows x64 ASI with version metadata **2.0.5**. Structural verification passed for imports, relocations, unwind information, ASLR, DEP and section permissions. No private build-path markers, debug directory, CLR metadata or test exports were present. Repeat builds were byte-identical.

Source inventory checks, ZIP CRCs and internal member hashes passed. All previous changelog entries, both approved PNGs and the Nexus description were preserved byte for byte. The game's executable is excluded from every archive.

Delivered ASI: **232,960 bytes**. SHA-256:

`6d4717e0f5be0e824e57adf5655ed15aac2147213e1ae9c31490894013cd9751`

The source archive was independently extracted and rebuilt with the same compiler; the rebuilt ASI matched this exact hash. The original offline validation did not perform GitHub writes or trigger a hosted release workflow.

## Test boundaries

These checks do not run the complete game, Windows loader/kernel, renderer, actual controller, audio system or quests. Native functions are executed in isolated Linux x64 fixtures only after the supplied executable matches the reference hash. Audio, actor/quest recipients and final completion use mocks. Tests can establish the native dispatch, progression, choice boundary and diagnostic behavior covered by their fixtures; they do not establish visible pixels or complete quest outcomes.

No implementation can guarantee compatibility with every future rewrite of the game's private code. This release reduces unnecessary dependence on internal layout and bookkeeping while keeping the hook and directly consumed data contracts validated. The maintainer subsequently confirmed this build works in game, as recorded above.
