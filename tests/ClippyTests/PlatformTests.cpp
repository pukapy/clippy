#include "TestSupport.h"

#include "ClippyCore/Platform/ShellActions.h"

#include <doctest/doctest.h>

#include <windows.h>

#include <filesystem>
#include <string>

using namespace clippy;
using namespace clippy::test;

namespace
{
/// The root of a drive letter that nothing is mapped to on this machine, like "Q:\". Empty if all are taken.
std::wstring UnusedDriveRoot()
{
    const DWORD used = GetLogicalDrives();
    for (wchar_t letter = L'Z'; letter >= L'D'; --letter)
    {
        if ((used & (1u << (letter - L'A'))) == 0)
        {
            return std::wstring(1, letter) + L":\\";
        }
    }
    return {};
}
}  // namespace

TEST_SUITE("platform")
{
// ShowInFolder itself opens Explorer, so it is left to the manual checks. Where it goes for a moved file is decided
// by NearestExistingFolder, which opens no window.
TEST_CASE("a moved file leads to the nearest folder that is left")
{
    const TempDirectory directory;
    const std::filesystem::path kept = directory.Path() / L"Projects" / L"Kept";
    std::filesystem::create_directories(kept);

    SUBCASE("the file's own folder, while it exists")
    {
        CHECK(platform::NearestExistingFolder(kept / L"report.pdf") == kept);
    }
    SUBCASE("the closest folder above, once its folders were deleted too")
    {
        CHECK(platform::NearestExistingFolder(kept / L"Gone" / L"Also gone" / L"report.pdf") == kept);
    }
    SUBCASE("nothing, when the whole drive is gone")
    {
        const std::wstring root = UnusedDriveRoot();
        REQUIRE_FALSE(root.empty());
        CHECK(platform::NearestExistingFolder(root + L"Archive\\2025\\report.pdf").empty());
    }
}
}  // TEST_SUITE("platform")
