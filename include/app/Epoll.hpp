#pragma once

#include <sys/epoll.h>
#include <array>
#include <span>
#include <cstddef>
#include <cstdint>

inline constexpr std::size_t MAX_EVENTS{10};

using Event = epoll_event;
using Events = std::array<Event, MAX_EVENTS>;

class Epoll
{
public:
    Epoll();
    ~Epoll();

    Epoll(const Epoll &) = delete;
    Epoll &operator=(const Epoll &) = delete;

    std::span<const Event> wait(int timeout = -1);

    void add(int fd, std::uint32_t flags);
    void modify(int fd, std::uint32_t flags);
    void remove(int fd);

private:
    Events events_{};
    int fd_{-1};
};