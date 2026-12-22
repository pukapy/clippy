#include "ClippyCore/Domain/Settings.h"

namespace clippy
{
// Password managers that may not mark their copies as private themselves.
std::vector<std::wstring> DefaultExcludedApps()
{
    return {
        L"1password.exe", L"bitwarden.exe", L"dashlane.exe", L"enpass.exe",   L"keepass.exe",
        L"keepassxc.exe", L"lastpass.exe",  L"nordpass.exe", L"roboform.exe", L"proton pass.exe",
    };
}
}  // namespace clippy
