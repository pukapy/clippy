#include "pch.h"
#include "Shell/RunKeyStartup.h"

#pragma comment(lib, "advapi32.lib")

namespace clippy::shell
{
namespace
{
constexpr wchar_t kRunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
}

RunKeyStartup::RunKeyStartup(std::wstring valueName, std::wstring command)
    : m_valueName(std::move(valueName)), m_command(std::move(command))
{
}

bool RunKeyStartup::IsEnabled() const
{
    const std::optional<std::wstring> stored = StoredCommand();
    // Windows paths ignore case, so "C:\...\clippy.exe" written by an installer still counts as this copy.
    return stored && CompareStringOrdinal(stored->c_str(), static_cast<int>(stored->size()), m_command.c_str(),
                                          static_cast<int>(m_command.size()), TRUE) == CSTR_EQUAL;
}

std::optional<std::wstring> RunKeyStartup::StoredCommand() const
{
    DWORD bytes = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, m_valueName.c_str(), RRF_RT_REG_SZ, nullptr, nullptr, &bytes) !=
        ERROR_SUCCESS)
    {
        return std::nullopt;
    }
    std::wstring command(bytes / sizeof(wchar_t), L'\0');
    if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, m_valueName.c_str(), RRF_RT_REG_SZ, nullptr, command.data(), &bytes) !=
        ERROR_SUCCESS)
    {
        return std::nullopt;  // changed between the two reads; reads as off, and the next look is fresh
    }
    command.resize(wcsnlen(command.c_str(), command.size()));  // the size counted the terminator
    return command;
}

// Deleting a value that does not exist counts as success: the result is what the caller asked for.
void RunKeyStartup::SetEnabled(bool enabled)
{
    LSTATUS status = ERROR_SUCCESS;
    if (enabled)
    {
        const auto bytes = static_cast<DWORD>((m_command.size() + 1) * sizeof(wchar_t));
        status = RegSetKeyValueW(HKEY_CURRENT_USER, kRunKey, m_valueName.c_str(), REG_SZ, m_command.c_str(), bytes);
    }
    else
    {
        status = RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunKey, m_valueName.c_str());
        if (status == ERROR_FILE_NOT_FOUND)
        {
            status = ERROR_SUCCESS;
        }
    }
    if (status != ERROR_SUCCESS)
    {
        ThrowWin32Error(static_cast<DWORD>(status), "Update the startup entry");
    }
}
}  // namespace clippy::shell
