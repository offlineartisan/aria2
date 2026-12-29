#include "bitfield.h"

#include <iterator>
#include <vector>

#include <cppunit/extensions/HelperMacros.h>

#include "TimerA2.h"
#include "array_fun.h"

namespace aria2 {

class bitfieldTest : public CppUnit::TestFixture {

  CPPUNIT_TEST_SUITE(bitfieldTest);
  CPPUNIT_TEST(testTest);
  CPPUNIT_TEST(testCountBit32);
  CPPUNIT_TEST(testCountSetBit);
  CPPUNIT_TEST(testCountSetBitWordBoundaries);
  CPPUNIT_TEST(testLastByteMask);
  CPPUNIT_TEST(testGetFirstSetBitIndex);
  CPPUNIT_TEST(testGetFirstNSetBitIndex);
  CPPUNIT_TEST_SUITE_END();

private:
public:
  void testTest();
  void testCountBit32();
  void testCountSetBit();
  void testCountSetBitWordBoundaries();
  void testLastByteMask();
  void testGetFirstSetBitIndex();
  void testGetFirstNSetBitIndex();
};

CPPUNIT_TEST_SUITE_REGISTRATION(bitfieldTest);

void bitfieldTest::testTest()
{
  unsigned char bitfield[] = {0xaa};

  CPPUNIT_ASSERT(bitfield::test(bitfield, 8, 0));
  CPPUNIT_ASSERT(!bitfield::test(bitfield, 8, 1));
}

void bitfieldTest::testCountBit32()
{
  CPPUNIT_ASSERT_EQUAL((size_t)0, bitfield::countBit32(0));
  CPPUNIT_ASSERT_EQUAL((size_t)1, bitfield::countBit32(1));
  CPPUNIT_ASSERT_EQUAL((size_t)1, bitfield::countBit32(0x80000000u));
  CPPUNIT_ASSERT_EQUAL((size_t)16, bitfield::countBit32(0x55555555u));
  CPPUNIT_ASSERT_EQUAL((size_t)16, bitfield::countBit32(0xaaaaaaaau));
  CPPUNIT_ASSERT_EQUAL((size_t)32, bitfield::countBit32(UINT32_MAX));
  CPPUNIT_ASSERT_EQUAL((size_t)8, bitfield::countBit32(255));
  for (unsigned int b = 0; b < 32; ++b) {
    CPPUNIT_ASSERT_EQUAL((size_t)1, bitfield::countBit32(1u << b));
  }
}

void bitfieldTest::testCountSetBit()
{
  unsigned char bitfield[] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xf9};
  // (nbits+7)/8 == 0 && nbits%32 == 0
  CPPUNIT_ASSERT_EQUAL((size_t)62, bitfield::countSetBit(bitfield, 64));
  CPPUNIT_ASSERT_EQUAL((size_t)62, bitfield::countSetBitSlow(bitfield, 64));
  // (nbits+7)/8 != 0 && nbits%32 != 0 && len%4 == 0
  CPPUNIT_ASSERT_EQUAL((size_t)56, bitfield::countSetBit(bitfield, 56));
  CPPUNIT_ASSERT_EQUAL((size_t)56, bitfield::countSetBitSlow(bitfield, 56));
  // (nbits+7)/8 != 0 && nbits%32 != 0 && len%4 != 0
  CPPUNIT_ASSERT_EQUAL((size_t)40, bitfield::countSetBit(bitfield, 40));
  CPPUNIT_ASSERT_EQUAL((size_t)40, bitfield::countSetBitSlow(bitfield, 40));
  // (nbits+7)/8 == 0 && nbits%32 != 0
  CPPUNIT_ASSERT_EQUAL((size_t)61, bitfield::countSetBit(bitfield, 63));
  CPPUNIT_ASSERT_EQUAL((size_t)61, bitfield::countSetBitSlow(bitfield, 63));
  // nbts == 0
  CPPUNIT_ASSERT_EQUAL((size_t)0, bitfield::countSetBit(bitfield, 0));
  CPPUNIT_ASSERT_EQUAL((size_t)0, bitfield::countSetBitSlow(bitfield, 0));
}

