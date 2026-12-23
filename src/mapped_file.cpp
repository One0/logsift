#include "logsift/mapped_file.hpp"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace logsift {

MappedFile::~MappedFile() {
    close();
}

MappedFile::MappedFile(MappedFile&& other) noexcept
    : data_(std::exchange(other.data_, nullptr)),
      size_(std::exchange(other.size_, 0)),
      fd_(std::exchange(other.fd_, -1)),
      is_open_(std::exchange(other.is_open_, false)),
      error_message_(std::move(other.error_message_)) {}

MappedFile& MappedFile::operator=(MappedFile&& other) noexcept {
    if (this != &other) {
        close();
        data_ = std::exchange(other.data_, nullptr);
        size_ = std::exchange(other.size_, 0);
        fd_ = std::exchange(other.fd_, -1);
        is_open_ = std::exchange(other.is_open_, false);
        error_message_ = std::move(other.error_message_);
    }
    return *this;
}

bool MappedFile::open(const std::string& path) {
    close();
    error_message_.clear();

    const int fd = ::open(path.c_str(), O_RDONLY);
    if (fd == -1) {
        error_message_ = std::strerror(errno);
        return false;
    }

    struct stat st {};
    if (::fstat(fd, &st) == -1) {
        error_message_ = std::strerror(errno);
        ::close(fd);
        return false;
    }

    // Puste pliki nie mogą być mapowane przez mmap (POSIX zwraca EINVAL dla długości 0).
    // Traktujemy je jako poprawnie otwarte z pustym widokiem data().
    if (st.st_size == 0) {
        fd_ = fd;
        is_open_ = true;
        return true;
    }

    const auto file_size = static_cast<std::size_t>(st.st_size);
    void* mapped = ::mmap(nullptr, file_size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (mapped == MAP_FAILED) {
        error_message_ = std::strerror(errno);
        ::close(fd);
        return false;
    }

    // Podpowiadamy jądru systemu, że będziemy czytać plik sekwencyjnie (lepszy prefetch).
    ::madvise(mapped, file_size, MADV_SEQUENTIAL);

    data_ = mapped;
    size_ = file_size;
    fd_ = fd;
    is_open_ = true;
    return true;
}

void MappedFile::close() noexcept {
    if (data_ != nullptr && size_ > 0) {
        ::munmap(data_, size_);
        data_ = nullptr;
        size_ = 0;
    }
    if (fd_ != -1) {
        ::close(fd_);
        fd_ = -1;
    }
    is_open_ = false;
}

} // namespace logsift
