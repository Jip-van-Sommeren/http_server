#include "Server.hpp"
#include "net/Router.hpp"

#include <arpa/inet.h>
#include <cstdint>
#include <stdexcept>
#include <format>
#include <utility>
#include <system_error>

Server::Server(std::uint16_t port, Router &router)
    : listener_(port),
      router_(router)
{
    epoll_.add(listener_.fd(), EPOLLIN);
}

void Server::run()
{
    running_ = true;

    while (running_)
    {
        auto events = epoll_.wait();

        for (const auto &event : events)
        {
            const int fd = event.data.fd;

            if (fd == listener_.fd())
            {
                accept_connections();
                continue;
            }

            auto it = connections_.find(fd);

            if (it == connections_.end())
                continue;

            auto &connection = it->second;

            if (event.events & EPOLLERR)
            {
                epoll_.remove(fd);
                connections_.erase(it);
                continue;
            }

            if (event.events & (EPOLLIN | EPOLLHUP))
                connection.on_readable();

            if (!connection.closed() &&
                event.events & EPOLLOUT)
            {
                connection.on_writable();
            }

            if (connection.closed())
            {
                epoll_.remove(fd);
                connections_.erase(it);
                continue;
            }

            std::uint32_t flags = EPOLLIN;

            if (connection.wants_write())
                flags |= EPOLLOUT;

            epoll_.modify(fd, flags);
        }
    }
    cleanup();
}

void Server::accept_connections()
{
    while (auto socket = listener_.accept())
    {
        const int fd = socket->fd();

        connections_.try_emplace(
            fd,
            std::move(*socket),
            router_);

        epoll_.add(fd, EPOLLIN);
    }
}

void Server::cleanup()
{
    for (const auto &[fd, connection] : connections_)
    {
        epoll_.remove(fd);
    }

    connections_.clear();

    epoll_.remove(listener_.fd());
    listener_.close();
}

void Server::stop()
{
    running_ = false;
}