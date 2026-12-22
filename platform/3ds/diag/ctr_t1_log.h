// The adapter's compact T1 log lines for release builds.
// Included by diag/ctr_m0b.inc in a build with CTRPORT_M0B_T1 alone: CMake sets it for z_battlesplit.c in
// every m0b build with CTRPORT_RELEASE_SOURCE_URL. A lab build never includes this file and its lines are as before.
//
// Every logInfo, logWarn and logError call the adapter's files make (ctr_m0b.inc and the files it includes) prints
// one line in place of its text: the call's file and line, then each argument as a number or a string, in order:
//   T1 ctr_m0b.inc:1101 -3 45 s9:no layers 2 1234
// Signed integers print as signed decimals, unsigned ones (and bool and char) as unsigned decimals, a bit-field of
// either sign as a signed decimal of its 64-bit value (the same digits for every value it holds), a float or double as
// d and its 16 hex digits (the IEEE bits of the double the call passes), and a string
// as s, its length, a colon and its bytes (s- for a null pointer). Nothing else changes: every argument is evaluated
// as the call would, the call runs where it did, at the same level, and its line is written whenever the text line
// would have been. Only the format's text is left out of the binary; tools/compose/t1_codes.py rebuilds it from the
// source at the build's commit and turns a log back into the lab's lines, which the fallback names table
// (tools/analysis/m0b-names-table.tsv) then classes as expected or unexpected, as for a lab log.
#ifndef CTR_T1_LOG_H
#define CTR_T1_LOG_H
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "log.h"

enum { CTR_T1_INFO, CTR_T1_WARN, CTR_T1_ERROR };

// How a call passes its arguments: as the lab's printf-style call does, through "...", each argument at its own
// width (4 bytes, 8 for a double or a 64-bit integer), so a call site costs what the lab's did less its format text.
// A per-call kinds string (static, beside the call) tells the printer each argument's kind:
//   i int32, u uint32, I int64, U uint64, d double, s string.
// Each argument goes through one identity function of its kind's own type, so it reaches "..." at exactly the type
// the printer reads. A bit-field matches no type name in _Generic (GCC gives it its own type), so the default takes
// it as a 64-bit signed integer: every bit-field value fits. A pointer that is not a string has no branch and fails to
// compile (int-conversion), which is wanted: no adapter line prints one.
static inline int32_t ctrT1I(int32_t v) { return v; }
static inline uint32_t ctrT1U(uint32_t v) { return v; }
static inline long long ctrT1IW(long long v) { return v; }
static inline unsigned long long ctrT1UW(unsigned long long v) { return v; }
static inline double ctrT1D(double v) { return v; }
static inline const char* ctrT1S(const char* v) { return v; }
#define CTR_T1_KIND(x) _Generic((x), \
    _Bool: 'u', char: 'u', unsigned char: 'u', unsigned short: 'u', unsigned int: 'u', unsigned long: 'u', \
    unsigned long long: 'U', signed char: 'i', short: 'i', int: 'i', long: 'i', long long: 'I', float: 'd', \
    double: 'd', long double: 'd', char*: 's', const char*: 's', default: 'I'),
#define CTR_T1_VALUE(x) , _Generic((x), \
    _Bool: ctrT1U, char: ctrT1U, unsigned char: ctrT1U, unsigned short: ctrT1U, unsigned int: ctrT1U, \
    unsigned long: ctrT1U, unsigned long long: ctrT1UW, signed char: ctrT1I, short: ctrT1I, int: ctrT1I, long: ctrT1I, \
    long long: ctrT1IW, float: ctrT1D, double: ctrT1D, long double: ctrT1D, char*: ctrT1S, const char*: ctrT1S, \
    default: ctrT1IW)(x)

