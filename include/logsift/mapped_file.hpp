#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace logsift {

/// Bezpieczny wrapper RAII na mapowanie pliku w pamięci (POSIX mmap).
/// Zapewnia dostęp zero-copy do całej zawartości pliku jako std::string_view
/// i automatycznie zwalnia zasoby w destruktorze.
class MappedFile {
public:
    MappedFile() = default;
    ~MappedFile();

    // Blokujemy kopiowanie, aby uniknąć podwójnego wywołania munmap/close.
    MappedFile(const MappedFile&) = delete;
    MappedFile& operator=(const MappedFile&) = delete;

    // Zezwalamy na przenoszenie (move semantics).
    MappedFile(MappedFile&& other) noexcept;
    MappedFile& operator=(MappedFile&& other) noexcept;

    /// Otwiera plik w trybie tylko do odczytu i mapuje go w pamięci.
    /// Zwraca false w przypadku błędu (szczegóły w error_message()).
    [[nodiscard]] bool open(const std::string& path);

    /// Zwraca true, jeśli obiekt aktualnie zarządza zmapowanym plikiem.
    [[nodiscard]] bool is_open() const noexcept { return is_open_; }

    /// Widok na zawartość pliku (ważny do momentu zniszczenia lub zamknięcia MappedFile).
    [[nodiscard]] std::string_view data() const noexcept {
        return {static_cast<const char*>(data_), size_};
    }

    /// Rozmiar pliku w bajtach.
    [[nodiscard]] std::size_t size() const noexcept { return size_; }

    /// Opis ostatniego błędu operacji open().
    [[nodiscard]] const std::string& error_message() const noexcept { return error_message_; }

    /// Zwalnia mapowanie i zamyka deskryptor pliku.
    void close() noexcept;

private:
    void* data_ = nullptr;
    std::size_t size_ = 0;
    int fd_ = -1;
    bool is_open_ = false;
    std::string error_message_;
};

} // namespace logsift
