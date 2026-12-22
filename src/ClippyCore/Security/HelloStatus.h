#pragma once

namespace clippy::security
{
/// What Windows Hello answered when Clippy asked whether it can confirm the user (an availability check), or asked
/// it to confirm them (a verification). Windows Hello confirms with the PIN, face or fingerprint the user signs in with.
enum class HelloStatus
{
    /// Verification: the user confirmed it's them. Availability check: Windows Hello is ready to ask.
    Ok,

    /// The user closed the prompt without confirming. (Verification only.)
    Canceled,

    /// No PIN, face or fingerprint is set up for this Windows account, so Windows Hello has nothing to ask for.
    NotSetUp,

    /// The organization that manages this PC has turned Windows Hello off.
    DisabledByPolicy,

    /// Windows Hello is busy with another request; asking again in a moment may work.
    Busy,

    /// Too many failed attempts: Windows Hello won't ask again for now. (Verification only.)
    TooManyAttempts,

    /// Anything else: an unexpected error, which the caller has logged.
    Failed,
};
}  // namespace clippy::security
