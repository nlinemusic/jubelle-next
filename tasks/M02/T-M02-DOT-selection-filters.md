# T-M02-DOT — Simple structured Find & Select criteria

Owner-authorized ENV-I work on `impl/m02-dot-selection-filters` from
`cc9be751bf80c3ec6e2082a57099e0a53c6d3085` (`impl/m02-selection-arranging`).
SPEC-023 v0.4, R-65 C10/C11/C13/C19/C22, R-59/R-61/R-62/R-166, reviewed-agent
provisional, SHA-256 `d8ffaa90c1327b0ff656dfc27bee1c4463b1b8ec2ae06948fdf275cb2587295d`;
SPEC-001 v0.5 approved, SHA-256
`c35906fdab66e1f575ec3f1a9c8b4b16fe3d4efcad2f5e41701d4bff3d42a089`.
AI-authored (GPT). No new dependencies, external source, scan or integration.

## Implementation and integration contract

New `simple_filters.h` public criteria; internal validation/predicate
implementation in `simple_filters.cpp`. Append alternatives to CriterionValue
without changing previous variant indices. Existing query validation and
evaluation dispatch into the separate module. CMake registers the module
and independent test runner. No complex criteria rewritten.

| Criterion | Behavior |
|---|---|
| C10 | OR over stable notehead families or exact explicit/kit SMuFL glyph; auto (unset note override), normal/x/diamond/slash/triangle/square/circle-x; percussion variant/component fallback and slash/normal automatic families; independent ParenthesizedCriterion (not courtesy accidental). |
| C19 | Own stored visible flag on events, notes, attachments, spanners and swing markings. Not view-hidden staff state or derived presentation; no flag means inapplicable. |
| C11 | GraceKindCriterion OR over acciaccatura/appoggiatura, GracePositionCriterion before/after; positive criteria enable grace candidates (R-166), actual owning group not timing inference. Existing GraceCriterion preserved. |
| C13 | StringNumberCriterion player-facing 1..16 (model tuning limit), convert to stored zero-based index; requires pitched note, owning instrument tuning and valid assignment. |
| C22 | PercussionComponentCriterion literal UTF-8 component names (OR), resolves unpitched note through owning drum kit; variants match their component, never MIDI key, export category or variant name. |

All predicates handle missing/inapplicable data with nullopt, never a match
under negation. Invalid target/empty/malformed values refused before scan.
C19 leaves existing hidden staff permissions unchanged. Component names are
exact, case-sensitive, including non-ASCII; unknown names valid empty result.
The latter policy and one-based string numbers are explicit integration
choices; no new owner decision is blocking headless review.

**Reproduced and fixed:** an after grace at a barline was filtered into the
next bar when using its coincident time rather than its owning cell. A new
two-bar fixture with an after grace on the last event of bar 1 and a before
grace on the first event of bar 2 reproduced the failing assertion. Use
the model ContentIndex's bar for grace locations while preserving ordinary
onset-based bar scope. Both filters now match their owning bar.

## Verification

Direct GNU C++20 -O0, -Wall -Wextra -Wpedantic -Werror Linux compilation of
the base's core/model/snapshots/selection targets (CMake not available),
with unit/test source lists and test-only independent fixture. Results:
- New five-filter suite: **518 assertions passed**. Explicit and default
  noteheads, parenthesized vs courtesy accidental, independently hidden
  note/event/rest/attachment/slur/swing marking, hidden staff scoping,
  four grace kind/position combinations, collisions at same onset and
  barline, length exclusion even when negated, guitar first and sixth
  strings, unset string, invalid values, percussion variant, identical MIDI
  keys for different components, Unicode literal name, OR/AND/negation,
  nonmatching unknown names, invalid UTF-8, navigation and immutable score.
- Existing selection suite: **1,460 assertions passed**.
- Reused Dot's earlier independent test-only runner
  (abdfac727c62826e9f4975d206db69782dd45b24) locally against this branch:
  **65,738 assertions passed**, including 192 bars / 10,752 notes;
  previously failing R-81/R-87 order regression also passed.
- Clean-room guard and PR-tier provenance: 9 passes, 9 expected skips;
  coordinator's pre-existing pin warnings unchanged.

## Remaining integration

No parser/text registry/saved filter UI as assigned; UI should map each
stable identifier to structured values, including all shape-note or custom
SMuFL names. Automatic pitched and slash noteheads match their family,
not an exact font-rendered glyph; exact names match stored or kit-resolved
glyphs. Resolved layout/style/font noteheads are a future presentation
service. Unassigned guitar strings require the tablature fingering resolver
(SPEC-001 R-058), not guessed from pitch. C19 reads model flags, not the
layout's effective appearance. Component name normalization or case matching
can be coordinated with the future registry (literal names now safe);
no global Unicode library introduced. Windows/macOS, sanitizers and full
integration untested locally. Claude reviews, integrates, scans; Astra
continues remaining complex selection criteria. No force-push or merge.
