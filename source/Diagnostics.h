#pragma once
#include "Version.h"

// Worker-thread-only diagnostics. The UI callbacks only publish POD observations.
// No game pointers are dereferenced here; process paths and heap addresses are
// deliberately omitted. Both files describe one immutable snapshot and carry
// the same session/revision, so stale or partially replaced pairs are detectable.
namespace crimson {
struct DiagnosticSnapshot {
    Observation observation;
    DialogueStats dialogue;
    SequencerStats sequencer;
    bool sequencerEnabled=false;
    bool sharedInputEnabled=false;
    bool dialogueEnabled=false;
    bool available = false;
    U32 uiThread = 0;
    U32 offThreadCalls = 0;
};

struct Diagnostics {
    wchar_t directory[2048]{};
    wchar_t path[2304]{};
    wchar_t temporary[2368]{};
    char buffer[24576]{};
    char session[64]{};
    U32 directoryLength = 0;
    U32 process = 0;
    U32 length = 0;
    U64 revision = 0;
    U64 writeErrors = 0;
    DWORD lastWriteError = 0;
    bool retryPending = false;

    void add(const char* text) {
        for (U32 i = 0; text[i] && length + 1 < sizeof(buffer); ++i)
            buffer[length++] = text[i];
        buffer[length] = 0;
    }
    void quoted(const char* text) {
        add("\"");
        for (U32 i=0;text&&text[i];++i) {
            U8 c=(U8)text[i];
            if(c=='"'||c=='\\'){char escaped[3]={'\\',(char)c,0};add(escaped);}
            else if(c<32||c>=127){char escaped[7]={'\\','u','0','0',"0123456789abcdef"[c>>4],"0123456789abcdef"[c&15],0};add(escaped);}
            else {char plain[2]={(char)c,0};add(plain);}
        }
        add("\"");
    }
    void number(U64 value) {
        char digits[24];
        U32 n = 0;
        do { digits[n++] = char('0' + value % 10); value /= 10; } while (value);
        while (n) { char digit[2] = {digits[--n], 0}; add(digit); }
    }
    void fixedNumber(U32 value, U32 width) {
        char digits[11]{};
        if (width > 10) return;
        for (U32 i = width; i; --i) { digits[i - 1] = char('0' + value % 10); value /= 10; }
        add(digits);
    }
    void hex(U64 value) {
        add("0x");
        char digits[16];
        U32 n = 0;
        do { digits[n++] = "0123456789ABCDEF"[value & 15]; value >>= 4; } while (value);
        while (n) { char digit[2] = {digits[--n], 0}; add(digit); }
    }
    void field(const char* name, U64 value, bool comma = true) {
        add("    \""); add(name); add("\": "); number(value); add(comma ? ",\n" : "\n");
    }
    void state(const char* name, I32 value, bool comma = true) {
        add("    \""); add(name); add("\": ");
        if (value < 0) add("null"); else number(U32(value));
        add(comma ? ",\n" : "\n");
    }
    void initialize(HMODULE module) {
        process = GetCurrentProcessId();
        SystemTime now{};
        GetSystemTime(&now);
        length = 0;
        fixedNumber(now.year, 4); fixedNumber(now.month, 2); fixedNumber(now.day, 2);
        add("T"); fixedNumber(now.hour, 2); fixedNumber(now.minute, 2); fixedNumber(now.second, 2);
        add("."); fixedNumber(now.millisecond, 3); add("Z-"); number(process);
        for (U32 i = 0; i <= length && i < sizeof(session); ++i) session[i] = buffer[i];
        DWORD n = GetModuleFileNameW(module, directory, 2048);
        if (!n || n >= 2048) return;
        while (n && directory[n - 1] != L'\\' && directory[n - 1] != L'/') --n;
        directory[n] = 0;
        directoryLength = n;
    }
    bool failure(DWORD error) {
        ++writeErrors;
        lastWriteError = error;
        return false;
    }
    bool writeFile(const wchar_t* name) {
        if (!directoryLength) return failure(3);
        U32 n = 0;
        for (; n < directoryLength; ++n) path[n] = directory[n];
        for (U32 i = 0; name[i]; ++i) {
            if (n + 1 >= 2304) return failure(206);
            path[n++] = name[i];
        }
        path[n] = 0;
        U32 t = 0;
        for (; t < n; ++t) temporary[t] = path[t];
        temporary[t++] = L'.';
        for (U32 i = 0; session[i]; ++i) temporary[t++] = (wchar_t)session[i];
        const wchar_t suffix[] = L".tmp";
        for (U32 i = 0; i < 5; ++i) temporary[t++] = suffix[i];
        HANDLE file = CreateFileW(temporary, 0x40000000, 1, nullptr, 2, 0x80, nullptr);
        if (file == (HANDLE)(I64)-1) return failure(GetLastError());
        DWORD error = 0;
        U32 sent = 0;
        while (sent < length) {
            DWORD written = 0;
            if (!WriteFile(file, buffer + sent, length - sent, &written, nullptr)) {
                error = GetLastError(); if (!error) error = 29; break;
            }
            if (!written || written > length - sent) { error = 29; break; }
            sent += written;
        }
        if (!CloseHandle(file) && !error) { error = GetLastError(); if (!error) error = 6; }
        if (!error && !MoveFileExW(temporary, path, 1 | 8)) { error = GetLastError(); if (!error) error = 29; }
        if (error) { DeleteFileW(temporary); return failure(error); }
        return true;
    }
    void write(const char* status, const char* reason, const Image& image,
               const Resolved& resolved, const DiagnosticSnapshot& snap,const DialogueResolved& npc,const SequencerResolved& sequence) {
        ++revision;
        const U64 priorErrors = writeErrors;
        const DWORD priorError = lastWriteError;
        const Observation& s = snap.observation;
        length = 0;
        add("{\n  \"schema_version\": 1,\n  \"mod\": \"ShutUpAndLetMePlay\",\n  \"version\": \"" SULMP_VERSION "\",\n  \"session_id\": \"");
        add(session); add("\",\n  \"build_id\": ");quoted(SULMP_BUILD_ID);
        add(",\n  \"process_id\": "); number(process);
        add(",\n  \"revision\": "); number(revision);
        add(",\n  \"status\": \""); add(status); add("\",\n  \"reason\": \""); add(reason ? reason : "");
        add("\",\n  \"visual_verification\": \"not measured; counters verify native style state, not pixels\",\n  \"pe_timestamp\": \"");
        hex(image.timestamp); add("\",\n  \"image_size\": \""); hex(image.size);
        add("\",\n  \"image_validation\": {\n    \"stage\": "); quoted(image.stage);
        add(",\n    \"reason\": "); if(image.failure)quoted(image.failure);else add("null");
        add(",\n");field("machine", image.machine);field("optional_header_magic",image.optionalMagic);
        field("header_size",image.headerSize);field("section_count",image.sectionCount);
        field("executable_section_count",image.executableCount);state("failed_section_index",image.failedSection);
        field("exception_directory_rva",image.exceptionRva);field("exception_directory_size",image.exceptionSize);
        add("    \"sections\": [");
        for(U32 i=0;i<image.sectionCount;++i){const auto&section=image.sections[i];
            if(i)add(",");add("\n      {\"name\": ");quoted(section.name);
            add(", \"rva\": ");number(section.rva);add(", \"size\": ");number(section.size);
            add(", \"characteristics\": ");number(section.characteristics);add("}");
        }
        add("\n    ]\n  },\n  \"resolver\": {\n");
        field("interaction_rva", resolved.interaction);
        field("cinema_appearance_rva", resolved.appearance);
        field("set_keyguide_appearance_rva", resolved.setAppearance);
        field("native_skip_semantic_rva", resolved.skipSemantic);
        field("appear_style_global_rva", resolved.symbols[Sym_AppearStyle]);
        field("disappear_style_global_rva", resolved.symbols[Sym_DisappearStyle]);
        field("native_profile",resolved.profile);
        field("native_input_rva",resolved.nativeInput);
        field("native_input_size",resolved.nativeInputSize);
        field("native_skip_helper_rva",resolved.skipHelper);
        field("input_hook_validated",npc.inputReady||npc.ready);
        field("input_hook_enabled",snap.sharedInputEnabled);
        state("dialogue_cache_layout",npc.ready?I32(npc.cacheLayout):-1);
        state("dialogue_update_stolen_bytes",npc.ready?I32(npc.updateLength):-1);
        state("dialogue_rule_rows_offset",npc.ready?I32(npc.ruleRowsOffset):-1);
        field("keyguide_binding_rva",resolved.guideBinding);
        field("keyguide_refresh_rva",resolved.guideRefresh);
        field("keyguide_action_offset",resolved.guideActionOffset);
        field("keyguide_family_offset",resolved.guideFamilyOffset);
        field("keyguide_subtype_offset",resolved.guideSubtypeOffset,false);
        add("  },\n  \"runtime\": {\n");
        field("snapshot_available", snap.available);
        field("ui_thread_id", snap.uiThread);
        field("off_thread_passthrough_calls", snap.offThreadCalls);
        field("interaction_calls", s.interactionCalls);
        field("appearance_calls", s.appearanceCalls);
        field("preactivation_unlocks", s.preUnlocks);
        field("initial_input_shows", s.inputShows);
        field("appearance_repairs", s.appearanceRepairs);
        field("native_style_state_verified", s.appearanceVerified);
        field("safety_gate_blocks", s.blocks);
        field("appearance_view_blocks", s.appearanceViewBlocks);
        field("appearance_style_blocks", s.appearanceStyleBlocks);
        field("last_cutscene_gate_code", s.lastViewFailure);
        field("last_cutscene_guide_failure",s.lastGuideFailure);
        field("last_cutscene_guide_role",s.lastGuideRole);
        field("last_cutscene_observed_action_hash",s.lastActionHash);
        field("interaction_disable_cleanup", s.cleanupCalls);
        state("last_cinema_mode", s.lastMode == 255 ? -1 : I32(s.lastMode));
        state("last_input_family", s.lastInputFamily == 255 ? -1 : I32(s.lastInputFamily));
        state("last_input_subtype", s.lastInputSubtype == 255 ? -1 : I32(s.lastInputSubtype));
        state("last_appear_before", s.lastAppearBefore);
        state("last_disappear_before", s.lastDisappearBefore);
        state("last_appear_after", s.lastAppearAfter);
        state("last_disappear_after", s.lastDisappearAfter, false);
        add("  },\n  \"npc_dialogue\": {\n");
        field("enabled",snap.dialogueEnabled);
        field("signatures_valid",npc.ready);
        add("    \"reason\": \"");add(npc.failure?npc.failure:"native dialogue routes verified");add("\",\n");
        field("input_rva",npc.input);field("update_rva",npc.update);field("advance_rva",npc.advance);
        const DialogueStats&d=snap.dialogue;
        field("updates",d.updates);field("prompt_repairs",d.prompts);field("prompt_verified",d.promptVerified);
        field("requests",d.requests);field("accepted",d.accepted);field("progression_steps",d.steps);
        field("choice_stops",d.choices);field("completion_paths",d.completed);field("stale_requests",d.stale);
        field("guard_blocks",d.guards);field("budget_yields",d.yields);field("stalls",d.stalls);
        field("nested_or_concurrent_passthrough",d.offThread);field("last_state",d.reason);
        field("candidate_updates",d.candidates);field("ready_offers",d.offers);
        field("last_dialogue_kind",d.lastKind);field("last_control_mode",d.lastMode);field("last_waiting_choice",d.lastChoice,false);
        add("  },\n  \"sequencer_dialogue\": {\n");
        const SequencerStats&q=snap.sequencer;
        field("enabled",snap.sequencerEnabled);field("signatures_valid",sequence.ready);
        add("    \"reason\": \"");add(sequence.failure?sequence.failure:"native sequencer Skip route verified");add("\",\n");
        field("native_skip_rva",sequence.skip);field("native_completion_rva",sequence.finish);
        field("mode_0_prompt_repairs",q.mode0Prompts);field("mode_2_prompt_repairs",q.mode2Prompts);
        field("prompt_repairs",q.prompts);field("native_style_state_verified",q.verified);
        field("hold_completions_forwarded",q.forwarded);field("mode_changes_after_native_input",q.modeExit);
        field("guard_blocks",q.guards);field("preactivation_unlocks",q.preUnlocks);
        field("input_shows",q.inputShows);field("disable_cleanup",q.cleanup);
        state("last_control_mode",q.lastMode==255?-1:I32(q.lastMode));
        state("last_request_mode",q.lastRequestMode==255?-1:I32(q.lastRequestMode));
        add("    \"appearance_callbacks_by_mode_0_to_4_then_other\": [");
        for(U32 i=0;i<6;++i){if(i)add(", ");number(q.appearanceModes[i]);}
        add("],\n    \"input_callbacks_by_mode_0_to_4_then_other\": [");
        for(U32 i=0;i<6;++i){if(i)add(", ");number(q.inputModes[i]);}add("]\n");
        add("  },\n  \"diagnostics\": {\n");
        field("previous_write_errors", priorErrors);
        field("last_write_error", priorError, false);
        add("  }\n}\n");
        const bool jsonOK = writeFile(L"ShutUpAndLetMePlay_UpdateReport.json");

        length = 0;
        add("ShutUpAndLetMePlay " SULMP_VERSION "\nSession: "); add(session);
        add("\nBuild ID: " SULMP_BUILD_ID);
        add("\nProcess ID: "); number(process); add("\nRevision: "); number(revision);
        add("\nStatus: "); add(status); add("\nReason: "); add(reason ? reason : "");
        add("\nImage validation stage: ");add(image.stage);add("\nExecutable sections: ");number(image.executableCount);
        if(image.failedSection>=0){add("\nUnreadable/invalid section index: ");number((U32)image.failedSection);}
        add("\nExecutable PE timestamp: "); hex(image.timestamp);
        add("\nExecutable image size: "); hex(image.size);
        add("\nAppearance repairs: "); number(s.appearanceRepairs);
        add("\nNative style-state checks passed: "); number(s.appearanceVerified);
        add("\nSafety-gate blocks: "); number(s.blocks);
        add("\nAppearance view gate blocks: "); number(s.appearanceViewBlocks);
        add("\nAppearance style gate blocks: "); number(s.appearanceStyleBlocks);
        add("\nLast view gate code: "); number(s.lastViewFailure);
        add("\nLast guide failure code: ");number(s.lastGuideFailure);
        add("\nLast guide role: ");number(s.lastGuideRole);
        add("\nKeyguide action offset: ");hex(resolved.guideActionOffset);
        add("\nPrevious diagnostic write errors: "); number(priorErrors);
        add("\nLast diagnostic write error: "); number(priorError);
        add("\nShared input hook: ");add(snap.sharedInputEnabled?"enabled":"disabled");
        add("\nNPC dialogue feature: ");add(snap.dialogueEnabled?"enabled":"disabled");
        add("\nNPC record table offset: ");if(npc.ready)hex(npc.ruleRowsOffset);else add("unavailable");
        add("\nNPC dialogue requests accepted: ");number(d.accepted);
        add("\nNPC dialogue progression steps: ");number(d.steps);
        add("\nNPC choice boundaries: ");number(d.choices);
        add("\nNPC completion paths: ");number(d.completed);
        add("\nNPC feature reason: ");add(npc.failure?npc.failure:"native dialogue routes verified");
        add("\nSequencer dialogue feature: ");add(snap.sequencerEnabled?"enabled":"disabled");
        add("\nSequencer mode 0 prompt repairs: ");number(q.mode0Prompts);
        add("\nSequencer mode 2 prompt repairs: ");number(q.mode2Prompts);
        add("\nSequencer hold completions forwarded: ");number(q.forwarded);
        add("\nSequencer mode changes after native input: ");number(q.modeExit);
        add("\nSequencer guard blocks: ");number(q.guards);
        add("\nSequencer feature reason: ");add(sequence.failure?sequence.failure:"native sequencer Skip route verified");
        add("\nCutscene action, native hold timing and bindings are unchanged. No custom overlay.\n");
        add("Style-state checks do not measure rendered pixels.\n");
        add("The JSON report has the full snapshot. Compare session and revision before combining files.\n");
        const bool logOK = writeFile(L"ShutUpAndLetMePlay.log");
        retryPending = !jsonOK || !logOK;
    }
};
} // namespace crimson
