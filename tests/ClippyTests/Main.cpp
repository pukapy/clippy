#include "TestSupport.h"

#define DOCTEST_CONFIG_IMPLEMENT
#include <doctest/doctest.h>

#include <cstdio>

int main(int argc, char** argv)
{
    try
    {
        // Not const: the tests reach it through Codec() and change it, so a const object would be undefined behaviour.
        clippy::test::TestSession session;  // NOLINT(misc-const-correctness)

        doctest::Context context(argc, argv);
        return context.run();
    }
    catch (const std::exception& error)
    {
        std::fprintf(stderr, "ClippyTests could not run: %s\n", error.what());
        return 1;
    }
}
