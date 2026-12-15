# T-M01-07c Runtime snapshot publication and retirement

15 Dec 2026. Owner instructed continued development and delegated task selection subject to independent commercial development. GPT selected this independent runtime unit on reviewed platform 3c07c33, provisional SPEC-002 v0.4 under DN-03. No numbered owner decision, coordinator review or merge implied. Work only on impl/m01-t07c-snapshots. Fresh ENV-I session, no prior chat context. Follow CLEANROOM.md, tasks/README.md and tasks/LAUNCH-PREAMBLE.md. Use GPT Astra role and actual model instead of Claude. No other repository, branch, external source, third party dependency, merge, PR or scanner operation.

Own src/snapshots/ and tests/snapshots/ with unit PROVENANCE.json files, plus a single add_subdirectory line each following platform in root and tests CMakeLists.txt. No other edits. Implement SPEC-002 sections 5.2 and 5.3 (R-13 to R-33, R-179) runtime mechanisms, including atomic publication and hazard protection, owned reader handles, deferred bounded reclamation, notifications, once-cells, accounting and close. Keep immutable model payloads opaque. Inject unavailable interfaces (model, executor, logger, history, governor). Actual score nodes, caches, undo, UI and service integration remain later work. No dependency on unreviewed implementations. Document assumptions with [confirm]. Include memory ordering rationale and requirement-labelled tests, paused reader progress, concurrent publication and cleanup tests, single-thread support and measured synthetic benchmarks for R-159 to R-162 and R-165 where feasible. Report limitations and real results. Guard clean before commits, run PR provenance and canonical format. Final trailers

    Implements: SPEC-002 (relevant requirement IDs)
    Authored-In: ENV-I
    Jubelle-Session: T-M01-07c
    AI-Agent: GPT Astra (actual model)
