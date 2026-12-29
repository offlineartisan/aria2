/* <!-- copyright */
/*
 * aria2 - The high speed download utility
 *
 * Copyright (C) 2009 Tatsuhiro Tsujikawa
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA
 *
 * In addition, as a special exception, the copyright holders give
 * permission to link the code of portions of this program with the
 * OpenSSL library under certain conditions as described in each
 * individual source file, and distribute linked combinations
 * including the two.
 * You must obey the GNU General Public License in all respects
 * for all of the code used other than OpenSSL.  If you modify
 * file(s) with this exception, you may extend this exception to your
 * version of the file(s), but you are not obligated to do so.  If you
 * do not wish to do so, delete this exception statement from your
 * version.  If you delete this exception statement from all source
 * files in the program, then also delete it here.
 */
/* copyright --> */
#ifndef D_BITFIELD_H
#define D_BITFIELD_H

#include "common.h"

#include <cassert>
#include <climits>
#include <cstdlib>
#include <cstring>
#include <type_traits>
#include <vector>

#include "array_fun.h"
#include "util.h"

namespace aria2 {

namespace bitfield {

// Returns the bit mask for the last byte. For example, nbits = 9,
// then 0x80u is returned. nbits = 12, then 0xf0u is returned.
inline unsigned char lastByteMask(size_t nbits)
{
  if (nbits == 0) {
    return 0;
  }
  unsigned int s = static_cast<unsigned int>(nbits % 8);
  return s == 0 ? 0xffu : static_cast<unsigned char>(0xff00u >> s);
}

// Returns true if index-th bits is set. Otherwise returns false.
template <typename Array>
inline bool test(const Array& bitfield, size_t nbits, size_t index)
{
  assert(index < nbits);
  unsigned char mask = 128 >> (index % 8);
  return (bitfield[index / 8] & mask) != 0;
}

inline size_t countBit32(uint32_t n)
{
#if (defined(__GNUC__) || defined(__clang__)) &&                               \
    (defined(__POPCNT__) || defined(__aarch64__) || defined(__arm64__))
  return static_cast<size_t>(__builtin_popcount(n));
#else
  n -= (n >> 1) & 0x55555555u;
  n = (n & 0x33333333u) + ((n >> 2) & 0x33333333u);
  return static_cast<size_t>((((n + (n >> 4)) & 0x0f0f0f0fu) * 0x01010101u) >>
                             24);
#endif
}

namespace detail {

inline size_t countBit8(unsigned char v)
{
#if (defined(__GNUC__) || defined(__clang__)) &&                               \
    (defined(__POPCNT__) || defined(__aarch64__) || defined(__arm64__))
  return static_cast<size_t>(__builtin_popcount(static_cast<unsigned int>(v)));
#else
  unsigned int x = v;
  x -= (x >> 1) & 0x55u;
  x = (x & 0x33u) + ((x >> 2) & 0x33u);
  return static_cast<size_t>((x + (x >> 4)) & 0x0fu);
#endif
}

inline uint64_t bytePopcount64(uint64_t v)
{
  v -= (v >> 1) & UINT64_C(0x5555555555555555);
  v = (v & UINT64_C(0x3333333333333333)) +
      ((v >> 2) & UINT64_C(0x3333333333333333));
  return (v + (v >> 4)) & UINT64_C(0x0f0f0f0f0f0f0f0f);
}

inline size_t hsumBytes64(uint64_t acc)
{
  uint64_t s16 = (acc & UINT64_C(0x00ff00ff00ff00ff)) +
                 ((acc >> 8) & UINT64_C(0x00ff00ff00ff00ff));
  return static_cast<size_t>((s16 * UINT64_C(0x0001000100010001)) >> 48);
}

inline size_t countBit64(uint64_t v)
{
#if (defined(__GNUC__) || defined(__clang__)) &&                               \
    (defined(__POPCNT__) || defined(__aarch64__) || defined(__arm64__))
  return static_cast<size_t>(__builtin_popcountll(v));
#else
  return static_cast<size_t>(
      (bytePopcount64(v) * UINT64_C(0x0101010101010101)) >> 56);
#endif
}

inline uint64_t byteSwap64(uint64_t v)
{
#if defined(__GNUC__) || defined(__clang__)
  return __builtin_bswap64(v);
#else
  return ((v & UINT64_C(0x00000000000000ff)) << 56) |
         ((v & UINT64_C(0x000000000000ff00)) << 40) |
         ((v & UINT64_C(0x0000000000ff0000)) << 24) |
         ((v & UINT64_C(0x00000000ff000000)) << 8) |
         ((v & UINT64_C(0x000000ff00000000)) >> 8) |
         ((v & UINT64_C(0x0000ff0000000000)) >> 24) |
         ((v & UINT64_C(0x00ff000000000000)) >> 40) |
         ((v & UINT64_C(0xff00000000000000)) >> 56);
#endif
}

inline uint64_t wordToBigEndian64(uint64_t v)
{
#if defined(WORDS_BIGENDIAN) ||                                                \
    (defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) &&               \
     __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
  return v;
#elif defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) &&           \
    __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
  return byteSwap64(v);
#else
  const unsigned char* p = reinterpret_cast<const unsigned char*>(&v);
  return (static_cast<uint64_t>(p[0]) << 56) |
         (static_cast<uint64_t>(p[1]) << 48) |
         (static_cast<uint64_t>(p[2]) << 40) |
         (static_cast<uint64_t>(p[3]) << 32) |
         (static_cast<uint64_t>(p[4]) << 24) |
         (static_cast<uint64_t>(p[5]) << 16) |
         (static_cast<uint64_t>(p[6]) << 8) | static_cast<uint64_t>(p[7]);
#endif
}

inline size_t clz64(uint64_t v)
{
  assert(v != 0);
#if defined(__GNUC__) || defined(__clang__)
  return static_cast<size_t>(__builtin_clzll(v)) -
         (sizeof(unsigned long long) * CHAR_BIT - 64);
#else
  size_t n = 0;
  if ((v & UINT64_C(0xffffffff00000000)) == 0) {
    n += 32;
    v <<= 32;
  }
  if ((v & UINT64_C(0xffff000000000000)) == 0) {
    n += 16;
    v <<= 16;
  }
  if ((v & UINT64_C(0xff00000000000000)) == 0) {
    n += 8;
    v <<= 8;
  }
  if ((v & UINT64_C(0xf000000000000000)) == 0) {
    n += 4;
    v <<= 4;
  }
  if ((v & UINT64_C(0xc000000000000000)) == 0) {
    n += 2;
    v <<= 2;
  }
  if ((v & UINT64_C(0x8000000000000000)) == 0) {
    n += 1;
  }
  return n;
#endif
}

inline size_t clz8(unsigned char v)
{
  assert(v != 0);
#if defined(__GNUC__) || defined(__clang__)
  return static_cast<size_t>(__builtin_clz(static_cast<unsigned int>(v))) -
         (sizeof(unsigned int) * CHAR_BIT - 8);
#else
  size_t n = 0;
  if ((v & 0xf0u) == 0) {
    n += 4;
    v = static_cast<unsigned char>(v << 4);
  }
  if ((v & 0xc0u) == 0) {
    n += 2;
    v = static_cast<unsigned char>(v << 2);
  }
  if ((v & 0x80u) == 0) {
    n += 1;
  }
  return n;
#endif
}

template <typename Array, typename Enable = void> struct Word64Loader {
  static inline uint64_t load(const Array& a, size_t offset)
  {
    unsigned char buf[8];
    for (size_t k = 0; k < 8; ++k) {
      buf[k] = static_cast<unsigned char>(a[offset + k]);
    }
    uint64_t v;
    std::memcpy(&v, buf, sizeof(v));
    return v;
  }
};

template <> struct Word64Loader<const unsigned char*> {
  static inline uint64_t load(const unsigned char* p, size_t offset)
  {
    uint64_t v;
    std::memcpy(&v, p + offset, sizeof(v));
    return v;
  }
};

template <> struct Word64Loader<unsigned char*> {
  static inline uint64_t load(const unsigned char* p, size_t offset)
  {
    return Word64Loader<const unsigned char*>::load(p, offset);
  }
};

template <size_t N> struct Word64Loader<unsigned char[N]> {
  static inline uint64_t load(const unsigned char (&a)[N], size_t offset)
  {
    return Word64Loader<const unsigned char*>::load(a, offset);
  }
};

template <size_t N> struct Word64Loader<array_wrapper<unsigned char, N>> {
  static inline uint64_t load(const array_wrapper<unsigned char, N>& a,
                              size_t offset)
  {
    return Word64Loader<const unsigned char*>::load(
        static_cast<const unsigned char*>(a), offset);
  }
};

template <> struct Word64Loader<std::vector<unsigned char>> {
  static inline uint64_t load(const std::vector<unsigned char>& v,
                              size_t offset)
  {
    return Word64Loader<const unsigned char*>::load(v.data(), offset);
  }
};

template <typename T>
struct Word64Loader<
    expr::Array<T>,
    typename std::enable_if<std::is_same<typename std::remove_cv<T>::type,
                                         unsigned char>::value>::type> {
  static inline uint64_t load(const expr::Array<T>& a, size_t offset)
  {
    return Word64Loader<const unsigned char*>::load(a.t, offset);
  }
};

template <typename Arg, typename T>
struct Word64Loader<
    expr::UnExpr<Arg, expr::bit_neg<T>>,
    typename std::enable_if<std::is_same<typename std::remove_cv<T>::type,
                                         unsigned char>::value>::type> {
  static inline uint64_t load(const expr::UnExpr<Arg, expr::bit_neg<T>>& e,
                              size_t offset)
  {
    return ~Word64Loader<typename std::remove_cv<Arg>::type>::load(e.arg,
                                                                   offset);
  }
};

template <typename L, typename R, typename T>
struct Word64Loader<
    expr::BinExpr<L, R, std::bit_and<T>>,
    typename std::enable_if<std::is_same<typename std::remove_cv<T>::type,
                                         unsigned char>::value>::type> {
  static inline uint64_t load(const expr::BinExpr<L, R, std::bit_and<T>>& e,
                              size_t offset)
  {
    return Word64Loader<typename std::remove_cv<L>::type>::load(e.lhs, offset) &
           Word64Loader<typename std::remove_cv<R>::type>::load(e.rhs, offset);
  }
};

template <typename L, typename R, typename T>
struct Word64Loader<
    expr::BinExpr<L, R, std::bit_or<T>>,
    typename std::enable_if<std::is_same<typename std::remove_cv<T>::type,
                                         unsigned char>::value>::type> {
  static inline uint64_t load(const expr::BinExpr<L, R, std::bit_or<T>>& e,
                              size_t offset)
  {
    return Word64Loader<typename std::remove_cv<L>::type>::load(e.lhs, offset) |
           Word64Loader<typename std::remove_cv<R>::type>::load(e.rhs, offset);
  }
};

template <typename Array>
inline uint64_t loadWord64(const Array& a, size_t offset)
{
  return Word64Loader<typename std::remove_cv<Array>::type>::load(a, offset);
}

template <typename Array>
inline size_t countSetBitImpl(const Array& bitfield, size_t nbits)
{
  if (nbits == 0) {
    return 0;
  }
  const size_t fullBytes = nbits / 8;
  size_t count = 0;
  size_t i = 0;
#if (defined(__GNUC__) || defined(__clang__)) &&                               \
    (defined(__POPCNT__) || defined(__aarch64__) || defined(__arm64__))
  for (; i + 32 <= fullBytes; i += 32) {
    count += countBit64(loadWord64(bitfield, i)) +
             countBit64(loadWord64(bitfield, i + 8)) +
             countBit64(loadWord64(bitfield, i + 16)) +
             countBit64(loadWord64(bitfield, i + 24));
  }
#else
  // Batch up to 7 iterations of 4 words (28 * 8 = 224 <= 255 per byte lane)
  // before horizontal reduction to prevent 8-bit lane overflow.
  while (i + 32 <= fullBytes) {
    size_t batchBlocks = (fullBytes - i) / 32;
    if (batchBlocks > 7) {
      batchBlocks = 7;
    }
    uint64_t acc = 0;
    for (size_t b = 0; b < batchBlocks; ++b, i += 32) {
      acc += bytePopcount64(loadWord64(bitfield, i)) +
             bytePopcount64(loadWord64(bitfield, i + 8)) +
             bytePopcount64(loadWord64(bitfield, i + 16)) +
             bytePopcount64(loadWord64(bitfield, i + 24));
    }
    count += hsumBytes64(acc);
  }
#endif
  for (; i + 8 <= fullBytes; i += 8) {
    count += countBit64(loadWord64(bitfield, i));
  }
  for (; i < fullBytes; ++i) {
    count += countBit8(static_cast<unsigned char>(bitfield[i]));
  }
  if ((nbits % 8) != 0) {
    unsigned char last =
        static_cast<unsigned char>(bitfield[fullBytes]) & lastByteMask(nbits);
    count += countBit8(last);
  }
  return count;
}

} // namespace detail

// Counts set bit in bitfield.
inline size_t countSetBit(const unsigned char* bitfield, size_t nbits)
{
  return detail::countSetBitImpl(bitfield, nbits);
}

// Counts set bit in bitfield. Accepts array template expressions as bitfield.
template <typename Array>
size_t countSetBitSlow(const Array& bitfield, size_t nbits)
{
  return detail::countSetBitImpl(bitfield, nbits);
}

void flipBit(unsigned char* data, size_t length, size_t bitIndex);

// Stores first set bit index of bitfield to index.  bitfield contains
// nbits. Returns true if set bit is found. Otherwise returns false.
template <typename Array>
bool getFirstSetBitIndex(size_t& index, const Array& bitfield, size_t nbits)
{
  if (nbits == 0) {
    return false;
  }
  const size_t fullBytes = nbits / 8;
  size_t i = 0;
  for (; i + 8 <= fullBytes; i += 8) {
    uint64_t v = detail::loadWord64(bitfield, i);
    if (v != 0) {
      index = i * 8 + detail::clz64(detail::wordToBigEndian64(v));
      return true;
    }
  }
  for (; i < fullBytes; ++i) {
    unsigned char v = static_cast<unsigned char>(bitfield[i]);
    if (v != 0) {
      index = i * 8 + detail::clz8(v);
      return true;
    }
  }
  if ((nbits % 8) != 0) {
    unsigned char last =
        static_cast<unsigned char>(bitfield[fullBytes]) & lastByteMask(nbits);
    if (last != 0) {
      index = fullBytes * 8 + detail::clz8(last);
      return true;
    }
  }
  return false;
}

// Appends first at most n set bit index in bitfield to out.  bitfield
// contains nbits bits.  Returns the number of appended bit indexes.
template <typename Array, typename OutputIterator>
size_t getFirstNSetBitIndex(OutputIterator out, size_t n, const Array& bitfield,
                            size_t nbits)
{
  if (n == 0 || nbits == 0) {
    return 0;
  }
  const size_t fullBytes = nbits / 8;
  size_t rem = n;
  size_t i = 0;
  for (; i + 8 <= fullBytes; i += 8) {
    uint64_t v = detail::loadWord64(bitfield, i);
    if (v == 0) {
      continue;
    }
    uint64_t w = detail::wordToBigEndian64(v);
    size_t base = i * 8;
    do {
      size_t b = detail::clz64(w);
      *out++ = base + b;
      if (--rem == 0) {
        return n;
      }
      w ^= UINT64_C(1) << (63 - b);
    } while (w != 0);
  }
  for (; i < fullBytes; ++i) {
    unsigned char v = static_cast<unsigned char>(bitfield[i]);
    if (v == 0) {
      continue;
    }
    size_t base = i * 8;
    do {
      size_t b = detail::clz8(v);
      *out++ = base + b;
      if (--rem == 0) {
        return n;
      }
      v = static_cast<unsigned char>(v ^ (0x80u >> b));
    } while (v != 0);
  }
  if ((nbits % 8) != 0) {
    unsigned char last =
        static_cast<unsigned char>(bitfield[fullBytes]) & lastByteMask(nbits);
    if (last != 0) {
      size_t base = fullBytes * 8;
      do {
        size_t b = detail::clz8(last);
        *out++ = base + b;
        if (--rem == 0) {
          return n;
        }
        last = static_cast<unsigned char>(last ^ (0x80u >> b));
      } while (last != 0);
    }
  }
  return n - rem;
}

} // namespace bitfield

} // namespace aria2

#endif // D_BITFIELD_H
