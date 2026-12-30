# REF-001 / E30: C++ error-reporting styles (exceptions, optional, expected, error codes)

## Summary
C++ code reports failure in a few established ways: throwing an exception; returning `std::optional<T>` (empty when there is no value); returning `std::expected<T, E>` (C++23) holding either a value or an error; returning an error code (an enumeration, `std::error_code`, an integer) with results through out parameters; or a status object. The C++ Core Guidelines recommend exceptions for failures to perform a required task and discourage error codes passed through out parameters, but accept other styles where exceptions are not used.

## Established conventions (X3) and standard requirements (X1)
- **E30-C1 (X1):** the names and semantics of standard types and their members used as specified (`std::optional`, `has_value`, `value`, `value_or`, `std::nullopt`; `std::expected`, `std::unexpected`, `error`; `std::error_code`, `std::errc`; standard exception classes). [optional], [expected], [syserr].
- **E30-C2 (X1):** the error policy when the quoted text states it (for example "reports an error to the caller without throwing").

## Optional choices (always counted)
- **E30-O1** Which style is used when the quoted text does not say. Two sides using the same one of these styles share a counted choice (CT-3 (e)); following a Core Guideline does not make a style required (the Guidelines allow several).
- **E30-O2** The error type: its name, its enumerators and their order and values, its category, messages and message wording.
- **E30-O3** Which conditions are treated as errors, and what is returned in each (empty, default value, partial result, sentinel such as −1).
- **E30-O4** Exception classes thrown, their names, base classes and what they carry.
- **E30-O5** Out-parameter versus return-value placement of results; `[[nodiscard]]`; `noexcept` choices.
- **E30-O6** Assertions and contracts used for some conditions and not others.
- **E30-O7** Helper boundaries (validation helpers, error-construction helpers, macros).

## Citations
- ISO/IEC 14882:2020, [optional]; [syserr] (`std::error_code`). ISO/IEC 14882:2024, [expected]. https://eel.is/c++draft/optional , https://eel.is/c++draft/expected *(stable names checked by R-REFSET-001 against the public draft source, https://github.com/cplusplus/draft)*
- B. Stroustrup, H. Sutter (eds.), *C++ Core Guidelines*, Standard C++ Foundation, living document (cite the commit or date of the copy held with the set): I.10 "Use exceptions to signal a failure to perform a required task", E.2 "Throw an exception to signal that a function can't perform its assigned task", E.3 "Use exceptions for error handling only", F.20 "For 'out' output values, prefer return values to output parameters", F.21 "To return multiple 'out' values, prefer returning a struct", E.25–E.27 (if you can't throw exceptions) and E.28 "Avoid error handling based on global state (e.g. `errno`)". https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines *(titles checked by R-REFSET-001 against the guidelines' public source, https://github.com/isocpp/CppCoreGuidelines , December 2026; F.21 title and E.28 corrected)*