// One f(x) per argument, up to 48 (the adapter's longest call has 40).
#define CTR_T1_A1(f, x) f(x)
#define CTR_T1_A2(f, x, ...) f(x) CTR_T1_A1(f, __VA_ARGS__)
#define CTR_T1_A3(f, x, ...) f(x) CTR_T1_A2(f, __VA_ARGS__)
#define CTR_T1_A4(f, x, ...) f(x) CTR_T1_A3(f, __VA_ARGS__)
#define CTR_T1_A5(f, x, ...) f(x) CTR_T1_A4(f, __VA_ARGS__)
#define CTR_T1_A6(f, x, ...) f(x) CTR_T1_A5(f, __VA_ARGS__)
#define CTR_T1_A7(f, x, ...) f(x) CTR_T1_A6(f, __VA_ARGS__)
#define CTR_T1_A8(f, x, ...) f(x) CTR_T1_A7(f, __VA_ARGS__)
#define CTR_T1_A9(f, x, ...) f(x) CTR_T1_A8(f, __VA_ARGS__)
#define CTR_T1_A10(f, x, ...) f(x) CTR_T1_A9(f, __VA_ARGS__)
#define CTR_T1_A11(f, x, ...) f(x) CTR_T1_A10(f, __VA_ARGS__)
#define CTR_T1_A12(f, x, ...) f(x) CTR_T1_A11(f, __VA_ARGS__)
#define CTR_T1_A13(f, x, ...) f(x) CTR_T1_A12(f, __VA_ARGS__)
#define CTR_T1_A14(f, x, ...) f(x) CTR_T1_A13(f, __VA_ARGS__)
#define CTR_T1_A15(f, x, ...) f(x) CTR_T1_A14(f, __VA_ARGS__)
#define CTR_T1_A16(f, x, ...) f(x) CTR_T1_A15(f, __VA_ARGS__)
#define CTR_T1_A17(f, x, ...) f(x) CTR_T1_A16(f, __VA_ARGS__)
#define CTR_T1_A18(f, x, ...) f(x) CTR_T1_A17(f, __VA_ARGS__)
#define CTR_T1_A19(f, x, ...) f(x) CTR_T1_A18(f, __VA_ARGS__)
#define CTR_T1_A20(f, x, ...) f(x) CTR_T1_A19(f, __VA_ARGS__)
#define CTR_T1_A21(f, x, ...) f(x) CTR_T1_A20(f, __VA_ARGS__)
#define CTR_T1_A22(f, x, ...) f(x) CTR_T1_A21(f, __VA_ARGS__)
#define CTR_T1_A23(f, x, ...) f(x) CTR_T1_A22(f, __VA_ARGS__)
#define CTR_T1_A24(f, x, ...) f(x) CTR_T1_A23(f, __VA_ARGS__)
#define CTR_T1_A25(f, x, ...) f(x) CTR_T1_A24(f, __VA_ARGS__)
#define CTR_T1_A26(f, x, ...) f(x) CTR_T1_A25(f, __VA_ARGS__)
#define CTR_T1_A27(f, x, ...) f(x) CTR_T1_A26(f, __VA_ARGS__)
#define CTR_T1_A28(f, x, ...) f(x) CTR_T1_A27(f, __VA_ARGS__)
#define CTR_T1_A29(f, x, ...) f(x) CTR_T1_A28(f, __VA_ARGS__)
#define CTR_T1_A30(f, x, ...) f(x) CTR_T1_A29(f, __VA_ARGS__)
#define CTR_T1_A31(f, x, ...) f(x) CTR_T1_A30(f, __VA_ARGS__)
#define CTR_T1_A32(f, x, ...) f(x) CTR_T1_A31(f, __VA_ARGS__)
#define CTR_T1_A33(f, x, ...) f(x) CTR_T1_A32(f, __VA_ARGS__)
#define CTR_T1_A34(f, x, ...) f(x) CTR_T1_A33(f, __VA_ARGS__)
#define CTR_T1_A35(f, x, ...) f(x) CTR_T1_A34(f, __VA_ARGS__)
#define CTR_T1_A36(f, x, ...) f(x) CTR_T1_A35(f, __VA_ARGS__)
#define CTR_T1_A37(f, x, ...) f(x) CTR_T1_A36(f, __VA_ARGS__)
#define CTR_T1_A38(f, x, ...) f(x) CTR_T1_A37(f, __VA_ARGS__)
#define CTR_T1_A39(f, x, ...) f(x) CTR_T1_A38(f, __VA_ARGS__)
#define CTR_T1_A40(f, x, ...) f(x) CTR_T1_A39(f, __VA_ARGS__)
#define CTR_T1_A41(f, x, ...) f(x) CTR_T1_A40(f, __VA_ARGS__)
#define CTR_T1_A42(f, x, ...) f(x) CTR_T1_A41(f, __VA_ARGS__)
#define CTR_T1_A43(f, x, ...) f(x) CTR_T1_A42(f, __VA_ARGS__)
#define CTR_T1_A44(f, x, ...) f(x) CTR_T1_A43(f, __VA_ARGS__)
#define CTR_T1_A45(f, x, ...) f(x) CTR_T1_A44(f, __VA_ARGS__)
#define CTR_T1_A46(f, x, ...) f(x) CTR_T1_A45(f, __VA_ARGS__)
#define CTR_T1_A47(f, x, ...) f(x) CTR_T1_A46(f, __VA_ARGS__)
#define CTR_T1_A48(f, x, ...) f(x) CTR_T1_A47(f, __VA_ARGS__)
#define CTR_T1_PICK(_1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11, _12, _13, _14, _15, _16, _17, _18, _19, _20, _21, _22, \
    _23, _24, _25, _26, _27, _28, _29, _30, _31, _32, _33, _34, _35, _36, _37, _38, _39, _40, _41, _42, _43, _44, _45, \
    _46, _47, _48, _49, name, ...) name