void bitfieldTest::testCountSetBitWordBoundaries()
{
  // Exercise 64-bit word, 4-word unroll, and multi-batch SWAR (>224 bytes)
  // boundaries with all-ones data and trailing padding bits.
  const size_t maxBytes = 600;
  std::vector<unsigned char> allOnes(maxBytes, 0xffu);
  std::vector<unsigned char> alt(maxBytes, 0xaau);
  std::vector<unsigned char> mask(maxBytes, 0x55u);

  const size_t testBits[] = {
      0,    1,    7,    8,    9,    63,   64,   65,   127,  128,  129,
      255,  256,  257,  511,  512,  513,  1791, 1792, 1793, 1983, 1984,
      1985, 2047, 2048, 2049, 3583, 3584, 3585, 4095, 4096, 4799, 4800};
  for (size_t nbits : testBits) {
    CPPUNIT_ASSERT_EQUAL(nbits, bitfield::countSetBit(allOnes.data(), nbits));
    CPPUNIT_ASSERT_EQUAL(nbits,
                         bitfield::countSetBitSlow(allOnes.data(), nbits));
    CPPUNIT_ASSERT_EQUAL(
        nbits,
        bitfield::countSetBitSlow(
            expr::array(allOnes.data()) & expr::array(allOnes.data()), nbits));
    CPPUNIT_ASSERT_EQUAL((size_t)0,
                         bitfield::countSetBitSlow(expr::array(alt.data()) &
                                                       expr::array(mask.data()),
                                                   nbits));
    CPPUNIT_ASSERT_EQUAL(
        nbits, bitfield::countSetBitSlow(
                   expr::array(alt.data()) | expr::array(mask.data()), nbits));
    CPPUNIT_ASSERT_EQUAL((size_t)0, bitfield::countSetBitSlow(
                                        ~expr::array(allOnes.data()), nbits));
  }

  // Trailing invalid padding bits must be ignored when nbits % 8 != 0.
  for (size_t r = 1; r < 8; ++r) {
    unsigned char pad[17] = {};
    pad[16] = static_cast<unsigned char>(~bitfield::lastByteMask(128 + r));
    CPPUNIT_ASSERT_EQUAL((size_t)0, bitfield::countSetBit(pad, 128 + r));
    CPPUNIT_ASSERT_EQUAL((size_t)0, bitfield::countSetBitSlow(pad, 128 + r));
  }
}

void bitfieldTest::testLastByteMask()
{
  const unsigned int expected[] = {0x00u, 0x80u, 0xc0u, 0xe0u, 0xf0u,
                                   0xf8u, 0xfcu, 0xfeu, 0xffu};
  for (size_t i = 0; i <= 8; ++i) {
    CPPUNIT_ASSERT_EQUAL(expected[i], (unsigned int)bitfield::lastByteMask(i));
  }
  for (size_t i = 1; i <= 8; ++i) {
    CPPUNIT_ASSERT_EQUAL(expected[i],
                         (unsigned int)bitfield::lastByteMask(8 + i));
  }
}

void bitfieldTest::testGetFirstSetBitIndex()
{
  size_t index = 42;
  unsigned char empty[17] = {};
  CPPUNIT_ASSERT(!bitfield::getFirstSetBitIndex(index, empty, 0));
  CPPUNIT_ASSERT_EQUAL((size_t)42, index);

  // Garbage bits past nbits must not trigger a false match.
  empty[16] = 0x01u;
  CPPUNIT_ASSERT(!bitfield::getFirstSetBitIndex(index, empty, 135));
  CPPUNIT_ASSERT_EQUAL((size_t)42, index);

  // Verify every single bit position across 64-bit word, byte, and masked
  // tail boundaries (including MSB/LSB of each byte and 64-bit word).
  const size_t nbits = 135;
  std::vector<unsigned char> buf(17, 0);
  for (size_t pos = 0; pos < nbits; ++pos) {
    std::fill(buf.begin(), buf.end(), 0);
    buf[16] = 0x01u; // invalid trailing bit
    buf[pos / 8] |= static_cast<unsigned char>(0x80u >> (pos % 8));

    size_t got = 0;
    CPPUNIT_ASSERT(bitfield::getFirstSetBitIndex(got, buf.data(), nbits));
    CPPUNIT_ASSERT_EQUAL(pos, got);

    // std::vector<unsigned char> overload (used by Option::emptyLocal)
    got = 0;
    CPPUNIT_ASSERT(bitfield::getFirstSetBitIndex(got, buf, nbits));
    CPPUNIT_ASSERT_EQUAL(pos, got);
  }

  // Expression template (~bf & ~use & filter) as used in BitfieldMan.
  std::vector<unsigned char> bf(17, 0xffu);
  std::vector<unsigned char> use(17, 0x00u);
  std::vector<unsigned char> flt(17, 0xffu);
  bf[10] = 0xfbu; // bit 85 is missing (0 in bf, 0 in use, 1 in flt)
  bf[16] = 0x00u; // bit 135 is past nbits and must be ignored if 85 is masked
  size_t got = 0;
  CPPUNIT_ASSERT(bitfield::getFirstSetBitIndex(got,
                                               ~expr::array(bf.data()) &
                                                   ~expr::array(use.data()) &
                                                   expr::array(flt.data()),
                                               nbits));
  CPPUNIT_ASSERT_EQUAL((size_t)85, got);

  use[10] = 0x04u; // mark bit 85 in use; next valid bit is 128 in byte 16
  CPPUNIT_ASSERT(bitfield::getFirstSetBitIndex(got,
                                               ~expr::array(bf.data()) &
                                                   ~expr::array(use.data()) &
                                                   expr::array(flt.data()),
                                               nbits));
  CPPUNIT_ASSERT_EQUAL((size_t)128, got);
}

