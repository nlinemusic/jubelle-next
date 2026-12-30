# REF-001 / E29: C++ ranges, iterator pairs and begin/end

## Summary
The C++ standard library describes a sequence by an iterator to its first element and an iterator one past its last element (a half-open range, written [first, last)); an empty range has first equal to last. Algorithms take such pairs (or, since C++20, a range object), loops advance with `++` and compare with `!=` against the end, and a type becomes usable in a range-based `for` loop by providing `begin` and `end` (as members or found by argument-dependent lookup).

## Established conventions (X3) and standard requirements (X1)
- **E29-C1 (X3):** parameters ordered first then last; half-open interpretation. ISO/IEC 14882 [iterator.requirements.general]. *(Narrowed by R-REFSET-001: returning `last` for "not found" moved to E29-O7.)* Status: `citable` (REF-002).
- **E29-C2 (X1):** the member or free-function names `begin` and `end` (and `cbegin`, `cend`, `size`, `data`, `empty`, `value_type`, `iterator`, `const_iterator`, `difference_type`, `iterator_category` and the other names that a standard facility looks up) where the code would not work with the standard facility otherwise. [stmt.ranged], [iterator.traits], [range.access], [container.requirements]. Status: `citable` (REF-002).
- **E29-C3 (X3):** an iterator loop from first to last and the range-based `for` loop as the language's ordinary forms (bounded by R-143: the syntax only, never the loop body or the routine around it). The comparison (`!=` or `<`) and increment (prefix or postfix) forms are E29-O4 unless the iterator category allows only one (then X1) *(narrowed by R-REFSET-001)*. Status: `citable` (REF-002).

## Optional choices (always counted)
- **E29-O1** Names of the user's own range types, iterator classes, and of parameters other than the conventional `first`/`last` (and whether those are used at all; using `begin`/`end` as parameter names is a choice).
- **E29-O2** Whether an API takes an iterator pair, a pointer and length, a `std::span`, a C++20 range, or a container reference.
- **E29-O3** Iterator category provided (forward, bidirectional, random access, contiguous) beyond what the quoted text requires; which operators are implemented; sentinel types.
- **E29-O4** Prefix versus postfix increment, `!=` versus `<` in hand-written loops (where both work), index loops instead of iterators.
- **E29-O5** Member versus free `begin`/`end`; const overloads; `noexcept` and `[[nodiscard]]` placement.
- **E29-O6** The layout and member order of an iterator or range class, and helper boundaries.
- **E29-O7** *(was part of E29-C1; moved by R-REFSET-001)* Returning `last` (or the end iterator) to signal "not found" from the code's own function: an error policy (compare E03-O4, E33-O3). The standard library's algorithms do this, but that does not fix the policy of a user's function. Calling a standard algorithm that returns `last` is X1.

## Citations
- ISO/IEC 14882:2020, *Programming languages — C++*: [iterator.requirements.general] (ranges denoted by a pair of iterators; past-the-end values), [stmt.ranged] (range-based for), [range.access] (`std::ranges::begin`, `end`), [iterator.traits], [container.requirements.general]. Public working draft: https://eel.is/c++draft/ [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) working draft at commit 52a6c452: [iterator.requirements.general] 24.3.1 for E29-C1; [stmt.ranged] 8.6.5, [range.access] 25.3, [iterator.traits] 24.3.2.3, [container.reqmts] 23.2.2.2 (the general clause's requirements table is now under this stable name) for E29-C2; [stmt.ranged] (its equivalent form is the begin-to-end iterator loop) for E29-C3 (A-REFSET-002, 30 Dec 2026; see VERIFY-1) *(stable names checked by R-REFSET-001 against the public draft source, https://github.com/cplusplus/draft)*
- B. Stroustrup, *The C++ Programming Language*, 4th ed., Addison-Wesley, 2013, §4.5 (algorithms: sequences given by begin/end pairs) and §33.1 (iterator model). [verify citation] paid-only (OD-930: not relied on)