// A 49th argument picks the guard, which does not exist: the call fails to compile rather than lose an argument.
#define CTR_T1_ARGS(f, ...) CTR_T1_PICK(__VA_ARGS__, CTR_T1_TOO_MANY_ARGUMENTS, CTR_T1_A48, CTR_T1_A47, CTR_T1_A46, \
    CTR_T1_A45, CTR_T1_A44, CTR_T1_A43, CTR_T1_A42, CTR_T1_A41, CTR_T1_A40, CTR_T1_A39, CTR_T1_A38, CTR_T1_A37, \
    CTR_T1_A36, CTR_T1_A35, CTR_T1_A34, CTR_T1_A33, CTR_T1_A32, CTR_T1_A31, CTR_T1_A30, CTR_T1_A29, CTR_T1_A28, \
    CTR_T1_A27, CTR_T1_A26, CTR_T1_A25, CTR_T1_A24, CTR_T1_A23, CTR_T1_A22, CTR_T1_A21, CTR_T1_A20, CTR_T1_A19, \
    CTR_T1_A18, CTR_T1_A17, CTR_T1_A16, CTR_T1_A15, CTR_T1_A14, CTR_T1_A13, CTR_T1_A12, CTR_T1_A11, CTR_T1_A10, \
    CTR_T1_A9, CTR_T1_A8, CTR_T1_A7, CTR_T1_A6, CTR_T1_A5, CTR_T1_A4, CTR_T1_A3, CTR_T1_A2, CTR_T1_A1)(f, __VA_ARGS__)

// The line, written through the level's own call (the platform log adds the level's mark as for any line). Beside
// the adapter's cold code (its M0B_COLD section), but not marked cold: the callers' code keeps the lab build's shape.
static __attribute__((noinline, section(".text.compose_cold"))) void ctrT1Say(int level, const char* file, int line,
                                                                             const char* kinds, ...) {
    char text[640]; // the longest call (40 numbers) fits; the platform log's own line is 1024 bytes
    size_t n = (size_t) snprintf(text, sizeof text, "%s:%d", file, line);
    va_list ap;
    va_start(ap, kinds);
    for (; *kinds && n < sizeof text; kinds++) {
        size_t room = sizeof text - n;
        int wrote;
        if (*kinds == 'i') {
            wrote = snprintf(text + n, room, " %ld", (long) va_arg(ap, int32_t));
        } else if (*kinds == 'u') {
            wrote = snprintf(text + n, room, " %lu", (unsigned long) va_arg(ap, uint32_t));
        } else if (*kinds == 'I') {
            wrote = snprintf(text + n, room, " %lld", va_arg(ap, long long));
        } else if (*kinds == 'U') {
            wrote = snprintf(text + n, room, " %llu", va_arg(ap, unsigned long long));
        } else if (*kinds == 'd') {
            double d = va_arg(ap, double);
            uint64_t bits;
            memcpy(&bits, &d, sizeof bits);
            wrote = snprintf(text + n, room, " d%016llx", (unsigned long long) bits);
        } else {
            const char* s = va_arg(ap, const char*);
            wrote = s == NULL ? snprintf(text + n, room, " s-")
                              : snprintf(text + n, room, " s%u:%s", (unsigned) strlen(s), s);
        }
        n += wrote > 0 ? (size_t) wrote : 0;
    }
    va_end(ap);
    // A line longer than the buffer ends at its last byte; the decoder sees the cut from a string's length or a
    // missing argument and says so.
    if (level == CTR_T1_WARN) logWarn("%s\n", text);
    else if (level == CTR_T1_ERROR) logError("%s\n", text);
    else logInfo("%s\n", text);
}

// The adapter's calls: the format (the first argument) is not used, so its text is not in the binary. The file's name
// is passed as "T1 <name>", one string per file in the object, which tools/compose/t1_codes.py check reads: a file
// its table does not walk would write codes no decoder knows. The kinds string is a constant (_Generic does not
// evaluate its operand), one per call. A file whose constants belong in its own section (ctr_m0b_twocam.inc, the
// cameras') redefines CTR_T1_RO (the kinds strings' attributes) and CTR_T1_FILE (its "T1 <name>" string) around its
// calls and puts both back after them.
#define CTR_T1_RO
#define CTR_T1_FILE ("T1 " __FILE_NAME__)
#define CTR_T1_LOG(level, format, ...) ctrT1Say((level), CTR_T1_FILE, __LINE__, \
    ({ static const char ctrT1Kinds_[] CTR_T1_RO = { __VA_OPT__(CTR_T1_ARGS(CTR_T1_KIND, __VA_ARGS__)) 0 }; ctrT1Kinds_; }) \
    __VA_OPT__(CTR_T1_ARGS(CTR_T1_VALUE, __VA_ARGS__)))
#endif
