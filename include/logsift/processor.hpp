#pragma once

#include "logsift/filter.hpp"

#include <cstddef>
#include <ostream>
#include <string_view>

namespace logsift {

/// Opcje sterujące sposobem przetwarzania całego pliku lub bufora.
struct ProcessOptions {
    FilterOptions filter;      ///< Kryteria filtrowania (poziom, fraza)
    bool mask_secrets = false; ///< Czy maskować wrażliwe dane
    bool stats_mode = false;   ///< Czy wypisać statystyki zamiast surowych linii
    std::size_t threads = 0;   ///< Liczba wątków (0 = automatycznie wg sprzętu)
};

/// Przetwarza bufor 'content' (np. z MappedFile) wielowątkowo.
/// Dzieli dane na fragmenty wyrównane do końców linii '\n', przetwarza je równolegle
/// i wypisuje wynik w oryginalnej kolejności (lub scalone statystyki w trybie --stats).
void process_buffer(std::string_view content, std::ostream& output, const ProcessOptions& options);

} // namespace logsift
