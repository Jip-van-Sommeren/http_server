#pragma once
#include "net/Handler.hpp"
#include "app/Listener.hpp"
#include "app/Epoll.hpp"
#include "app/Connection.hpp"

#include <unordered_map>

class Router;

class Server
{
public:
    Server(std::uint16_t port, Router &router);

    void run();
    void stop();

private:
    void accept_connections();
    void cleanup();

    Listener listener_;
    Router &router_;
    Epoll epoll_;

    std::unordered_map<int, Connection> connections_;

    bool running_ = false;
};