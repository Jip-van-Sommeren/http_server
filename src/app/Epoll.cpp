#include "app/Epoll.hpp"

#include <unistd.h>
#include <cerrno>
#include <system_error>
#include <format>

Epoll::Epoll()
    : fd_(::epoll_create1(EPOLL_CLOEXEC))
{
    if (fd_ == -1)
    {
        throw std::system_error(
            errno,
            std::generic_category(),
            "epoll_create1");
    }
}

Epoll::~Epoll()
{
    if (fd_ != -1)
        ::close(fd_);
}

std::span<const Event> Epoll::wait(int timeout)
{
    int nfds = ::epoll_wait(
        fd_,
        events_.data(),
        static_cast<int>(events_.size()),
        timeout);

    if (nfds == -1)
    {
        if (errno == EINTR)
            return {};

        throw std::system_error(
            errno,
            std::generic_category(),
            "epoll_wait");
    }

    return {
        events_.data(),
        static_cast<std::size_t>(nfds)};
}

void Epoll::add(int fd, std::uint32_t flags)
{
    Event ev{};

    ev.events = flags;
    ev.data.fd = fd;

    if (::epoll_ctl(fd_, EPOLL_CTL_ADD, fd, &ev) == -1)
    {
        throw std::system_error(
            errno,
            std::generic_category(),
            std::format("epoll_ctl: add {}", fd));
    }
}

void Epoll::modify(int fd, std::uint32_t flags)
{
    Event ev{};

    ev.events = flags;
    ev.data.fd = fd;

    if (::epoll_ctl(fd_, EPOLL_CTL_MOD, fd, &ev) == -1)
    {
        throw std::system_error(
            errno,
            std::generic_category(),
            std::format("epoll_ctl: mod {}", fd));
    }
}

void Epoll::remove(int fd)
{
    if (::epoll_ctl(fd_, EPOLL_CTL_DEL, fd, nullptr) == -1)
    {
        throw std::system_error(
            errno,
            std::generic_category(),
            std::format("epoll_ctl: del {}", fd));
    }
}