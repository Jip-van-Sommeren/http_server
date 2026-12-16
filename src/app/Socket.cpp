#include "app/Socket.hpp"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <utility>
#include <fcntl.h>
#include <cerrno>
#include <system_error>

Socket::Socket(int fd) noexcept : fd_(fd) {}
Socket::~Socket()
{
    close();
}

Socket::Socket(Socket &&other) noexcept
    : fd_(std::exchange(other.fd_, -1))
{
}
Socket &Socket::operator=(Socket &&other) noexcept
{
    if (this != &other)
    {

        close();

        fd_ = std::exchange(other.fd_, -1);
    }

    return *this;
}

int Socket::fd() const noexcept { return fd_; }
bool Socket::valid() const noexcept { return fd_ != -1; }

void Socket::close() noexcept
{
    if (fd_ != -1)
    {
        const int savedError = errno;
        // Linux releases the descriptor even when close reports EINTR or a
        // delayed I/O error. Retrying could close an unrelated reused descriptor.
        // Call sync() explicitly to report persistence failures before teardown.
        (void)::close(std::exchange(fd_, -1));
        errno = savedError;
    }
}
void Socket::set_non_blocking(bool enabled)
{
    int flags = ::fcntl(fd_, F_GETFL);

    if (flags == -1)
    {
        throw std::system_error(
            errno,
            std::generic_category(),
            "fcntl(F_GETFL)");
    }

    if (enabled)
    {
        flags |= O_NONBLOCK;
    }
    else
    {
        flags &= ~O_NONBLOCK;
    }

    if (::fcntl(fd_, F_SETFL, flags) == -1)
    {
        throw std::system_error(
            errno,
            std::generic_category(),
            "fcntl(F_SETFL)");
    }
}

bool Socket::is_non_blocking() const
{
    int flags = ::fcntl(fd_, F_GETFL);

    if (flags == -1)
    {
        throw std::system_error(
            errno,
            std::generic_category(),
            "fcntl(F_GETFL)");
    }

    return (flags & O_NONBLOCK) != 0;
}
