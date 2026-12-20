/* safecpp_zstd.h -- freestanding safecpp C++23 safety primitives for zstd
 *
 * Bridges rutlang-ai/safecpp (range_int, checked_arithmetic, byte_span, trap)
 * into zstd's core C++23 codec. Zero C++ stdlib runtime dependencies,
 * no exceptions, no RTTI.
 */

#ifndef ZSTD_COMMON_SAFECPP_ZSTD_H_
#define ZSTD_COMMON_SAFECPP_ZSTD_H_

#if defined(__cplusplus) && defined(ZSTD_USE_SAFECPP)

#include "safecpp/byte_span.h"
#include "safecpp/checked_arithmetic.h"
#include "safecpp/checked_index_range.h"
#include "safecpp/integer_conversion.h"
#include "safecpp/integer_types.h"
#include "safecpp/modular_int.h"
#include "safecpp/range_int.h"
#include "safecpp/trap.h"

#include <stddef.h>
#include <stdint.h>

namespace zstd_safe {

using safecpp::i32;
using safecpp::i64;
using safecpp::u16;
using safecpp::u32;
using safecpp::u64;
using safecpp::u8;

using safecpp::add_overflow;
using safecpp::mul_overflow;
using safecpp::range_constant;
using safecpp::range_int;
using safecpp::sub_overflow;

// Bounded Zstd RFC 8878 parameters.
using FseTableLog = range_int<0, 16>;   // 0..15 (FSE_MAX_TABLELOG = 15)
using HufTableLog = range_int<1, 13>;   // 1..12 (HUF_TABLELOG_MAX = 12)
using WindowLog = range_int<10, 32>;    // 10..31

[[nodiscard, gnu::always_inline]] inline bool checked_mul_size(size_t a,
                                                               size_t b,
                                                               size_t* out) noexcept {
    return !mul_overflow(a, b, out);
}

[[nodiscard, gnu::always_inline]] inline bool checked_add_size(size_t a,
                                                               size_t b,
                                                               size_t* out) noexcept {
    return !add_overflow(a, b, out);
}

[[nodiscard, gnu::always_inline]] inline bool checked_sub_size(size_t a,
                                                               size_t b,
                                                               size_t* out) noexcept {
    return !sub_overflow(a, b, out);
}

[[nodiscard, gnu::always_inline]] constexpr bool range_within(size_t offset,
                                                              size_t count,
                                                              size_t capacity) noexcept {
    size_t end = 0;
    return !add_overflow(offset, count, &end) && end <= capacity;
}

template <typename T>
[[nodiscard, gnu::always_inline]] constexpr T& checked_at(T* base,
                                                          size_t capacity,
                                                          size_t index) noexcept {
    if (base == nullptr || index >= capacity) {
        SAFECPP_TRAP("zstd checked_at index out of bounds");
    }
    return base[index];
}

[[nodiscard, gnu::always_inline]] inline bool ptr_within(const void* base,
                                                         size_t capacity,
                                                         const void* ptr,
                                                         size_t len) noexcept {
    return safecpp::byte_span_within(
        static_cast<const char*>(base), capacity, static_cast<const char*>(ptr), len);
}

}  // namespace zstd_safe

#endif /* __cplusplus && ZSTD_USE_SAFECPP */

#endif /* ZSTD_COMMON_SAFECPP_ZSTD_H_ */
