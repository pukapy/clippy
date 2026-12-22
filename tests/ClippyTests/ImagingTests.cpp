#include "TestSupport.h"

#include <doctest/doctest.h>

using namespace clippy;
using namespace clippy::test;

namespace
{
/// Compares color channels only: layouts without alpha cannot round-trip it.
void CheckSameColors(const imaging::Pixels& actual, const imaging::Pixels& expected)
{
    REQUIRE(actual.width == expected.width);
    REQUIRE(actual.height == expected.height);
    for (std::size_t i = 0; i < expected.bgra.size(); i += 4)
    {
        CHECK(actual.bgra[i + 0] == expected.bgra[i + 0]);
        CHECK(actual.bgra[i + 1] == expected.bgra[i + 1]);
        CHECK(actual.bgra[i + 2] == expected.bgra[i + 2]);
    }
}
}  // namespace

TEST_SUITE("imaging")
{
TEST_CASE("PNG round trip keeps every pixel, alpha included")
{
    const imaging::Pixels translucent = TestPixels(5, 3, true);
    CHECK(Codec().Decode(Codec().EncodePng(translucent)).bgra == translucent.bgra);
}

TEST_CASE("every common clipboard DIB layout decodes to the same colors")
{
    const imaging::Pixels opaque = TestPixels(5, 3);

    SUBCASE("24-bit, bottom-up")
    {
        CheckSameColors(Codec().DecodeDib(MakeDib(opaque, DibLayout::Rgb24BottomUp)), opaque);
    }
    SUBCASE("32-bit BI_BITFIELDS with masks after the header")
    {
        CheckSameColors(Codec().DecodeDib(MakeDib(opaque, DibLayout::Bitfields32WithMasks)), opaque);
    }
    SUBCASE("32-bit top-down with zero alpha is treated as opaque")
    {
        const imaging::Pixels decoded = Codec().DecodeDib(MakeDib(opaque, DibLayout::Rgb32TopDownZeroAlpha));
        CheckSameColors(decoded, opaque);
        CHECK(decoded.bgra[3] == 255);
    }
}

TEST_CASE("a BITMAPV5HEADER keeps its alpha")
{
    const imaging::Pixels translucent = TestPixels(5, 3, true);
    const imaging::Pixels decoded = Codec().DecodeDib(MakeDib(translucent, DibLayout::V5WithAlpha));
    REQUIRE(decoded.width == translucent.width);
    CHECK(decoded.bgra[3] == translucent.bgra[3]);
    CHECK(decoded.bgra[4 * 4 + 3] == translucent.bgra[4 * 4 + 3]);
}

TEST_CASE("the DIB written for classic apps decodes back to the same image")
{
    const imaging::Pixels opaque = TestPixels(5, 3);
    CheckSameColors(Codec().DecodeDib(Codec().EncodeDib(opaque)), opaque);
}

TEST_CASE("thumbnails keep the aspect ratio and never enlarge")
{
    const imaging::Pixels large = Codec().Decode(Codec().EncodeThumbnail(TestPixels(1000, 500), 256));
    CHECK(large.width == 256);
    CHECK(large.height == 128);

    const imaging::Pixels tiny = Codec().Decode(Codec().EncodeThumbnail(TestPixels(5, 3), 256));
    CHECK(tiny.width == 5);
}
}  // TEST_SUITE("imaging")