void bitfieldTest::testGetFirstNSetBitIndex()
{
  std::vector<unsigned char> buf(17, 0);
  // Set bits across word 0 (0, 7, 63), word 1 (64, 127), tail (128, 134),
  // plus invalid padding bit 135.
  const size_t expected[] = {0, 7, 63, 64, 127, 128, 134};
  for (size_t pos : expected) {
    buf[pos / 8] |= static_cast<unsigned char>(0x80u >> (pos % 8));
  }
  buf[16] |= 0x01u; // invalid trailing bit 135

  std::vector<size_t> out;
  CPPUNIT_ASSERT_EQUAL((size_t)0,
                       bitfield::getFirstNSetBitIndex(std::back_inserter(out),
                                                      0, buf.data(), 135));
  CPPUNIT_ASSERT(out.empty());

  CPPUNIT_ASSERT_EQUAL((size_t)0,
                       bitfield::getFirstNSetBitIndex(std::back_inserter(out),
                                                      5, buf.data(), 0));
  CPPUNIT_ASSERT(out.empty());

  // Request fewer than total (stops mid-word 1)
  out.clear();
  CPPUNIT_ASSERT_EQUAL((size_t)4,
                       bitfield::getFirstNSetBitIndex(std::back_inserter(out),
                                                      4, buf.data(), 135));
  CPPUNIT_ASSERT_EQUAL((size_t)4, out.size());
  for (size_t k = 0; k < 4; ++k) {
    CPPUNIT_ASSERT_EQUAL(expected[k], out[k]);
  }

  // Request more than total (must stop before padding bit 135)
  out.clear();
  CPPUNIT_ASSERT_EQUAL((size_t)7,
                       bitfield::getFirstNSetBitIndex(std::back_inserter(out),
                                                      20, buf.data(), 135));
  CPPUNIT_ASSERT_EQUAL((size_t)7, out.size());
  for (size_t k = 0; k < 7; ++k) {
    CPPUNIT_ASSERT_EQUAL(expected[k], out[k]);
  }

  // Expression template (~bf & ~use)
  std::vector<unsigned char> bf(17, 0xffu);
  std::vector<unsigned char> use(17, 0x00u);
  for (size_t pos : expected) {
    bf[pos / 8] &= static_cast<unsigned char>(~(0x80u >> (pos % 8)));
  }
  use[0] = 0x80u;                               // exclude bit 0
  bf[16] &= static_cast<unsigned char>(~0x01u); // invalid trailing bit 135

  out.clear();
  CPPUNIT_ASSERT_EQUAL(
      (size_t)6, bitfield::getFirstNSetBitIndex(
                     std::back_inserter(out), 10,
                     ~expr::array(bf.data()) & ~expr::array(use.data()), 135));
  CPPUNIT_ASSERT_EQUAL((size_t)6, out.size());
  for (size_t k = 0; k < 6; ++k) {
    CPPUNIT_ASSERT_EQUAL(expected[k + 1], out[k]);
  }
}

} // namespace aria2
