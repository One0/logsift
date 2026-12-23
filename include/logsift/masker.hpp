#pragma once

#include <string>
#include <string_view>

namespace logsift {

/// Maskuje wrażliwe dane (tokeny Bearer, wartości przy kluczach typu password/api_key
/// oraz adresy e-mail) w pojedynczej linii logu.
/// Zwraca nową linię z podmienionymi sekretami na znaczniki [REDACTED].
[[nodiscard]] std::string mask_secrets(std::string_view line);

} // namespace logsift