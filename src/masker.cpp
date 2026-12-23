#include "logsift/masker.hpp"

#include <array>
#include <cctype>
#include <string>
#include <string_view>

namespace logsift {

namespace {

/// Lista nazw pól, których wartości uznajemy za wrażliwe i maskujemy.
constexpr std::array<std::string_view, 6> kSecretKeys = {
    "password", "passwd", "api_key", "apikey", "secret", "token",
};

/// Zwraca true, jeśli znak może być częścią wartości tokenu lub lokalnej części e-maila.
[[nodiscard]] bool is_email_char(unsigned char ch) noexcept {
    return std::isalnum(ch) != 0 || ch == '.' || ch == '_' || ch == '-' || ch == '+';
}

/// Zwraca true, jeśli znak może być częścią nazwy domeny w adresie e-mail.
[[nodiscard]] bool is_domain_char(unsigned char ch) noexcept {
    return std::isalnum(ch) != 0 || ch == '.' || ch == '-';
}

/// Zwraca true, jeśli podany fragment tekstu 'text' zaczyna się od 'prefix'
/// na pozycji 'pos' bez rozróżniania wielkości liter.
[[nodiscard]] bool starts_with_ignore_case(std::string_view text, std::size_t pos,
                                           std::string_view prefix) noexcept {
    if (pos + prefix.size() > text.size()) {
        return false;
    }
    for (std::size_t i = 0; i < prefix.size(); ++i) {
        const auto a = static_cast<unsigned char>(text[pos + i]);
        const auto b = static_cast<unsigned char>(prefix[i]);
        if (std::tolower(a) != std::tolower(b)) {
            return false;
        }
    }
    return true;
}

/// Sprawdza, czy znak przed pozycją 'pos' jest separatorem słowa (np. spacja, '{', '&'),
/// dzięki czemu nie zmaskujemy przypadkowo np. słowa "secretariat" lub "my_password".
[[nodiscard]] bool is_word_boundary_before(std::string_view text, std::size_t pos) noexcept {
    if (pos == 0) {
        return true;
    }
    const auto prev = static_cast<unsigned char>(text[pos - 1]);
    return std::isalnum(prev) == 0 && prev != '_';
}

/// Próbuje zamaskować nagłówek typu "Bearer <token>".
/// Jeśli dopasowanie się udało, dopisuje zmaskowany fragment do 'out',
/// przesuwa 'pos' za token i zwraca true.
bool try_mask_bearer(std::string_view line, std::size_t& pos, std::string& out) {
    constexpr std::string_view kBearer = "Bearer";
    if (!is_word_boundary_before(line, pos) || !starts_with_ignore_case(line, pos, kBearer)) {
        return false;
    }

    std::size_t cursor = pos + kBearer.size();
    // Po słowie "Bearer" musi wystąpić co najmniej jedna spacja lub tabulator.
    if (cursor >= line.size() || (line[cursor] != ' ' && line[cursor] != '\t')) {
        return false;
    }
    while (cursor < line.size() && (line[cursor] == ' ' || line[cursor] == '\t')) {
        ++cursor;
    }

    // Jeśli po spacji nie ma już tokenu, nie ma czego maskować.
    if (cursor >= line.size()) {
        return false;
    }

    // Kopiujemy samo "Bearer " (zachowując oryginalną wielkość liter) i ukrywamy token.
    out.append(line.substr(pos, cursor - pos));
    out.append("[REDACTED]");

    // Pomijamy cały token aż do kolejnego separatora (spacja, przecinek, cudzysłów itp.).
    while (cursor < line.size()) {
        const auto ch = static_cast<unsigned char>(line[cursor]);
        if (std::isspace(ch) != 0 || ch == '"' || ch == '\'' || ch == ',' || ch == ';' ||
            ch == '}') {
            break;
        }
        ++cursor;
    }

    pos = cursor;
    return true;
}

/// Próbuje zamaskować parę klucz=wartość lub klucz: wartość dla znanych nazw sekretów.
bool try_mask_key_value(std::string_view line, std::size_t& pos, std::string& out) {
    if (!is_word_boundary_before(line, pos)) {
        return false;
    }

    for (const std::string_view key : kSecretKeys) {
        if (!starts_with_ignore_case(line, pos, key)) {
            continue;
        }

        std::size_t cursor = pos + key.size();
        // Obsługujemy opcjonalny cudzysłów zamykający nazwę klucza (np. w JSON: "password": "123").
        if (cursor < line.size() && (line[cursor] == '"' || line[cursor] == '\'')) {
            ++cursor;
        }

        // Po kluczu musi wystąpić separator '=' lub ':' (ewentualnie poprzedzony spacją).
        while (cursor < line.size() && line[cursor] == ' ') {
            ++cursor;
        }
        if (cursor >= line.size() || (line[cursor] != '=' && line[cursor] != ':')) {
            continue;
        }
        ++cursor; // Przesuwamy się za '=' lub ':'.

        while (cursor < line.size() && line[cursor] == ' ') {
            ++cursor;
        }

        // Jeśli wartość jest w cudzysłowie, maskujemy wszystko wewnątrz cudzysłowów.
        char quote = '\0';
        if (cursor < line.size() && (line[cursor] == '"' || line[cursor] == '\'')) {
            quote = line[cursor];
            ++cursor;
        }

        // Kopiujemy fragment od nazwy klucza do początku wartości (wraz z ewentualnym cudzysłowem).
        out.append(line.substr(pos, cursor - pos));
        out.append("[REDACTED]");

        if (quote != '\0') {
            while (cursor < line.size() && line[cursor] != quote) {
                ++cursor;
            }
            if (cursor < line.size() && line[cursor] == quote) {
                out.push_back(quote);
                ++cursor;
            }
        } else {
            while (cursor < line.size()) {
                const auto ch = static_cast<unsigned char>(line[cursor]);
                if (std::isspace(ch) != 0 || ch == '&' || ch == ',' || ch == ';' || ch == '}') {
                    break;
                }
                ++cursor;
            }
        }

        pos = cursor;
        return true;
    }

    return false;
}

/// Próbuje rozpoznać i zamaskować adres e-mail zaczynający się na pozycji 'pos'.
bool try_mask_email(std::string_view line, std::size_t& pos, std::string& out) {
    if (!is_word_boundary_before(line, pos)) {
        return false;
    }

    std::size_t cursor = pos;
    // Część lokalna przed znakiem '@'.
    while (cursor < line.size() && is_email_char(static_cast<unsigned char>(line[cursor]))) {
        ++cursor;
    }
    if (cursor == pos || cursor >= line.size() || line[cursor] != '@') {
        return false;
    }
    ++cursor; // Przesuwamy się za '@'.

    // Część domenowa po znaku '@' (musi zawierać co najmniej jedną kropkę).
    const std::size_t domain_start = cursor;
    bool has_dot = false;
    while (cursor < line.size() && is_domain_char(static_cast<unsigned char>(line[cursor]))) {
        if (line[cursor] == '.') {
            has_dot = true;
        }
        ++cursor;
    }

    // Usuwamy ewentualną kropkę na samym końcu (np. koniec zdania: "info@example.com.").
    if (cursor > domain_start && line[cursor - 1] == '.') {
        --cursor;
        // Sprawdzamy, czy w domenie została jeszcze jakaś kropka.
        has_dot = line.substr(domain_start, cursor - domain_start).find('.') !=
                  std::string_view::npos;
    }

    if (!has_dot || cursor <= domain_start) {
        return false;
    }

    out.append("[REDACTED_EMAIL]");
    pos = cursor;
    return true;
}

} // namespace

std::string mask_secrets(std::string_view line) {
    std::string result;
    // Rezerwujemy pamięć z góry, żeby uniknąć wielokrotnych realokacji podczas dopisywania.
    result.reserve(line.size());

    std::size_t pos = 0;
    while (pos < line.size()) {
        if (try_mask_bearer(line, pos, result)) {
            continue;
        }
        if (try_mask_key_value(line, pos, result)) {
            continue;
        }
        if (try_mask_email(line, pos, result)) {
            continue;
        }
        result.push_back(line[pos]);
        ++pos;
    }

    return result;
}

} // namespace logsift