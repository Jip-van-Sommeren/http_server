
#include "app/Listener.hpp"
#include <sys/socket.h>
#include <arpa/inet.h>
#include <cerrno>
#include <stdexcept>
#include <unistd.h>
#include <utility>
#include <system_error>

Listener::Listener(std::uint16_t port) : socket_(create_socket(port))
{
}

std::optional<Socket> Listener::accept()
{
    while (true)
    {
        int fd = ::accept4(
            socket_.fd(),
            nullptr,
            nullptr,
            SOCK_NONBLOCK | SOCK_CLOEXEC);

        if (fd >= 0)
            return Socket(fd);

        if (errno == EINTR)
            continue;

        if (errno == EAGAIN || errno == EWOULDBLOCK)
            return std::nullopt;

        throw std::system_error(
            errno, std::generic_category(), "accept4");
    }
}

int Listener::fd() const noexcept { return socket_.fd(); }

Socket Listener::create_socket(std::uint16_t port)
{
    int fd = ::socket(
        AF_INET,
        SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC,
        0);

    if (fd == -1)
        throw std::system_error(
            errno, std::generic_category(), "socket");

    Socket socket(fd);

    int opt = 1;

    if (::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR,
                     &opt, sizeof(opt)) == -1)
        throw std::system_error(
            errno, std::generic_category(), "setsockopt");

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_ANY);

    if (::bind(fd,
               reinterpret_cast<sockaddr *>(&address),
               sizeof(address)) == -1)
        throw std::system_error(
            errno, std::generic_category(), "bind");

    if (::listen(fd, SOMAXCONN) == -1)
        throw std::system_error(
            errno, std::generic_category(), "listen");

    return socket;
}

void Listener::close() { socket_.close(); }