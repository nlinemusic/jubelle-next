# REF-001 / E31: RAII (resource acquisition is initialisation) and the rule of zero/five

## Summary
In C++ a resource (memory, a file, a lock, a handle) is tied to an object's lifetime: the constructor acquires it and the destructor releases it, so release happens on every exit path, including exceptions. Standard handles (`std::unique_ptr`, `std::shared_ptr`, `std::lock_guard`, `std::scoped_lock`, `std::fstream`, containers) do this already; a class that owns resources only through such members needs no user-written copy, move or destructor ("rule of zero"); a class that writes one of them usually writes or deletes all five.

## Established conventions (X3) and standard requirements (X1)
- **E31-C1 (X3):** acquisition in a constructor and release in the destructor. Core Guidelines R.1, E.6; Stroustrup §13.3. *(Narrowed by R-REFSET-001: "using a standard handle" is E31-O2 and "deleting copy operations of a unique owner" is E31-O5, because C.21 requires defining or deleting all five but leaves which; both were also listed as optional, a contradiction.)*
- **E31-C2 (X1):** the signatures of special member functions as the language fixes them (`T(const T&)`, `T(T&&)`, `T& operator=(const T&)`, `T& operator=(T&&)`, `~T()`); `noexcept` on any of them is not fixed by the language and is counted (E31-O5) *(narrowed by R-REFSET-001)*, and the members a standard facility requires (for example `lock`/`unlock` for `std::lock_guard`).

## Optional choices (always counted)
- **E31-O1** Names of the handle class, its members and its helper functions (`release`, `reset`, `get`, `close`, `Guard`, `ScopeExit`).
- **E31-O2** A custom handle class versus `std::unique_ptr` with a custom deleter versus a scope-exit helper; the deleter's form.
- **E31-O3** Moved-from state (null, sentinel value and its value), self-assignment handling, swap-based assignment.
- **E31-O4** Error handling when acquisition fails (throw, invalid state checked by `explicit operator bool`, factory returning optional/expected), and when release fails.
- **E31-O5** Which special members are defaulted, deleted or written; member order and layout.
- **E31-O6** Extra API (`release`, `get`, `operator*`, implicit conversions) beyond what the quoted text requires.

## Citations
- B. Stroustrup, *The C++ Programming Language*, 4th ed., Addison-Wesley, 2013, §13.3 "Resource Management" and §17.6 (generating default operations). [verify citation] paid-only (OD-930: not relied on)
- B. Stroustrup, H. Sutter (eds.), *C++ Core Guidelines*: R.1 "Manage resources automatically using resource handles and RAII", E.6 "Use RAII to prevent leaks", C.20 "If you can avoid defining default operations, do", C.21 "If you define or =delete any copy, move, or destructor function, define or =delete them all". https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines [verify citation]
- ISO/IEC 14882:2020, [class.copy.ctor], [class.dtor], [unique.ptr], [thread.lock.guard]. https://eel.is/c++draft/ *(stable names checked by R-REFSET-001 against the public draft source, https://github.com/cplusplus/draft)*
