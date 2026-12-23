# T-M01-07d Runtime audio boundary

Owner requested continued feature development on 15 Dec 2026 and delegated selection within independent commercial development. GPT selected this independent M01 runtime task on reviewed platform 3c07c33. No numbered decision, review or merge implied. Branch impl/m01-t07d-audio-boundary only. Fresh ENV-I session, no inherited context. Apply tasks/README.md, tasks/LAUNCH-PREAMBLE.md and CLEANROOM.md, substituting GPT Astra role with actual model for Claude. No other branch, repository, outside code, dependencies, scanner operation, merges or PRs.

Own src/audio_boundary/ and tests/audio_boundary/ with PROVENANCE.json per unit plus one add_subdirectory line each following platform in root and tests CMakeLists.txt. No other edits. Implement pinned SPEC-002 v0.4 provisional under DN-03 section 5.5 R-51 to R-62, R-183 and R-184 at runtime level. Include immutable block handoff at buffer boundaries, both lifetimes and safe shutdown, fixed rings and overload, callback and offline floating point isolation, nonblocking host pipeline, hybrid validity and counters. Use injected services and synthetic render fixture for missing SPEC-060/070, host, logger, scheduler and devices. Exclude actual device drivers, plug-in processes, instruments, model, UI and scoring policies. Mark [confirm] assumptions. Exercise audible continuity using deterministic synthetic audio, cancellation/replacement, pressure, concurrency, retained voices and memory ownership, no RT allocation and parity tests by requirement ID. Provide reproducible short synthetic R-167 measurement distinct from full qualification. Run strict checks, guard and canonical provenance format, verify PR tier after commit. Report commands, results and open limitations. Trailers

    Implements: SPEC-002 (relevant IDs)
    Authored-In: ENV-I
    Jubelle-Session: T-M01-07d
    AI-Agent: GPT Astra (actual model)
