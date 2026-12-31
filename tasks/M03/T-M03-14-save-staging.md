# T-M03-14 · Protect ordinary atomic save staging

Owner-directed autonomous follow-up from provisional ed705bab9a4f7c147c86833a7800dccff29864c7.
Branch impl/m03-t14-save-staging. Scope src/platform, tests/platform and this record.
Use pinned SPEC-010 v0.6 R-41, R-42 (byte readback only), R-43, R-117.
Prevent temporary file collisions from destroying data. Detect a changed
temporary file before replacing the target. Exercise real files, injected
failures and existing crash tests. D-03 only for tests. Leave archive
verification, journal, model and backup naming integration to other work.
Run clean-room and provenance checks. No merge.

Follow-up regression on impl/m03-t14-save-regression from 80920ce.
Exercise late same-size damage across readback blocks with real archives.
Check that the previous score remains readable and a retry succeeds.

Follow-up on impl/m03-t14-staging-links from e5a87de. Exercise replacement
of the temporary file with a link to identical bytes before readback.
Reject observed links without disturbing the previous score or linked data.

Follow-up on impl/m03-t14-save-paths from 987b96c. Test malformed
save destinations and prevent native path truncation before staging.
Cover direct file operations that share the platform path check.

Follow-up from 44ac56f on impl/m03-t14-recovery-collisions.
Protect occupied Windows recovery names and avoid using the requested
destination itself as the staging path. Test retry with another nonce.
